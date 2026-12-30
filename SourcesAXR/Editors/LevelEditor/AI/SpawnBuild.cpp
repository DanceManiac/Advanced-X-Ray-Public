// Placement, graph records and patrol serialization follow HybridXRay e9e52c53
// xrAI/game_spawn_constructor.cpp, level_spawn_constructor.cpp and xr_graph_merge.cpp.
#include "SpawnBuild.h"
#include "level_graph_editor.h"
#pragma push_macro("THROW2")
#ifndef THROW2
#define THROW2 VERIFY2
#endif
#include "graph_engine_editor.h"
#pragma pop_macro("THROW2")
#include "game_graph_editor.h"
#include "game_level_cross_table_editor.h"
#include "patrol_path_storage.h"
#include "SoCSpawnFiles.h"
#include "../Scene/LevelSave.h"
#include "../Editor/Utils/xrSEFactoryManager.h"
#include "../../Public/EditorBuildLog.h"
#include "../../../xrServerEntities/xrMessages.h"
#include <fstream>
#include <random>

static bool SpawnReadFile(const xr_string& Path, xr_vector<u8>& Bytes)
{
    std::ifstream File(Path.c_str(), std::ios::binary | std::ios::ate);
    const auto Size = File.tellg();
    if (Size <= 0 || Size > INT_MAX)
    {
        Msg("! SDK spawn: cannot open %s", Path.c_str());
        return false;
    }
    Bytes.resize(size_t(Size));
    File.seekg(0);
    return bool(File.read(reinterpret_cast<char*>(Bytes.data()), Size));
}

struct CSDKSpawnBuild::Data
{
    struct Point
    {
        SGraphPoint Graph{};
        shared_str TargetLevel, TargetPoint;
        Fvector Angles;
        u16 Vertex = u16(-1);
    };

    struct Level
    {
        GameGraph::SLevel Info{};
        u16 Base = 0;
        CLevelGraphEditor AI;
        std::unique_ptr<CGraphEngineEditor> Search;
        CGameGraphEditor Graph;
        xr_vector<Point> Points;
        xr_vector<std::unique_ptr<xrSEFactoryManager>> Entities;
    };

    xr_string Library, Output;
    bool SoC = false;
    xr_vector<std::unique_ptr<Level>> Levels;
    u32 Loaded = 0, Placed = 0, Vertices = 0, ObjectCount = 0, NextID = 0, Actors = 0;
    xr_set<u32> StoryIDs;
    CMemoryWriter Records;
    xr_vector<GameGraph::CLevelPoint> Artefacts;
    CPatrolPathStorage Patrols;

    bool Select(LPCSTR Requested);
    bool Load(Level& L);
    bool Place(Level& L);
    bool Publish();
    bool AssembleGraph(CMemoryWriter& Writer, const xrGUID& Guid);
    const Point* Destination(LPCSTR Section, LPCSTR Name, const Level*& Found) const;
    bool PlaceArtefacts(Level& L, xrSEFactoryManager& Entity, u32 Node, const Fvector& Position);
};

