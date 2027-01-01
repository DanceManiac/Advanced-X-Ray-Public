// Roman-n/HybridXRay e9e52c53 xrAI/game_spawn_constructor.cpp embeds the merged graph.
// AXR xrGameSoC/game_graph_inline.h and game_level_cross_table_inline.h read it from disk.
#include "../../../xrCore/xrCore.h"
#include "game_graph.h"
#include "SoCSpawnFiles.h"
#include "../Scene/LevelSave.h"
#include "../../Public/EditorBuildLog.h"

static bool SkipGraphString(IReader& Source)
{
    if (Source.elapsed() <= 0)
        return false;
    const char* Text = static_cast<const char*>(Source.pointer());
    const char* End = static_cast<const char*>(memchr(Text, 0, Source.elapsed()));
    if (!End || End - Text >= 4096)
        return false;
    Source.advance(int(End - Text + 1));
    return true;
}

static bool ReadSpawnGraph(IReader& Source, const xrGUID& SpawnGraph, u32 SpawnLevels, u8 Version,
    const xr_string& Library, CLevelSave* Files)
{
    using Graph = IGameGraph;
    using Cross = IGameLevelCrossTable;
    Source.seek(0);
    constexpr int LevelCountOffset = sizeof(u8) + sizeof(Graph::_GRAPH_ID) + 2 * sizeof(u32) + sizeof(xrGUID);
    if (Source.length() <= LevelCountOffset || Source.r_u8() != Version)
        return false;
    Source.seek(LevelCountOffset);
    const u8 LevelCount = Source.r_u8();
    for (u32 I = 0; I < LevelCount; ++I)
    {
        if (!SkipGraphString(Source) || Source.elapsed() < int(sizeof(Fvector) + sizeof(Graph::_LEVEL_ID)))
            return false;
        Source.advance(sizeof(Fvector) + sizeof(Graph::_LEVEL_ID));
        if (!SkipGraphString(Source) || Source.elapsed() < int(sizeof(xrGUID)))
            return false;
        Source.advance(sizeof(xrGUID));
    }
    Source.seek(0);
    Graph::CHeader Header;
    Header.load(&Source);
    if (Header.guid() != SpawnGraph || !Header.vertex_count() || !LevelCount ||
        SpawnLevels > LevelCount || Header.levels().size() != LevelCount)
        return false;

    const u64 Vertices = u64(Header.vertex_count()) * sizeof(Graph::CVertex);
    const u64 Edges = u64(Header.edge_count()) * sizeof(Graph::CEdge);
    const u64 Death = u64(Header.death_point_count()) * sizeof(Graph::CLevelPoint);
    if (Vertices + Edges + Death > u32(Source.elapsed()))
        return false;
    const auto Base = static_cast<const u8*>(Source.pointer());
    u64 Edge = Vertices, Point = Vertices + Edges;
    for (u32 Index = 0; Index < Header.vertex_count(); ++Index)
    {
        const auto& Vertex = reinterpret_cast<const Graph::CVertex*>(Base)[Index];
        if (!Header.levels().count(Vertex.level_id()) || Vertex.edge_offset() != Edge || Vertex.death_point_offset() != Point)
            return false;
        Point += Vertex.death_point_count() * sizeof(Graph::CLevelPoint);
        for (u32 I = 0; I < Vertex.edge_count(); ++I)
        {
            if (Edge + sizeof(Graph::CEdge) > Vertices + Edges)
                return false;
            const auto& Link = *reinterpret_cast<const Graph::CEdge*>(Base + Edge);
            if (Link.vertex_id() >= Header.vertex_count() || !_valid(Link.distance()) || Link.distance() < 0.f)
                return false;
            Edge += sizeof(Link);
        }
    }
    if (Edge != Vertices + Edges || Point != Edge + Death)
        return false;
    Source.advance(u32(Point));
    const int GraphSize = Source.tell();
    if (Files)
    {
        Source.seek(0);
        Files->Add(Library + "game.graph").w(Source.pointer(), GraphSize);
        Source.seek(GraphSize);
    }

    xr_set<xr_string> Names;
    for (const auto& Entry : Header.levels())
    {
        const auto& Level = Entry.second;
        if (!EditorBuildLevelName(*Level.name()) || Source.elapsed() < int(sizeof(u32) + sizeof(Cross::CHeader)))
            return false;
        xr_string Name = *Level.name();
        std::transform(Name.begin(), Name.end(), Name.begin(), [](char Ch) { return char(tolower(Ch)); });
        if (!Names.insert(Name).second)
            return false;
        const u32 Size = Source.r_u32();
        Cross::CHeader Table;
        Source.r(&Table, sizeof(Table));
        const u64 Bytes = u64(Table.level_vertex_count()) * sizeof(Cross::CCell);
        if (Table.version() != Version || Table.game_guid() != Header.guid() || Table.level_guid() != Level.guid() ||
            !Table.level_vertex_count() || !Table.game_vertex_count() || Table.game_vertex_count() > Header.vertex_count() ||
            Size != sizeof(u32) + sizeof(Table) + Bytes || Bytes > u32(Source.elapsed()))
            return false;
        const auto Cells = static_cast<Cross::CCell*>(Source.pointer());
        for (u32 I = 0; I < Table.level_vertex_count(); ++I)
            if (Cells[I].game_vertex_id() >= Header.vertex_count() || !_valid(Cells[I].distance()) || Cells[I].distance() < 0.f)
                return false;
        if (Files)
        {
            auto& GCT = Files->Add(Library + "levels\\" + Name + "\\level.gct");
            GCT.w_chunk(CROSS_TABLE_CHUNK_VERSION, &Table, sizeof(Table));
            GCT.w_chunk(CROSS_TABLE_CHUNK_DATA, Cells, u32(Bytes));
        }
        Source.advance(u32(Bytes));
    }
    return !Source.elapsed();
}