bool CSDKSpawnBuild::Data::Select(LPCSTR Requested)
{
    const bool All = !strcmp(Requested, "-all_levels");
    string_path Path;
    FS.update_path(Path, "$sdk_configs$", "game_levels.ltx");
    if (GetFileAttributesA(Path) == INVALID_FILE_ATTRIBUTES)
    {
        Msg("! SDK spawn: missing %s", Path);
        return false;
    }
    FS.rescan_path(FS.get_path("$sdk_configs$")->m_Path, TRUE);
    CInifile Settings(Path);
    if (!Settings.section_exist("levels"))
    {
        Msg("! SDK spawn: missing [levels] in %s", Path);
        return false;
    }
    LPCSTR Section, Ignored;
    xr_set<u32> IDs;
    for (u32 I = 0; Settings.r_line("levels", I, &Section, &Ignored); ++I)
    {
        if (!Settings.section_exist(Section) || !Settings.line_exist(Section, "name"))
        {
            Msg("! SDK spawn: missing level definition [%s] in %s", Section, Path);
            return false;
        }
        LPCSTR Name = Settings.r_string(Section, "name");
        if (!All && stricmp(Name, Requested))
            continue;
        if (!EditorBuildLevelName(Name))
            return false;
        const xr_string Folder = Library + "levels\\" + Name + "\\";
        if (All && GetFileAttributesA((Folder + "level.spawn").c_str()) == INVALID_FILE_ATTRIBUTES &&
            GetFileAttributesA((Folder + "level.ai").c_str()) == INVALID_FILE_ATTRIBUTES)
            continue; // Many profiles list other games' levels in the configuration.
        if (!Settings.line_exist(Section, "id") || !Settings.line_exist(Section, "offset"))
            return false;
        const u32 ID = Settings.r_u32(Section, "id");
        if (ID > 255 || !IDs.insert(ID).second)
            return false;
        for (const auto& Existing : Levels)
            if (!stricmp(*Existing->Info.name(), Name))
                return false;
        auto L = std::make_unique<Level>();
        L->Info.m_id = u8(ID);
        L->Info.m_section = Section;
        L->Info.m_name = Name;
        L->Info.m_offset = Settings.r_fvector3(Section, "offset");
        if (!_valid(L->Info.m_offset))
            return false;
        Levels.push_back(std::move(L));
    }
    std::sort(Levels.begin(), Levels.end(), [](const auto& A, const auto& B) { return A->Info.id() < B->Info.id(); });
    return !Levels.empty() && Levels.size() < 256;
}

bool CSDKSpawnBuild::Data::Load(Level& L)
{
    const xr_string Root = Library + "levels\\" + *L.Info.name() + "\\";
    xr_vector<u8> Bytes;
    if (!SpawnReadFile(Root + "level.ai", Bytes))
        return false;
    IReader AI(Bytes.data(), int(Bytes.size()));
    if (!L.AI.load(AI, SoC) || !SpawnReadFile(Root + "level.spawn", Bytes))
        return false;
    IReader Reader(Bytes.data(), int(Bytes.size()));
    xr_vector<SGraphPoint> Points;
    while (Reader.elapsed())
    {
        if (Reader.elapsed() < 8)
            return false;
        Reader.r_u32();
        const u32 Size = Reader.r_u32();
        if (Size <= sizeof(u16) || Size >= NET_PacketSizeLimit || Size > u32(Reader.elapsed()))
            return false;
        NET_Packet Packet;
        Packet.B.count = Size;
        Reader.r(Packet.B.data, Size);
        Packet.read_start();
        if (Packet.r_u16() != M_SPAWN)
            return false;
        LPCSTR Section = reinterpret_cast<LPCSTR>(Packet.B.data + 2);
        auto Entity = std::make_unique<xrSEFactoryManager>();
        if (!memchr(Section, 0, Size - 2) || !Entity->CreateEntity(Section, &Packet))
            return false;
        Point P;
        LPCSTR Target = nullptr, Name = nullptr;
        if (Entity->GetGraphPoint(P.Graph.Locations, &Target, &Name))
        {
            P.Graph.Name = Entity->GetName();
            P.TargetLevel = Target;
            P.TargetPoint = Name;
            float Pos[3], Angles[3];
            Entity->GetTransform(Pos, Angles);
            P.Graph.Position.set(Pos[0], Pos[1], Pos[2]);
            P.Angles.set(Angles[0], Angles[1], Angles[2]);
            Points.push_back(P.Graph);
            L.Points.push_back(P);
            continue;
        }
        xrSDKALifeProperties Life;
        if (!Entity->GetALife(Life))
            continue;
        if (Life.StoryID != u32(-1) && !StoryIDs.insert(Life.StoryID).second)
        {
            Msg("! SDK spawn: duplicate story ID %u on %s", Life.StoryID, Entity->GetName());
            return false;
        }
        if (Entity->IsActor())
            ++Actors;
        L.Entities.push_back(std::move(Entity));
    }
    if (!L.Graph.build(L.AI, Points, L.Info.m_name, SoC) ||
        Vertices + L.Graph.header().vertex_count() > u16(-1) ||
        u64(ObjectCount) + L.Entities.size() > u16(-1))
        return false;
    L.Base = u16(Vertices);
    L.Info.m_guid = L.AI.header().guid();
    Vertices += L.Graph.header().vertex_count();
    ObjectCount += u32(L.Entities.size());
    // Graph builder can omit coincident or off-mesh points, so never use the source array index.
    for (auto& P : L.Points)
    {
        if (!L.AI.valid_vertex_position(P.Graph.Position))
            continue;
        const u32 Node = L.AI.vertex_id(P.Graph.Position);
        if (!L.AI.valid_vertex_id(Node))
            continue;
        const auto Local = L.Graph.cross_table().vertex(Node).game_vertex_id();
        if (L.Graph.valid_vertex_id(Local) && L.Graph.vertex(Local)->level_point().similar(P.Graph.Position, EPS_L))
            P.Vertex = u16(L.Base + Local);
    }
    Msg("* SDK spawn: %s, %u objects, %u graph vertices", *L.Info.name(), u32(L.Entities.size()), L.Graph.header().vertex_count());
    return true;
}