bool StageSoCGameGraph(IReader& Source, const xrGUID& SpawnGraph, const xr_string& Library, CLevelSave& Files)
{
    return ReadSpawnGraph(Source, SpawnGraph, 1, 8, Library, &Files);
}

bool CheckEmbeddedSpawn(IReader& File)
{
    // Validate the five uncompressed chunks consumed by Clear Sky and Call of Pripyat.
    struct { void* Data = nullptr; u32 Size = 0; } Chunks[5];
    while (File.elapsed() > 0)
    {
        if (File.elapsed() < int(2 * sizeof(u32)))
            return false;
        const u32 Id = File.r_u32();
        const u32 Size = File.r_u32();
        if (Id >= _countof(Chunks) || Chunks[Id].Data || !Size || Size > u32(File.elapsed()))
            return false;
        Chunks[Id] = { File.pointer(), Size };
        File.advance(Size);
    }
    for (const auto& Part : Chunks)
        if (!Part.Data)
            return false;
    if (Chunks[0].Size != sizeof(u32) * 3 + sizeof(xrGUID) * 2)
        return false;

    constexpr u8 Version = 10;
    IReader Meta(Chunks[0].Data, Chunks[0].Size);
    if (Meta.r_u32() != Version)
        return false;
    Meta.advance(sizeof(xrGUID));
    xrGUID Guid;
    Meta.r(&Guid, sizeof(Guid));
    const u32 ObjectCount = Meta.r_u32();
    const u32 LevelCount = Meta.r_u32();
    if (!ObjectCount || !LevelCount)
        return false;
    IReader Objects(Chunks[1].Data, Chunks[1].Size);
    // CGraphAbstractSerialize::save writes the vertex count in chunk 0 before the vertices.
    if (Objects.elapsed() < int(3 * sizeof(u32)) || Objects.r_u32() != 0 ||
        Objects.r_u32() != sizeof(u32) || Objects.r_u32() != ObjectCount)
        return false;
    IReader Graph(Chunks[4].Data, Chunks[4].Size);
    return ReadSpawnGraph(Graph, Guid, LevelCount, Version, "", nullptr);
}