const CSDKSpawnBuild::Data::Point* CSDKSpawnBuild::Data::Destination(LPCSTR Section, LPCSTR Name, const Level*& Found) const
{
    if (!Section || !Name || !*Section || !*Name)
        return nullptr;
    for (const auto& L : Levels)
    {
        if (stricmp(*L->Info.section(), Section) && stricmp(*L->Info.name(), Section))
            continue;
        for (const auto& P : L->Points)
            if (P.Vertex != u16(-1) && P.Graph.Name.size() && !stricmp(*P.Graph.Name, Name))
            {
                Found = L.get();
                return &P;
            }
    }
    return nullptr;
}

bool CSDKSpawnBuild::Data::PlaceArtefacts(Level& L, xrSEFactoryManager& Entity, u32 Start, const Fvector& Position)
{
    float Radius;
    u16 Count;
    if (!Entity.GetArtefactZone(Radius, Count))
        return true;
    if (!_valid(Radius) || Radius < 0.f)
        return false;
    const u32 Offset = u32(Artefacts.size());
    if (!Count)
        return Entity.SetArtefactRange(Offset, 0);
    if (!L.Search)
        L.Search = std::make_unique<CGraphEngineEditor>(L.AI.header().vertex_count());
    xr_vector<u32> Frontier;
    L.Search->search(static_cast<const ILevelGraph&>(L.AI), Start, Start, &Frontier,
        SFlooder<float, u32, u32>(Radius, u32(-1), u32(-1)));
    Frontier.erase(std::remove_if(Frontier.begin(), Frontier.end(), [&](u32 N)
    {
        return L.AI.vertex_position(N).distance_to_sqr(Position) > Radius * Radius;
    }), Frontier.end());
    std::mt19937 Random(Start ^ (u32(L.Info.id()) << 24));
    std::shuffle(Frontier.begin(), Frontier.end(), Random);
    Count = u16(std::min<size_t>(Count, Frontier.size()));
    for (u32 I = 0; I < Count; ++I)
    {
        GameGraph::CLevelPoint P;
        P.tNodeID = Frontier[I];
        P.tPoint = L.AI.vertex_position(P.tNodeID);
        P.fDistance = L.Graph.cross_table().vertex(P.tNodeID).distance();
        Artefacts.push_back(P);
    }
    return Entity.SetArtefactRange(Offset, Count);
}

bool CSDKSpawnBuild::Data::Place(Level& L)
{
    for (const auto& E : L.Entities)
    {
        float Pos[3], Angles[3];
        E->GetTransform(Pos, Angles);
        Fvector Position;
        Position.set(Pos[0], Pos[1], Pos[2]);
        xrSDKLevelChange Change;
        const bool Changer = E->GetLevelChange(Change);
        xrSDKSpawnPlacement Place{};
        Place.SpawnID = u16(NextID);
        Place.GameVertex = L.Base;
        Place.Node = L.Graph.vertex(0)->level_vertex_id();
        if (E->UsesAINodes() || Changer)
        {
            Fvector Query = Position;
            Query.y += .15f;
            Place.Node = L.AI.vertex(u32(-1), Query);
            if (!L.AI.valid_vertex_id(Place.Node))
                return false;
            if (!L.AI.inside(L.AI.vertex(Place.Node), Query))
            {
                Position = L.AI.vertex_position(Place.Node);
                float Snapped[] = {Position.x, Position.y, Position.z};
                if (!E->SetTransform(Snapped, Angles))
                    return false;
            }
            const auto& Cell = L.Graph.cross_table().vertex(Place.Node);
            Place.GameVertex = u16(L.Base + Cell.game_vertex_id());
            Place.Distance = Cell.distance();
        }
        float Radius;
        u16 Count;
        if (E->GetArtefactZone(Radius, Count))
        {
            Place.Node = L.AI.vertex(Place.Node, Position);
            if (!L.AI.valid_vertex_id(Place.Node))
                return false;
            const auto& Cell = L.Graph.cross_table().vertex(Place.Node);
            Place.GameVertex = u16(L.Base + Cell.game_vertex_id());
            Place.Distance = Cell.distance();
        }
        if (!E->Place(Place) || !PlaceArtefacts(L, *E, Place.Node, Position))
            return false;
        if (Changer)
        {
            const Level* Target = nullptr;
            auto P = Destination(Change.Level, Change.Point, Target);
            if (!P)
            {
                Msg("! SDK spawn: unresolved destination for %s (%s / %s)", E->GetName(),
                    Change.Level ? Change.Level : "", Change.Point ? Change.Point : "");
                return false;
            }
            const auto V = Target->Graph.vertex(P->Vertex - Target->Base);
            if (!E->SetDestination(P->Vertex, V->level_vertex_id(), &P->Graph.Position.x, &P->Angles.x))
                return false;
        }
        NET_Packet Spawn, Update;
        if (!E->Write(Spawn, true) || !E->WriteUpdate(Update))
            return false;
        Records.open_chunk(NextID++);
        Records.w_chunk(0, &Place.SpawnID, sizeof(Place.SpawnID));
        Records.open_chunk(1);
        u32 Chunk = 0;
        for (const auto Packet : {&Spawn, &Update})
        {
            Records.open_chunk(Chunk++);
            Records.w_u16(u16(Packet->B.count));
            Records.w(Packet->B.data, Packet->B.count);
            Records.close_chunk();
        }
        Records.close_chunk();
        Records.close_chunk();
    }
    L.Entities.clear();
    L.Search.reset();
    const xr_string Path = Library + "levels\\" + *L.Info.name() + "\\level.game";
    if (GetFileAttributesA(Path.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        xr_vector<u8> Bytes;
        if (!SpawnReadFile(Path, Bytes))
            return false;
        IReader Reader(Bytes.data(), int(Bytes.size()));
        const auto& Local = L.Graph.cross_table();
        CGameLevelCrossTableEditor Global;
        auto H = Local.header();
        H.dwGraphPointCount = Vertices;
        Global.realloc(H);
        for (u32 N = 0; N < H.level_vertex_count(); ++N)
        {
            Global.vertex(N) = Local.vertex(N);
            Global.vertex(N).tGraphIndex += L.Base;
        }
        if (!Patrols.load_raw(&L.AI, &Global, &L.Graph, Reader))
            return false;
    }
    return true;
}

bool CSDKSpawnBuild::Data::AssembleGraph(CMemoryWriter& Writer, const xrGUID& Guid)
{
    GameGraph::CHeader Header{};
    Header.m_version = SoC ? 8 : 10;
    Header.m_guid = Guid;
    Header.m_vertex_count = u16(Vertices);
    xr_vector<GameGraph::CVertex> Nodes;
    xr_vector<GameGraph::CEdge> Edges;
    xr_vector<GameGraph::CLevelPoint> Death;
    for (const auto& L : Levels)
    {
        Header.m_levels.insert(std::make_pair(L->Info.id(), L->Info));
        xr_map<u16, GameGraph::CEdge> Connections;
        for (const auto& P : L->Points)
        {
            if (!P.TargetPoint.size())
                continue;
            const Level* Other = nullptr;
            auto Dest = Destination(*P.TargetLevel, *P.TargetPoint, Other);
            if (!Dest || P.Vertex == u16(-1))
            {
                Msg("! SDK spawn: unresolved graph connection at %s/%s", *L->Info.name(), *P.Graph.Name);
                return false;
            }
            Fvector From, To;
            From.add(P.Graph.Position, L->Info.offset());
            To.add(Dest->Graph.Position, Other->Info.offset());
            if (!Connections.emplace(P.Vertex, GameGraph::CEdge{Dest->Vertex, From.distance_to(To)}).second)
                return false;
        }
        for (u32 N = 0; N < L->Graph.header().vertex_count(); ++N)
        {
            auto V = *L->Graph.vertex(N);
            V.tLevelID = L->Info.id();
            V.tGlobalPoint.add(V.tLocalPoint, L->Info.offset());
            V.dwEdgeOffset = u32(Edges.size() * sizeof(GameGraph::CEdge));
            IGameGraph::const_iterator It, End;
            for (L->Graph.begin(N, It, End); It != End; ++It)
                Edges.push_back({u16(L->Base + It->vertex_id()), It->distance()});
            auto Link = Connections.find(u16(L->Base + N));
            if (Link != Connections.end())
            {
                if (V.tNeighbourCount == 255)
                    return false;
                ++V.tNeighbourCount;
                Edges.push_back(Link->second);
            }
            V.dwPointOffset = u32(Death.size() * sizeof(GameGraph::CLevelPoint));
            IGameGraph::const_spawn_iterator P, PE;
            L->Graph.begin_spawn(N, P, PE);
            Death.insert(Death.end(), P, PE);
            Nodes.push_back(V);
        }
    }
    Header.m_edge_count = u32(Edges.size());
    Header.m_death_point_count = u32(Death.size());
    Header.save(&Writer);
    const u32 EdgeStart = u32(sizeof(GameGraph::CVertex) * Nodes.size());
    const u32 PointStart = EdgeStart + u32(sizeof(GameGraph::CEdge) * Edges.size());
    for (auto& V : Nodes)
    {
        V.dwEdgeOffset += EdgeStart;
        V.dwPointOffset += PointStart;
        Writer.w(&V, sizeof(V));
    }
    if (!Edges.empty())
        Writer.w(Edges.data(), u32(Edges.size() * sizeof(Edges.front())));
    if (!Death.empty())
        Writer.w(Death.data(), u32(Death.size() * sizeof(Death.front())));
    for (const auto& L : Levels)
    {
        const auto& Table = L->Graph.cross_table();
        auto H = Table.header();
        H.m_game_guid = Guid;
        H.dwGraphPointCount = Vertices;
        Writer.w_u32(sizeof(u32) + sizeof(H) + H.level_vertex_count() * sizeof(IGameLevelCrossTable::CCell));
        Writer.w(&H, sizeof(H));
        for (u32 N = 0; N < H.level_vertex_count(); ++N)
        {
            auto Cell = Table.vertex(N);
            Cell.tGraphIndex += L->Base;
            Writer.w(&Cell, sizeof(Cell));
        }
    }
    return true;
}

bool CSDKSpawnBuild::Data::Publish()
{
    GUID GraphGuid, SpawnGuid;
    if (FAILED(CoCreateGuid(&GraphGuid)) || FAILED(CoCreateGuid(&SpawnGuid)))
        return false;
    xrGUID GraphID;
    static_assert(sizeof(GraphID) == sizeof(GraphGuid));
    CopyMemory(&GraphID, &GraphGuid, sizeof(GraphID));
    CMemoryWriter Graph;
    if (!AssembleGraph(Graph, GraphID))
        return false;
    CLevelSave Files;
    const auto Folder = Library + "spawns\\";
    if (!CreateDirectoryA(Folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    auto& Out = Files.Add(Folder + Output + ".spawn");
    Out.open_chunk(0);
    Out.w_u32(SoC ? 8 : 10);
    Out.w(&SpawnGuid, sizeof(SpawnGuid));
    Out.w(&GraphID, sizeof(GraphID));
    Out.w_u32(ObjectCount);
    Out.w_u32(u32(Levels.size()));
    Out.close_chunk();
    Out.open_chunk(1);
    Out.w_chunk(0, &ObjectCount, sizeof(ObjectCount));
    Out.w_chunk(1, Records.pointer(), Records.size());
    Out.open_chunk(2);
    Out.close_chunk();
    Out.close_chunk();
    Out.open_chunk(2);
    Out.w_u32(u32(Artefacts.size()));
    if (!Artefacts.empty())
        Out.w(Artefacts.data(), u32(Artefacts.size() * sizeof(Artefacts.front())));
    Out.close_chunk();
    Out.open_chunk(3);
    Patrols.save(Out);
    Out.close_chunk();
    if (SoC)
    {
        IReader R(Graph.pointer(), Graph.size());
        if (!StageSoCGameGraph(R, GraphID, Library, Files))
            return false;
    }
    else
    {
        Out.w_chunk(4, Graph.pointer(), Graph.size());
        IReader R(Out.pointer(), Out.size());
        if (!CheckEmbeddedSpawn(R))
            return false;
    }
    if (!Files.Commit())
        return false;
    FS.rescan_path(Folder.c_str(), FALSE);
    if (SoC)
    {
        FS.rescan_path(Library.c_str(), FALSE);
        for (const auto& Level : Levels)
            FS.rescan_path((Library + "levels\\" + *Level->Info.name() + "\\").c_str(), FALSE);
    }
    Msg("* SDK spawn: compiled %u objects, %u levels, %u artefact positions", ObjectCount, u32(Levels.size()), u32(Artefacts.size()));
    return true;
}

CSDKSpawnBuild::CSDKSpawnBuild() = default;
CSDKSpawnBuild::~CSDKSpawnBuild() = default;

bool CSDKSpawnBuild::Start(LPCSTR Level, LPCSTR Name, bool SoC)
{
    if (Job || !FS.path_exist("$sdk_library$") || !FS.path_exist("$sdk_configs$"))
        return false;
    auto New = std::make_unique<Data>();
    New->Library = FS.get_path("$sdk_library$")->m_Path;
    New->Output = Name;
    New->SoC = SoC;
    if (!New->Select(Level))
    {
        Msg("! SDK spawn: no valid level selection for %s", Level);
        return false;
    }
    Job = std::move(New);
    return true;
}

DWORD CSDKSpawnBuild::Step()
{
    if (Job->Loaded < Job->Levels.size())
        return Job->Load(*Job->Levels[Job->Loaded++]) ? STILL_ACTIVE : ERROR_INVALID_DATA;
    if (Job->Actors != 1)
    {
        Msg("! SDK spawn: expected one actor, found %u", Job->Actors);
        return ERROR_INVALID_DATA;
    }
    if (Job->Placed < Job->Levels.size())
        return Job->Place(*Job->Levels[Job->Placed++]) ? STILL_ACTIVE : ERROR_INVALID_DATA;
    return Job->Publish() ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

