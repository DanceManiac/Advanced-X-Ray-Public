#include "Editor/Entry/CustomObject.h"
#include "AI/SoCSpawnFiles.h"
#include "Editor/Entry/WayPoint/WayPoint.h"
#include "Editor/Tools/Wallmark/ESceneWallmarkTools.h"
#include "UI/UILeftBarForm.h"
#include "../xrECore/Editor/UIImageEditorForm.h"
#include "../xrECore/Editor/UIWeatherPropForm.h"
#pragma push_macro("DLL_API")
#undef DLL_API
#define DLL_API
#include "../../xrEngine/EngineAPI.h"
#pragma pop_macro("DLL_API")
#include "../../xrEngine/IGame_Persistent.h"
#include "../../xrEngine/EventAPI.h"
#include "../../xrEngine/IGame_Level.h"
#include "../../xrEngine/Environment.h"
#include "Editor/Entry/Spawn/SpawnPoint.h"
#include "../Tests/EditorCapture.h"
#include "../../Include/xrRender/Kinematics.h"
#include "../../Include/xrRender/KinematicsAnimated.h"
#include "../../Include/xrRender/animation_blend.h"
#include "Scene/LEPhysics.h"
#include "AI/game_graph_editor.h"
#include "AI/level_graph_editor.h"
#include "AI/patrol_path_storage.h"
#include "../../xrServerEntities/LevelGameDef.h"
#include "../ActorEditor/UI_ActorTools.h"
#include "../../xrEngine/SkeletonMotions.h"
#include "../../xrEngine/ObjectAnimator.h"
#include "../../xrEngine/Fmesh.h"
#include "Editor/Entry/Light/ELight.h"
#include "Editor/Entry/Sector/sector.h"
#include "Editor/Entry/Portal/portal.h"
#include "Editor/Entry/Particles/EParticlesObject.h"
#include "Editor/Entry/Sound/ESound_Source.h"
#include "Editor/Entry/Sound/ESound_Environment.h"
void GetSoundEnvironmentNames(xr_vector<shared_str>& Names);
#include "Editor/Entry/Glow/glow.h"
#include "Editor/Entry/Group/GroupObject.h"
#include "Editor/Tools/Group/ESceneGroupTools.h"
#include "Editor/Tools/FogVolume/ESceneFogVolumeTools.h"
#include "../xrECore/Editor/UIEditLightAnimForm.h"
#include "../xrECore/Editor/UIEditLightAnim.h"
#include <filesystem>
#include <fstream>
#include "Editor/Builder/Builder.h"
#include "../xrECore/Engine/xrGameMaterialLibraryInterface.h"
#include "../xrECore/Editor/ImageManager.h"
#include "../xrECore/Editor/SoundManager.h"
#include <mmreg.h>
#include <mmsystem.h>
#include "../../xrSound/SoundRender_Source.h"
#include "Editor/Entry/StaticObject/SceneObject.h"
#include "Editor/Tools/Details/ESceneDOTools.h"
#include "Editor/Tools/AIMap/ESceneAIMapTools.h"

#include "../../xrServerEntities/xrMessages.h"

static bool SetDetailDrawFlag(EDetailManager& Details, LPCSTR Name, bool Enabled)
{
    PropItemVec Props;
    Details.FillProp("Details", Props);
    bool Applied = false;
    for (auto Prop : Props)
    {
        auto Flag = dynamic_cast<Flag32Value*>(Prop->GetFrontValue());
        if (Flag && strstr(Prop->Key(), Name))
        {
            Flags32 Value = Flag->GetValue();
            Value.set(Flag->mask, Enabled);
            Prop->ApplyValue<Flag32Value, Flags32>(Value);
            Applied = Flag->GetValueEx() == Enabled;
        }
        xr_delete(Prop);
    }
    return Applied;
}

// xrGame/server_entity_wrapper.cpp and HybridXRay e9e52c53 xrAI/graph_abstract_inline.h.
// Read the compiled records through the selected game's factory, including their new IDs.
static bool CheckSpawnObjects(IReader& File, EScene& Scene, u32 Count)
{
    const auto Close = [](IReader* Part) { Part->close(); };
    const auto Open = [&](IReader& Parent, u32 Index)
    {
        return std::unique_ptr<IReader, decltype(Close)>(Parent.open_chunk(Index), Close);
    };
    auto Graph = Open(File, 1);
    if (!Graph || Graph->find_chunk(0) != sizeof(u32) || Graph->r_u32() != Count)
        return false;
    auto Vertices = Open(*Graph, 1);
    if (!Vertices || !Count || Count > u32(u16(-1)))
        return false;
    xr_set<u16> Ids;
    xr_set<xr_string> Names;
    for (u32 Index = 0; Index < Count; ++Index)
    {
        auto Vertex = Open(*Vertices, Index);
        if (!Vertex || Vertex->find_chunk(0) != sizeof(u16) || !Ids.insert(Vertex->r_u16()).second)
            return false;
        auto Data = Open(*Vertex, 1);
        const u32 Bytes = Data ? Data->find_chunk(0) : 0;
        if (Bytes < 5 || Bytes > u32(Data->elapsed()))
            return false;
        NET_Packet Spawn, Saved;
        Spawn.B.count = Data->r_u16();
        if (Spawn.B.count != Bytes - 2 || Spawn.B.count >= NET_PacketSizeLimit)
            return false;
        Spawn.timeReceive = 0;
        Data->r(Spawn.B.data, Spawn.B.count);
        const auto Section = reinterpret_cast<LPCSTR>(Spawn.B.data + sizeof(u16));
        xrSEFactoryManager Entity;
        Spawn.read_start();
        if (Spawn.r_u16() != M_SPAWN || !memchr(Section, 0, Spawn.B.count - sizeof(u16)) ||
            !Entity.CreateEntity(Section, &Spawn) || !Entity.GetName() ||
            !Names.insert(Entity.GetName()).second)
            return false;
        const u32 Size = Data->find_chunk(1);
        if (Size < 4 || Size > u32(Data->elapsed()) || Size - 2 >= NET_PacketSizeLimit || Data->r_u16() != Size - 2)
            return false;
        NET_Packet Update, SavedUpdate;
        Update.timeReceive = 0;
        Update.B.count = Size - 2;
        Data->r(Update.B.data, Update.B.count);
        if (!Entity.ReadUpdate(Update) || !Entity.WriteUpdate(SavedUpdate))
        {
            Msg("! SDK: cannot read or write M_UPDATE for %s", Section);
            return false;
        }
        auto Point = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName(Entity.GetName(), OBJCLASS_SPAWNPOINT));
        if (!Point || stricmp(*Point->m_SpawnData.Section, Section) || !Entity.Write(Saved, true))
        {
            Msg("! SDK: compiled spawn source mismatch %s %s", Section, Entity.GetName());
            return false;
        }
        // HybridXRay emits CoP v128. AXR writes v130 (including character icons).
        // Check stability after the game's version conversion, never edit packet bytes.
        NET_Packet Again;
        xrSEFactoryManager Restored;
        if (!Restored.CreateEntity(Section, &Saved) || !Restored.GetName() ||
            stricmp(Restored.GetName(), Entity.GetName()) || !Restored.Write(Again, true) ||
            Again.B.count != Saved.B.count || memcmp(Again.B.data, Saved.B.data, Saved.B.count))
        {
            Msg("! SDK: unstable compiled spawn %s %s", Section, Entity.GetName());
            return false;
        }
        Msg("* SDK spawn: %s %s %u -> %u bytes", Section, Entity.GetName(), Spawn.B.count, Saved.B.count);
        NET_Packet CheckedUpdate;
        SavedUpdate.timeReceive = 0;
        if (!Restored.ReadUpdate(SavedUpdate) || !Restored.WriteUpdate(CheckedUpdate) ||
            CheckedUpdate.B.count != SavedUpdate.B.count ||
            memcmp(CheckedUpdate.B.data, SavedUpdate.B.data, CheckedUpdate.B.count))
        {
            Msg("! SDK: unstable M_UPDATE for %s", Section);
            return false;
        }
        Msg("* SDK spawn: M_UPDATE %s %u -> %u bytes", Section, Update.B.count, SavedUpdate.B.count);
    }
    return !Vertices->find_chunk(Count);
}

// Verify the packed offsets expected by xrGame rather than relying on the
// editor graph's separate vertex and edge accessors.
static bool CheckSpawnGraph(IReader& File, const ILevelGraph* Level, u32& PointCount)
{
    using Graph = IGameGraph;
    using Cross = IGameLevelCrossTable;
    Graph::CHeader Header;
    Header.load(&File);
    if (Header.levels().size() != 1 || !Header.vertex_count() || !Header.death_point_count())
        return false;
    const u32 VertexBytes = Header.vertex_count() * sizeof(Graph::CVertex);
    const u32 EdgeBytes = Header.edge_count() * sizeof(Graph::CEdge);
    const u32 PointBytes = Header.death_point_count() * sizeof(Graph::CLevelPoint);
    if (u64(VertexBytes) + EdgeBytes + PointBytes + sizeof(u32) + sizeof(Cross::CHeader) > u32(File.elapsed()))
        return false;
    const auto Data = static_cast<const u8*>(File.pointer());
    File.advance(VertexBytes + EdgeBytes + PointBytes);
    const u32 TableSize = File.r_u32();
    Cross::CHeader Table;
    File.r(&Table, sizeof(Table));
    if (Table.game_vertex_count() != Header.vertex_count() ||
        (Level && Table.level_vertex_count() != Level->header().vertex_count()) ||
        TableSize != sizeof(u32) + sizeof(Table) + Table.level_vertex_count() * sizeof(Cross::CCell) ||
        u32(File.elapsed()) != Table.level_vertex_count() * sizeof(Cross::CCell))
        return false;
    xr_vector<Cross::CCell> Cells(Table.level_vertex_count());
    File.r(Cells.data(), File.elapsed());
    xr_vector<u32> Counts(Header.vertex_count(), 0);
    for (const auto& Cell : Cells)
    {
        if (Cell.game_vertex_id() >= Counts.size())
            return false;
        ++Counts[Cell.game_vertex_id()];
    }
    u32 Edge = VertexBytes, Point = VertexBytes + EdgeBytes;
    xr_set<u32> Used;
    for (u32 Index = 0; Index < Header.vertex_count(); ++Index)
    {
        Graph::CVertex Vertex;
        CopyMemory(&Vertex, Data + Index * sizeof(Vertex), sizeof(Vertex));
        const auto Count = Counts[Index] > 10 ? std::min<u32>(255, Counts[Index] / 10) : Counts[Index];
        if (!Count || Vertex.death_point_count() != Count || Vertex.edge_offset() != Edge ||
            Vertex.death_point_offset() != Point || Vertex.level_vertex_id() >= Cells.size())
            return false;
        Edge += Vertex.edge_count() * sizeof(Graph::CEdge);
        for (u32 I = 0; I < Count; ++I)
        {
            Graph::CLevelPoint Entry;
            if (Point + sizeof(Entry) > VertexBytes + EdgeBytes + PointBytes)
                return false;
            CopyMemory(&Entry, Data + Point, sizeof(Entry));
            Point += sizeof(Entry);
            const auto Node = Entry.level_vertex_id();
            if (Node >= Cells.size() || !Used.insert(Node).second || Cells[Node].game_vertex_id() != Index ||
                !fsimilar(Cells[Node].distance(), Entry.distance()) ||
                (Level && !Entry.level_point().similar(Level->vertex_position(Node))))
                return false;
        }
    }
    PointCount = Header.death_point_count();
    Msg("* SDK graph %s: %u vertices, %u edges, %u level nodes, %u death points",
        Level ? "editor" : "all.spawn", u32(Header.vertex_count()), Header.edge_count(), Table.level_vertex_count(), PointCount);
    return Used.size() == PointCount && Edge == VertexBytes + EdgeBytes && Point == Edge + PointBytes;
}

static bool CheckLightWave(CEditableObject* Object, const xr_string& Path)
{
    IReader* Lwo = FS.r_open(Path.c_str());
    bool Complete = Lwo && Lwo->length() >= 12 &&
        Lwo->r_u32() == mmioFOURCC('F','O','R','M') &&
        _byteswap_ulong(Lwo->r_u32()) == Lwo->length() - 8 &&
        Lwo->r_u32() == mmioFOURCC('L','W','O','2');
    size_t Layers = 0, Points = 0, Polygons = 0, Surfaces = 0, UVs = 0;
    xr_set<u32> MappedPoints;
    while (Complete && Lwo->elapsed() >= 8)
    {
        const u32 Id = Lwo->r_u32();
        const u32 Size = _byteswap_ulong(Lwo->r_u32());
        if (Size > u32(Lwo->elapsed()))
        {
            Complete = false;
            break;
        }
        const u32 End = Lwo->tell() + Size;
        if (Id == mmioFOURCC('L','A','Y','R'))
            ++Layers;
        if (Id == mmioFOURCC('P','N','T','S'))
            Points += Size / 12;
        if (Id == mmioFOURCC('S','U','R','F'))
            ++Surfaces;
        if ((Id == mmioFOURCC('V','M','A','P') || Id == mmioFOURCC('V','M','A','D')) &&
            Size >= 6 && Lwo->r_u32() == mmioFOURCC('T','X','U','V'))
        {
            ++UVs;
            const bool PerFace = Id == mmioFOURCC('V','M','A','D');
            const auto Index = [&]() -> u32
            {
                if (Lwo->tell() + 2 > End)
                    return u32(-1);
                const auto First = _byteswap_ushort(Lwo->r_u16());
                if (First < 0xff00)
                    return First;
                if (Lwo->tell() + 2 > End)
                    return u32(-1);
                return ((First & 255) << 16) | _byteswap_ushort(Lwo->r_u16());
            };
            Complete = _byteswap_ushort(Lwo->r_u16()) == 2;
            while (Lwo->tell() < End && Lwo->r_u8()) {}
            if (Lwo->tell() & 1)
                Lwo->advance(1);
            while (Complete && Lwo->tell() < End)
            {
                const u32 Point = Index();
                Complete = Point < Object->GetVertexCount() && (!PerFace || Index() < Object->GetFaceCount()) &&
                    Lwo->tell() + 8 <= End;
                if (Complete)
                {
                    MappedPoints.insert(Point);
                    Lwo->advance(8);
                }
            }
        }
        if (Id == mmioFOURCC('P','O','L','S'))
        {
            Complete = Size >= 4 && Lwo->r_u32() == mmioFOURCC('F','A','C','E');
            while (Complete && Lwo->tell() < End)
            {
                Complete = End - Lwo->tell() >= 8 && _byteswap_ushort(Lwo->r_u16()) == 3;
                for (int Corner = 0; Corner < 3 && Complete; ++Corner)
                {
                    Complete = End - Lwo->tell() >= 2;
                    if (Complete && (Lwo->r_u16() & 255) == 255)
                    {
                        Complete = End - Lwo->tell() >= 2;
                        if (Complete)
                            Lwo->advance(2);
                    }
                }
                ++Polygons;
            }
        }
        Lwo->seek(End);
    }
    Complete = Complete && !Lwo->elapsed() && Layers == Object->Meshes().size() &&
        Surfaces == Object->Surfaces().size() && Points == Object->GetVertexCount() &&
        Polygons == Object->GetFaceCount() && UVs && MappedPoints.size() > 2;
    if (Lwo)
        FS.r_close(Lwo);
    return Complete;
}

// Roman-n/HybridXRay UnifiedEditor, WorkspaceChecks.inl. Run after a real AXR
// editor frame, never re-enter ImGui::NewFrame or start a second event loop.
bool CheckParticleWorkspace(u32 Step, shared_str& Effect, u32& ActionCount);

bool CheckSoundPreview(bool Select, bool Focused);
bool CheckShaderHistory();
bool CheckShaderTemplate(u32 Step);
bool CheckPairModification();

#include "NativeSpawnChecks.inl"

bool EditorSession::CheckProfileEntities()
{
    // Exercise the same factory and packet entry points as the Level Editor,
    // with this installation's classes and settings, before opening a document.
    const float Position[3] = {1.f, 2.f, 3.f};
    const float Rotation[3] = {};
    for (LPCSTR Section : {"actor", "space_restrictor", "graph_point", "level_changer", "physic_object", "lights_hanging_lamp", "wpn_pm"})
    {
        xrSEFactoryManager Source, Restored;
        if (!Source.CreateEntity(Section) || !Source.SetName("sdk_entity") || !Source.SetTransform(Position, Rotation))
        {
            Msg("! SDK profile: cannot create %s", Section);
            return false;
        }
        xrSDKALifeProperties Before{}, After{};
        const bool Restrictor = !strcmp(Section, "space_restrictor") || !strcmp(Section, "level_changer");
        const bool Changer = !strcmp(Section, "level_changer");
        const bool Graph = !strcmp(Section, "graph_point");
        if (Restrictor && (!Source.SetRestrictor({2, false}) || Source.SetRestrictor({255, true})))
            return false;
        if (Changer && !Source.SetLevelChange({"level01", "sdk_destination", true}))
            return false;
        LPCSTR Key = nullptr;
        double Expected = 0;
        if (!strcmp(Section, "physic_object")) { Key = "Mass"; Expected = 28.5; }
        if (!strcmp(Section, "lights_hanging_lamp")) { Key = "Light\\Main\\Range"; Expected = 17.25; }
        if (!strcmp(Section, "wpn_pm")) { Key = "Item condition"; Expected = 0.5; }
        if (Key)
        {
            xrSDKClassField Value{Key, xrSDKClassField::Decimal, Expected};
            if (!Source.SetClassField(Value))
                return false;
            Value.Number = -10000;
            if (Source.SetClassField(Value))
                return false;
        }
        u8 Types[4] = {0, 1, 0, 0};
        if (Graph)
        {
            if (!Source.SetGraphPoint(Types, "sdk_level", "sdk_point"))
                return false;
        }
        else
        {
            if (!Source.GetALife(Before) || !Source.SetCustomData("[editor]\r\ncheck = true\r\n"))
                return false;
            Before.Flags ^= xrSDKALifeProperties::Interactive;
            if (!Source.SetALife(Before))
                return false;
        }
        NET_Packet Spawn, Update, Again;
        if (!Source.Write(Spawn, true) || !Source.WriteUpdate(Update) ||
            !Restored.CreateEntity(Section, &Spawn) || !Restored.ReadUpdate(Update) ||
            !Restored.WriteUpdate(Again) || Again.B.count != Update.B.count ||
            memcmp(Again.B.data, Update.B.data, Again.B.count) || !Restored.GetName() ||
            strcmp(Restored.GetName(), "sdk_entity"))
            return false;
        if (Graph)
        {
            LPCSTR Level = nullptr, Point = nullptr;
            u8 Received[4];
            if (!Restored.GetGraphPoint(Received, &Level, &Point) || !Level || !Point ||
                strcmp(Level, "sdk_level") || strcmp(Point, "sdk_point") || memcmp(Received, Types, sizeof(Types)))
                return false;
        }
        else if (!Restored.GetALife(After) || After.Flags != Before.Flags ||
            !Restored.CustomData() || strcmp(Restored.CustomData(), "[editor]\r\ncheck = true\r\n"))
            return false;
        xrSDKRestrictor Restriction{};
        if (Restrictor && (!Restored.GetRestrictor(Restriction) || Restriction.Type != 2 || Restriction.CheckSeparator))
            return false;
        xrSDKLevelChange Target{};
        if (Changer && (!Restored.GetLevelChange(Target) || !Target.Level || !Target.Point || !Target.Silent ||
            strcmp(Target.Level, "level01") || strcmp(Target.Point, "sdk_destination")))
            return false;
        if (Key)
        {
            struct FieldCheck { LPCSTR Key; double Expected; bool Found; } Verify{Key, Expected};
            Restored.ClassFields(&Verify, [](void* Context, const xrSDKClassField& Value)
            {
                auto& Check = *static_cast<FieldCheck*>(Context);
                if (!strcmp(Check.Key, Value.Key))
                    Check.Found = std::abs(Value.Number - Check.Expected) < 0.005;
            });
            if (!Verify.Found)
            {
                Msg("! SDK profile: %s lost %s after reopening spawn", Section, Key);
                return false;
            }
        }
        Msg("* SDK profile: %s M_SPAWN %u bytes, M_UPDATE %u bytes", Section, Spawn.B.count, Update.B.count);
    }
    return CheckSpawnChoices() && CheckNativeMultiLevel();
}

bool EditorSession::CheckInstalledLevel(LPCSTR Name)
{
    if (!Name || !*Name || strspn(Name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != strlen(Name))
        return false;
    for (LPCSTR Part : { "level", "level.geom", "level.cform", "level.ai" })
    {
        const auto Relative = xr_string(Name) + "\\" + Part;
        const auto Entry = FS.exist("$game_levels$", Relative.c_str());
        IReader* File = Entry ? FS.r_open("$game_levels$", Relative.c_str()) : nullptr;
        const bool Readable = File && File->length() >= 8;
        if (Readable)
            Msg("* SDK installed level: %s/%s, %u bytes, %s", Name, Part, File->length(),
                Entry->vfs == u32(-1) ? "loose" : "archive");
        if (File)
            FS.r_close(File);
        if (!Readable)
            return false;
    }
    for (LPCSTR Mask : { "*.object", "*.level", "*.skl", "*.skls", "*.omf" })
    {
        FS_FileSet Files;
        FS.file_list(Files, "$game_data$", FS_ListFiles, Mask);
        const auto Archived = std::count_if(Files.begin(), Files.end(), [](const FS_File& Item)
        {
            return !!(Item.attrib & FS_File::flVFS);
        });
        Msg("* SDK installed level: %s under game data: %zu files (%zu archived)",
            Mask, Files.size(), size_t(Archived));
    }
    return true;
}

// Author the profile's own spawn packets on the supplied arena before a Play test.
bool EditorSession::PreparePlayScene(LPCSTR File, LPCSTR Neighbor, bool StartLevel)
{
    if (!ExecCommand(COMMAND_LOAD, xr_string(File)) || !Scene.ObjCount())
        return false;
    auto Spawn = Scene.GetOTool(OBJCLASS_SPAWNPOINT);
    if (!Spawn || !Spawn->GetObjects().empty())
        return false;
    char ActorSection[] = "actor", PointSection[] = "graph_point";
    for (char* Section : { ActorSection, PointSection })
    {
        if (Section == ActorSection && !StartLevel)
            continue;
        auto Object = static_cast<CSpawnPoint*>(Spawn->CreateObject(Section, Section));
        if (!Object || !Object->m_SpawnData.Valid())
        {
            xr_delete(Object);
            return false;
        }
        if (Section == PointSection && Neighbor)
        {
            const u8 Locations[] = {0, 0, 0, 0};
            if (!Object->m_SpawnData.m_Data.SetGraphPoint(Locations, Neighbor, PointSection))
            {
                xr_delete(Object);
                return false;
            }
        }
        Object->NumSetPosition(Fvector().set(0.f, 1.f, 11.3f));
        Object->UpdateTransform(true);
        Scene.AppendObject(Object, false);
    }
    return Scene.BuildGameGraph() && ExecCommand(COMMAND_SAVE, xr_string(File), 66);
}

bool EditorSession::CheckWorldProject(LPCSTR First, LPCSTR Second)
{
    // Both source files belong to the explicitly selected acceptance project.
    // Never edit an existing spawn layer. Already prepared scenes are only exported.
    const LPCSTR Documents[] = { First, Second };
    shared_str Levels[2];
    for (unsigned I = 0; I < 2; ++I)
    {
        if (!ExecCommand(COMMAND_LOAD, xr_string(Documents[I])))
            return false;
        Levels[I] = Scene.m_LevelOp.m_FNLevelPath;
    }
    if (!Levels[0].size() || !Levels[1].size() || Levels[0] == Levels[1])
        return false;
    for (unsigned I = 0; I < 2; ++I)
    {
        if (!ExecCommand(COMMAND_LOAD, xr_string(Documents[I])))
            return false;
        auto Spawn = Scene.GetOTool(OBJCLASS_SPAWNPOINT);
        if (!Spawn)
            return false;
        if (Spawn->GetObjects().empty() && !PreparePlayScene(Documents[I], *Levels[1 - I], I == 0))
            return false;
        if (!ExecCommand(COMMAND_LOAD, xr_string(Documents[I])) || !Scene.ExportPlayLevel())
            return false;
        auto Nav = static_cast<ESceneAIMapTool*>(Scene.GetTool(OBJCLASS_AIMAP));
        Msg("* SDK world project: exported %s, %d objects, %zu AI nodes", *Levels[I], Scene.ObjCount(), Nav->Nodes().size());
    }
    CLevelToolResources Build;
    if (!Build.Run(CLevelToolResources::BuildSpawn, "-all_levels", "all"))
        return false;
    while (Build.IsCompilerRunning())
        Build.PollCompiler();
    if (Build.BuildResult() != ERROR_SUCCESS)
        return false;
    IReader* Spawn = FS.r_open("$sdk_library$", "spawns\\all.spawn");
    if (!Spawn)
        return false;
    IReader* Graph = xrGameManager::GetGame() == EGame::SHOC ?
        FS.r_open("$sdk_library$", "game.graph") : Spawn->open_chunk(4);
    bool Valid = false;
    if (Graph)
    {
        GameGraph::CHeader Header;
        Header.load(Graph);
        if (Header.levels().size() == 2 && Header.vertex_count() == 2 && Header.edge_count() == 2)
        {
            const auto Vertices = static_cast<const GameGraph::CVertex*>(Graph->pointer());
            Valid = Vertices[0].level_id() != Vertices[1].level_id();
            for (unsigned I = 0; Valid && I < 2; ++I)
            {
                const u32 Offset = Vertices[I].edge_offset();
                if (Vertices[I].edge_count() != 1 || u64(Offset) + sizeof(GameGraph::CEdge) > u32(Graph->elapsed()))
                    Valid = false;
                else
                {
                    auto Edge = reinterpret_cast<const GameGraph::CEdge*>(static_cast<const u8*>(Graph->pointer()) + Offset);
                    Valid = Edge->vertex_id() == 1 - I && Edge->distance() > 0.f;
                }
            }
        }
        Graph->close();
    }
    FS.r_close(Spawn);
    return Valid;
}

bool EditorSession::CheckLevelPlay()
{
    const auto Finish = [](bool Result)
    {
        Msg("* SDK level play acceptance: %s", Result ? "PASS" : "FAILED");
        FlushLog();
        return false;
    };
    if (!CheckFrame)
    {
        UI->GameLighting = true;
        PlayDocument = Tools->GetEditFileName();
        PlayLevelRoot = FS.get_path("$game_levels$")->m_Path;
        PlaySpawnRoot = FS.get_path("$game_spawn$")->m_Path;
        if (!Scene.ObjCount() || g_pGameLevel || !Scene.BuildForPCPlay(!ExternalPlay))
            return Finish(false);
        SavedCount = Scene.ObjCount();
        CheckFrame = 2;
        return true;
    }
    // The engine stops calling editor frames while a gameplay level owns the device.
    if (CheckFrame == 2)
    {
        if (LTools->IsCompilerRunning())
            return true;
        if (LTools->BuildResult() != ERROR_SUCCESS)
            return Finish(false);
        ++CheckFrame;
        return true;
    }
    if (ExternalPlay && LTools->IsGameRunning())
        return true;
    UI->RedrawScene();
    if (++CheckFrame < 12)
        return true;
    return Finish(!g_pGameLevel && Active == TUI::Level && Scene.ObjCount() == SavedCount &&
        Tools->GetEditFileName() == PlayDocument && UI->GameLighting && UI->Viewport.RT.Get() != nullptr &&
        PlayLevelRoot == FS.get_path("$game_levels$")->m_Path && PlaySpawnRoot == FS.get_path("$game_spawn$")->m_Path);
}

bool EditorSession::CheckGameViewport()
{
    const auto Finish = [](bool Success)
    {
        Msg("* SDK game viewport acceptance: %s", Success ? "PASS" : "FAILED");
        FlushLog();
        return false;
    };
    if (++CheckFrame == 1)
    {
        if (!Scene.ObjCount() || g_pGameLevel)
            return Finish(false);
        UI->GameLighting = true;
        auto& Env = g_pGamePersistent->Environment();
        shared_str Cycle;
        float Time = 0.f, Best = FLT_MAX;
        for (const auto& Weather : Env.WeatherCycles)
            for (const auto Sample : Weather.second)
            {
                if (!Sample || Sample->rain_density > EPS_L || Sample->sun_color.magnitude() < 0.1f)
                    continue;
                const float Score = _abs(Sample->exec_time - 43200.f);
                if (Score < Best)
                {
                    Cycle = Weather.first;
                    Time = Sample->exec_time;
                    Best = Score;
                }
            }
        if (!Cycle.size())
            return Finish(false);
        Env.SetWeather(Cycle, true);
        Env.SetGameTime(Time, 0.f);
        Env.Invalidate();
        Msg("* SDK R4 test weather: %s at %.0f", *Cycle, Time);
        UI->ViewFlags.set(rsEnvironment, TRUE);
        UI->ViewFlags.set(rsDrawGrid, FALSE);
        UI->RedrawScene();
        return true;
    }
    UI->RedrawScene();
    if (CheckFrame < 12 || CheckFrame > 36 || CheckFrame % 6)
        return true;

    u32 Width = 0, Height = 0;
    xr_vector<u32> Pixels;
    if (!UI->Viewport.ReadPixels(Pixels, Width, Height) || Pixels.empty() ||
        Width != Device.dwWidth || Height != Device.dwHeight || g_pGameLevel)
        return Finish(false);
    if (CheckFrame == 12 || CheckFrame == 24)
    {
        GameCheckPixels.swap(Pixels);
        if (CheckFrame == 24)
        {
            const auto& Camera = UI->Camera.GetTransform();
            float Range = UI->ZFar();
            if (!Scene.RayPick(Range, Camera.c, Camera.k, nullptr))
                return Finish(false);
            auto Tool = Scene.GetOTool(OBJCLASS_LIGHT);
            auto Source = static_cast<CLight*>(Tool->CreateObject(nullptr, "sdk_viewport_point"));
            if (!Source)
                return Finish(false);
            Fvector At;
            At.mad(Camera.c, Camera.k, _max(0.f, Range - 3.f));
            Msg("* SDK viewport light sample: camera (%.2f,%.2f,%.2f), distance %.2f, point (%.2f,%.2f,%.2f)",
                Camera.c.x, Camera.c.y, Camera.c.z, Range, At.x, At.y, At.z);
            Source->NumSetPosition(At);
            Source->m_Color.set(0.15f, 0.4f, 1.f, 1.f);
            Source->m_Brightness = 8.f;
            Source->m_Range = 16.f;
            Scene.AppendObject(Source, false);
            return true;
        }
        auto Tool = Scene.GetOTool(OBJCLASS_SCENEOBJECT);
        for (auto Object : Tool->GetObjects())
        {
            if (Object->Visible())
            {
                GameCheckHidden.push_back(Object);
                Object->Show(FALSE);
            }
        }
        return !GameCheckHidden.empty() || Finish(false);
    }
    if (CheckFrame == 18 || CheckFrame == 30)
    {
        if (Pixels.size() != GameCheckPixels.size())
            return Finish(false);
        size_t Changed = 0;
        for (size_t I = 0; I < Pixels.size(); ++I)
            if (abs(int(color_get_R(Pixels[I])) - int(color_get_R(GameCheckPixels[I]))) > 12 ||
                abs(int(color_get_G(Pixels[I])) - int(color_get_G(GameCheckPixels[I]))) > 12 ||
                abs(int(color_get_B(Pixels[I])) - int(color_get_B(GameCheckPixels[I]))) > 12)
                ++Changed;
        Msg("* SDK R4 edited %s: %zu objects, %zu/%zu changed pixels",
            CheckFrame == 18 ? "geometry" : "lights", CheckFrame == 18 ? GameCheckHidden.size() : size_t(1),
            Changed, Pixels.size());
        if (CheckFrame == 30)
        {
            auto Source = Scene.FindObjectByName("sdk_viewport_point", OBJCLASS_LIGHT);
            if (!Source || !Scene.RemoveObject(Source, false, true))
                return Finish(false);
            xr_delete(Source);
        }
        for (auto Object : GameCheckHidden)
            Object->Show(TRUE);
        GameCheckHidden.clear();
        if (Changed > Pixels.size() / 200)
            return true;
        Microsoft::WRL::ComPtr<ID3D11Device> Device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
        UI->Viewport.RT->GetDevice(&Device);
        Device->GetImmediateContext(&Context);
        string_path Failed;
        xr_strcpy(Failed, GameCheckImage);
        if (auto Extension = strext(Failed))
            *Extension = 0;
        xr_strcat(Failed, "-failure.png");
        SaveEditorCapture(Device.Get(), Context.Get(), UI->Viewport, Failed);
        return Finish(false);
    }
    Microsoft::WRL::ComPtr<ID3D11Device> Graphics;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
    UI->Viewport.RT->GetDevice(&Graphics);
    Graphics->GetImmediateContext(&Context);
    if (!SaveEditorCapture(Graphics.Get(), Context.Get(), UI->Viewport, GameCheckImage))
        return Finish(false);
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> WindowTarget;
    Context->OMGetRenderTargets(1, WindowTarget.GetAddressOf(), nullptr);
    if (!WindowTarget || WindowTarget.Get() == UI->Viewport.RT.Get())
        return Finish(false);
    Microsoft::WRL::ComPtr<ID3D11Resource> Window;
    WindowTarget->GetResource(&Window);
    string_path WindowImage;
    xr_strcpy(WindowImage, GameCheckImage);
    if (auto Extension = strext(WindowImage))
        *Extension = 0;
    xr_strcat(WindowImage, "-editor.png");
    return Finish(SUCCEEDED(D3DX11SaveTextureToFileA(Context.Get(), Window.Get(), D3DX11_IFF_PNG, WindowImage)));
}

bool EditorSession::CheckLevelRoundTrip(LPCSTR Source)
{
    string_path Local;
    FS.update_path(Local, "$local_root$", "");
    const xr_string Folder = xr_string(Local) + make_string("level-acceptance-%lu", GetCurrentProcessId()).c_str();
    if (!CreateDirectoryA(Folder.c_str(), nullptr))
        return false;
    CheckFolder = Folder;
    const auto Recent = EPrefs->scene_recent_list;
    const xr_string File = Folder + "\\edited.level";
    const auto Run = [&]()
    {
        xr_string Document = Source;
        const bool NewScene = !stricmp(Source, "new");
        constexpr LPCSTR ActorData = "[sdk_acceptance]\r\nvalue = actor\r\n[sdk_second]\r\nvalue = 17";
        if (NewScene)
        {
            if (!ExecCommand(COMMAND_CLEAR))
                return false;
            auto Spawn = Scene.GetOTool(OBJCLASS_SPAWNPOINT);
            if (!Spawn)
                return false;
            char Section[] = "actor";
            auto Actor = static_cast<CSpawnPoint*>(Spawn->CreateObject(Section, "sdk_player_start"));
            if (!Actor || !Actor->m_SpawnData.Section.size() || !Actor->m_SpawnData.m_Data.SetCustomData(ActorData))
            {
                xr_delete(Actor);
                return false;
            }
            Scene.AppendObject(Actor, false);
            Scene.UndoSave();
            Document = Folder + "\\source.level";
            if (!ExecCommand(COMMAND_SAVE, Document, 66) || !ExecCommand(COMMAND_CLEAR))
                return false;
        }
        if (!ExecCommand(COMMAND_LOAD, Document))
            return false;
        const int Before = Scene.ObjCount();
        Msg("* SDK acceptance: loaded %s (%d objects)", Document.c_str(), Before);
        auto LightTool = Scene.GetOTool(OBJCLASS_LIGHT);
        if (!LightTool || Scene.FindObjectByName("sdk_acceptance_light", OBJCLASS_LIGHT))
            return false;
        auto Light = LightTool->CreateObject(nullptr, "sdk_acceptance_light");
        if (!Light)
            return false;
        Fvector Position = Fvector().set(3.25f, 4.5f, 7.f);
        Light->NumSetPosition(Position);
        Scene.AppendObject(Light, false);
        Scene.UndoSave();
        if (!ExecCommand(COMMAND_SAVE, File, 66) || Scene.IsModified() || !FS.exist(File.c_str()) ||
            !ExecCommand(COMMAND_CLEAR) || Scene.ObjCount() || !ExecCommand(COMMAND_LOAD, File))
            return false;
        auto Restored = Scene.FindObjectByName("sdk_acceptance_light", OBJCLASS_LIGHT);
        if (!Restored || !Restored->GetPosition().similar(Position) || Scene.ObjCount() != Before + 1)
            return false;
        if (NewScene)
        {
            auto Actor = static_cast<CSpawnPoint*>(Scene.FindObjectByName("sdk_player_start", OBJCLASS_SPAWNPOINT));
            LPCSTR Text = Actor ? Actor->m_SpawnData.m_Data.CustomData() : nullptr;
            if (!Text || xr_strcmp(Text, ActorData))
                return false;
            Msg("* SDK acceptance: both custom-data sections restored on native actor");
        }
        Msg("* SDK acceptance: reopened %d objects, edited light at %.2f %.2f %.2f",
            Scene.ObjCount(), Position.x, Position.y, Position.z);
        if (!Activate(TUI::Actor) || !Activate(TUI::Particles) || !Activate(TUI::Shaders) || !Activate(TUI::Level))
            return false;
        return !!ExecCommand(COMMAND_CLEAR) && CheckProfileEntities();
    };
    const bool Passed = Run();
    EPrefs->scene_recent_list = Recent;
    return Passed;
}

bool EditorSession::VerifyWorkspaces()
{
    const auto Check = [](bool Ok, LPCSTR Step)
    {
        Msg("* SDK check %s: %s", Step, Ok ? "OK" : "FAILED");
        FlushLog();
        return Ok;
    };
    // Read the upper middle of the actual editor target. This catches a
    // missing sky even when AXR has successfully interpolated the descriptors.
    const auto SkyBrightness = []()
    {
        xr_vector<u32> Pixels;
        u32 W = 0, H = 0;
        if (!UI->Viewport.ReadPixels(Pixels, W, H) || W < 16 || H < 16)
            return -1.f;
        u64 Total = 0;
        unsigned Count = 0;
        for (u32 Y = H * 3 / 4; Y < H * 7 / 8; Y += 3)
            for (u32 X = W / 4; X < W * 3 / 4; X += 3)
            {
                const u32 C = Pixels[Y * W + X];
                Total += color_get_R(C) + color_get_G(C) + color_get_B(C);
                ++Count;
            }
        return float(Total) / (3.f * Count);
    };
    const auto InspectCommands = []()
    {
        unsigned Count = 0;
        const auto& Table = GetEditorCommands();
        for (unsigned Index = 0; Index < Table.size(); ++Index)
        {
            const auto Cmd = Table[Index];
            if (!Cmd)
                continue;
            if (Cmd->idx != Index || Cmd->command.empty() || !*Cmd->Name())
                return false;
            for (const auto Shortcut : Cmd->sub_commands)
                if (Shortcut->parent != Cmd)
                    return false;
            Msg("* SDK binding %s %s", UI->EditorName(), Cmd->Name());
            ++Count;
        }
        Msg("* SDK check %s bindings: %u", UI->EditorName(), Count);
        return Count && Table.size() > COMMAND_SAVE && Table[COMMAND_SAVE];
    };

    switch (CheckFrame++)
    {
    case 0:
    {
        const auto Import = FS.get_path("$import$");
        if (!Check(Import->m_DefExt && !stricmp(Import->m_DefExt,
            "*.object;*.lwo;*.txt;*.xr;*.wav;*.obj;*.ltx;*.cpp"), "project import and export filters"))
            return false;
        string_path Root;
        FS.update_path(Root, "$local_root$", "");
        const xr_string Workspace = xr_string(Root) + "workspace-checks-" +
            make_string("%lu", GetCurrentProcessId()).c_str();
        if (!Check(CreateDirectoryA(Workspace.c_str(), nullptr) != FALSE, "exclusive workspace"))
            return false;
        CheckFolder = Workspace;
    }
        Msg("* SDK check begin");
        return Check(InspectCommands() && !!ExecCommand(COMMAND_LIBRARY_EDITOR), "level commands and object library");
    case 1:
        if (!Check(UI->GetEState() == esEditLibrary && Scene.locked(), "object library"))
            return false;
        {
            auto Library = UIEditLibrary::Form;
            Library->m_Preview = true;
            Library->OnPreviewClick();
            Library->m_ObjectList->SelectItem("editor\\pcube");
            CheckFrame = 110;
            return Check(Library->m_Selected && Library->m_pEditObjects.size() == 1 &&
                Library->m_pEditObjects.front()->GetReference() &&
                !stricmp(Library->m_pEditObjects.front()->RefName(), "editor\\pcube"), "select object library cube");
        }
    case 110:
    {
        auto Library = UIEditLibrary::Form;
        Library->m_ObjectList->SelectItem("editor\\shadertest_sphere");
        return Check(Library->m_pEditObjects.size() == 1 && Library->m_pEditObjects.front()->GetReference() &&
            !stricmp(Library->m_pEditObjects.front()->RefName(), "editor\\shadertest_sphere"),
            "switch object library preview");
    }
    case 111:
    {
        auto Library = UIEditLibrary::Form;
        auto Sphere = Library->m_pEditObjects.front()->GetReference();
        const auto Lwo = CheckFolder + "\\sphere.lwo";
        const auto Obj = CheckFolder + "\\sphere.obj";
        if (!Check(Sphere->ExportLWO(Lwo.c_str()) && CheckLightWave(Sphere, Lwo),
                "export library sphere with legacy UV references") ||
            !Check(Sphere->ExportOBJ(Obj.c_str()) && FS.exist(Obj.c_str()) &&
                FS.exist((CheckFolder + "\\sphere.mtl").c_str()), "export library sphere OBJ and MTL"))
            return false;
        Library->m_Preview = false;
        Library->OnPreviewClick();
        if (!Check(Library->m_pEditObjects.empty() && Library->m_Selected, "release preview and keep selection"))
            return false;
        Library->m_Preview = true;
        Library->OnPreviewClick();
        if (!Check(Library->m_pEditObjects.size() == 1 && Library->m_pEditObjects.front()->GetReference(),
            "restore selected model"))
            return false;
        Library->OnItemFocused(nullptr);
        if (!Check(!Library->m_Current && !Library->m_Selected && !Library->m_RealTexture &&
            Library->m_pEditObjects.empty(), "clear object library selection"))
            return false;
        CheckFrame = 2;
        UIEditLibrary::Close();
        return Check(!Scene.locked() && UI->GetEState() == esEditScene, "back to scene");
    }
    case 2:
    {
        string_path File;
        FS.update_path(File, "$maps$", "map_test.level");
        OpenDocument(File);
        if (!Check(Scene.ObjCount() > 0 && !Scene.IsModified(), "load donor level"))
            return false;
        xr_vector<std::pair<CSceneObject*, CEditableObject*>> ActiveModels;
        for (auto Item : Scene.ListObj(OBJCLASS_SCENEOBJECT))
        {
            auto Object = static_cast<CSceneObject*>(Item);
            ActiveModels.emplace_back(Object, Object->GetReference());
        }
        if (!Check(!ActiveModels.empty() && !!ExecCommand(COMMAND_CLEAN_LIBRARY) &&
            std::all_of(ActiveModels.begin(), ActiveModels.end(), [](const auto& Pair)
            {
                return Pair.second && Pair.first->GetReference() == Pair.second && Pair.first->GetFaceCount();
            }) && !Scene.IsModified(), "clean library while level references are live"))
            return false;
        if (!g_pGamePersistent)
            return false;
        auto& Env = g_pGamePersistent->Environment();
        if (!Check(Env.CurrentEnv && !Env.WeatherCycles.empty(), "AXR weather cycles"))
            return false;
        SavedWeather = EPrefs->sWeather;
        SavedCycle = Env.CurrentCycleName;
        SavedFlags = UI->ViewFlags;
        SavedSpeed = EPrefs->env_speed;
        SavedTime = Env.GetGameTime();
        float Peak = -1.f;
        for (const auto& Cycle : Env.WeatherCycles)
        {
            for (const auto Item : Cycle.second)
            {
                if (!Item)
                    continue;
                if (Item->rain_density > Peak)
                {
                    Peak = Item->rain_density;
                    RainCycle = Cycle.first;
                    RainTime = Item->exec_time;
                }
                if (fis_zero(Item->rain_density) && (!DryCycle.size() ||
                    _abs(Item->exec_time - 43200.f) < _abs(DryTime - 43200.f)))
                {
                    DryCycle = Cycle.first;
                    DryTime = Item->exec_time;
                }
            }
        }
        if (!Check(Peak > 0 && DryCycle.size(), "dry and wet weather descriptors"))
            return false;
        {
            Fvector HPB = Scene.Document.HPB;
            Fvector Pos = Scene.Document.Position;
            HPB.y = -0.10f;
            Pos.y = 5.f;
            UI->Camera.Set(HPB, Pos);
            UI->ViewFlags.set(rsDrawGrid, FALSE);
        }
        UI->ViewFlags.set(rsEnvironment | rsFog, TRUE);
        UI->ViewFlags.set(rsRenderRealTime, FALSE);
        EPrefs->sWeather = DryCycle;
        EPrefs->env_speed = 24.f;
        Env.SetGameTime(DryTime, 24.f);
        UIWeatherPropForm::Restore();
        UI->RedrawScene();
        PreviewStart = GetTickCount64();
        CheckFrame = 30;
        return true;
    }
    case 30:
    {
        if (SDKArgument(L"-sdk_check_weather") && GetTickCount64() - PreviewStart < 11000)
        {
            --CheckFrame;
            return true;
        }
        auto& Env = g_pGamePersistent->Environment();
        Msg("* SDK weather %s time=%.0f rain=%.3f fog=%.1f", *Env.CurrentCycleName,
            Env.GetGameTime(), Env.CurrentEnv->rain_density, Env.CurrentEnv->fog_far);
        const bool Valid = Env.CurrentCycleName == DryCycle && fis_zero(Env.CurrentEnv->rain_density) &&
            _valid(Env.CurrentEnv->fog_far) && Env.CurrentEnv->fog_far > Env.CurrentEnv->fog_near;
        DrySky = SkyBrightness();
        EPrefs->sWeather = RainCycle;
        SavedCollision = EPrefs->RainCollision;
        SavedRoof = EPrefs->RainOnRoof;
        EPrefs->RainCollision = EPrefs->RainOnRoof = TRUE;
        SceneWeatherPick = Scene.PickSceneObject;
        Scene.PickSceneObject.bind(this, &EditorSession::CheckWeatherPick);
        Env.SetGameTime(RainTime, 24.f);
        UIWeatherPropForm::Restore();
        UI->RedrawScene();
        CheckFrame = 31;
        WeatherCheckResult = Check(Valid && !!ExecCommand(COMMAND_WEATHER_PROPERTIES), "dry weather and properties window");
        return true;
    }
    case 31:
    {
        auto& Env = g_pGamePersistent->Environment();
        Msg("* SDK weather %s time=%.0f rain=%.3f fog=%.1f", *Env.CurrentCycleName,
            Env.GetGameTime(), Env.CurrentEnv->rain_density, Env.CurrentEnv->fog_far);
        UIWeatherPropForm::Close();
        const bool Valid = Env.CurrentCycleName == RainCycle && Env.CurrentEnv->rain_density > EPS_L &&
            _valid(Env.CurrentEnv->fog_far) && Env.CurrentEnv->fog_far > Env.CurrentEnv->fog_near;
        WeatherCheckResult &= Check(Valid, "wet weather in level viewport");
        const float WetSky = SkyBrightness();
        Msg("* SDK weather sky brightness %.1f -> %.1f", DrySky, WetSky);
        WeatherCheckResult &= Check(WetSky >= 0 && DrySky > WetSky + 5, "day and night sky pixels");
        float DayDistance = FLT_MAX;
        for (const auto& Cycle : Env.WeatherCycles)
            for (const auto Item : Cycle.second)
                if (Item && Item->rain_density > 0.3f && _abs(Item->exec_time - 43200.f) < DayDistance)
                {
                    DayDistance = _abs(Item->exec_time - 43200.f);
                    RainCycle = Cycle.first;
                    RainTime = Item->exec_time;
                }
        Env.SetWeather(RainCycle, true);
        Env.SetGameTime(RainTime, 24.f);
        Env.Invalidate();
        UI->ViewFlags.set(rsRenderRealTime, TRUE);
        CheckFrame = 32;
        PreviewStart = GetTickCount64();
        UI->RedrawScene();
        return true;
    }
    case 32:
    {
        // Drops are born above the viewpoint. Run the same realtime frames as
        // the weather editor before capturing them at camera height.
        if (GetTickCount64() - PreviewStart < 2500)
        {
            --CheckFrame;
            return true;
        }
        string_path Image;
        if (SDKArgument(L"-sdk_check_weather_image", Image, sizeof(Image)))
        {
            Microsoft::WRL::ComPtr<ID3D11Device> Device;
            Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
            UI->Viewport.RT->GetDevice(&Device);
            Device->GetImmediateContext(&Context);
            WeatherCheckResult &= Check(SaveEditorCapture(Device.Get(), Context.Get(), UI->Viewport, Image),
                "save daylight rain from the actual viewport");
        }
        Msg("* SDK daylight rain: %s at %.0f", *RainCycle, RainTime);
        CheckFrame = 33;
        return true;
    }
    case 33:
    {
        if (SDKArgument(L"-sdk_check_weather") && GetTickCount64() - PreviewStart < 12000)
        {
            --CheckFrame;
            return true;
        }
        // Stand under a surface from the loaded level and exercise the roof
        // sample through the normal weather pass on the following frame.
        BeforeRoof = RoofHits;
        const Fvector Down = {0.f, -1.f, 0.f};
        for (auto Object : Scene.GetOTool(OBJCLASS_SCENEOBJECT)->GetObjects())
        {
            Fbox Box;
            if (!Object->Visible() || !Object->GetBox(Box))
                continue;
            Fvector Position;
            Box.getcenter(Position);
            Position.y = Box.max.y + 1.f;
            float Distance = 50.f;
            if (!SceneWeatherPick(Distance, Position, Down, nullptr))
                continue;
            Position.y -= Distance + 1.7f;
            UI->Camera.Set(Scene.Document.HPB, Position);
            break;
        }
        UI->RedrawScene();
        CheckFrame = 34;
        return true;
    }
    case 34:
    {
        auto& Env = g_pGamePersistent->Environment();
        Scene.PickSceneObject = SceneWeatherPick;
        EPrefs->RainCollision = SavedCollision;
        EPrefs->RainOnRoof = SavedRoof;
        Msg("* SDK rain: %u drop rays (%u hits), %u roof rays (%u hits)", RainRays, RainHits, RoofRays, RoofHits);
        WeatherCheckResult &= Check(RainRays > 0, "R4 raindrops query the edited scene");
        if (FS.exist("$game_sounds$", "ambient\\rainonroof.ogg"))
            WeatherCheckResult &= Check(RoofRays > 0 && RoofHits > BeforeRoof, "roof audio hits a level surface above the editor camera");
        UI->Camera.Set(Scene.Document.HPB, Scene.Document.Position);
        UI->ViewFlags = SavedFlags;
        EPrefs->sWeather = SavedWeather;
        EPrefs->env_speed = SavedSpeed;
        Env.SetGameTime(SavedTime, SavedSpeed);
        if (SavedCycle.size())
            Env.SetWeather(SavedCycle, true);
        UIWeatherPropForm::Restore();
        UI->RedrawScene();
        CheckFrame = 3;
        return WeatherCheckResult;
    }
    case 3:
    {
        auto Key = [](WPARAM Code)
        {
            const LPARAM Scan = LPARAM(MapVirtualKeyA(UINT(Code), MAPVK_VK_TO_VSC)) << 16;
            SendMessageA(Device.m_hWnd, WM_KEYDOWN, Code, Scan | 1);
            SendMessageA(Device.m_hWnd, WM_KEYUP, Code, Scan | 0xc0000001);
        };
        Key('2');
        if (!Check(LTools->GetTarget() == OBJCLASS_LIGHT, "switch to light tool via window shortcut"))
            return false;
        Key('A');
        if (!Check(LTools->GetAction() == etaAdd, "activate add via window shortcut"))
            return false;
        Key(VK_ESCAPE);
        Key('1');
        if (!Check(LTools->GetTarget() == OBJCLASS_SCENEOBJECT && LTools->GetAction() == etaSelect,
            "return to scene selection via Escape and 1"))
            return false;
    }
        if (!Check(!!ExecCommand(COMMAND_SCENE_HIGHLIGHT_TEXTURE, xr_string("user\\user_floor_dirty_gr")),
                "highlight scene texture"))
            return false;
        Tools->ClearDebugDraw();
        for (auto It = Scene.FirstTool(); It != Scene.LastTool(); ++It)
            if (It->second && It->first != OBJCLASS_DUMMY)
                Msg("* SDK layer %s enabled=%d objects=%d", It->second->ClassName(), int(It->second->IsEnabled()), Scene.GetOTool(It->first) ? int(Scene.ListObj(It->first).size()) : -1);
        {
            const auto& Spawns = Scene.ListObj(OBJCLASS_SPAWNPOINT);
            const auto RootCount = std::count_if(Spawns.begin(), Spawns.end(), [](CCustomObject* Object) { return !Object->GetOwner(); });
            if (!Check(Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25 &&
                Scene.ListObj(OBJCLASS_WAY).size() == 2 && Spawns.size() == 19 && RootCount == 13,
                "25 objects, 2 routes, 13 root and 6 grouped spawn points"))
                return false;
        }
        if (!Check(!!ExecCommand(COMMAND_READONLY_TARGET, OBJCLASS_WAY, TRUE) &&
            !Scene.GetTool(OBJCLASS_WAY)->IsEditable() && !!ExecCommand(COMMAND_READONLY_TARGET, OBJCLASS_WAY, FALSE) &&
            Scene.GetTool(OBJCLASS_WAY)->IsEditable(), "toggle read-only routes"))
            return false;
        return Check(!!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_WAY, FALSE) &&
            Scene.ListObj(OBJCLASS_WAY).empty() && !Scene.GetTool(OBJCLASS_WAY)->IsEnabled(), "unload routes");
    case 4:
        if (!Check(!!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_WAY, TRUE) &&
            Scene.ListObj(OBJCLASS_WAY).size() == 2 && Scene.GetTool(OBJCLASS_WAY)->IsEnabled(), "load routes"))
            return false;
        if (!Check(!!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_SPAWNPOINT, FALSE) &&
            Scene.ListObj(OBJCLASS_SPAWNPOINT).size() == 6 && !!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_SPAWNPOINT, TRUE) &&
            Scene.ListObj(OBJCLASS_SPAWNPOINT).size() == 19, "preserve grouped spawns across layer reload"))
            return false;
        if (!Check(!!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_GROUP, FALSE) && Scene.ListObj(OBJCLASS_GROUP).empty() &&
            Scene.ListObj(OBJCLASS_SPAWNPOINT).size() == 13 && !!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_GROUP, TRUE) &&
            Scene.ListObj(OBJCLASS_GROUP).size() == 5 && Scene.ListObj(OBJCLASS_SPAWNPOINT).size() == 19,
            "reload group.part and group.part1 with six children"))
            return false;
        return Check(!!ExecCommand(COMMAND_TOGGLE_AIMAP_VISIBILITY) && !!ExecCommand(COMMAND_TOGGLE_AIMAP_VISIBILITY),
            "toggle AI map visibility");
    case 5:
    {
        if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SPAWNPOINT))
            return false;
        auto VerifyGraph = [&](const Fvector& Position)
        {
            auto Selected = Scene.FindObjectByName("test_graph_point", OBJCLASS_SPAWNPOINT);
            if (!Selected || !Selected->GetPosition().similar(Position) || !Scene.BuildGameGraph() || !Scene.m_game_graph)
                return false;
            auto& Graph = *Scene.m_game_graph;
            const auto Count = Graph.header().vertex_count();
            unsigned Points = 0;
            for (const auto Item : Scene.ListObj(OBJCLASS_SPAWNPOINT))
            {
                auto Point = dynamic_cast<CSpawnPoint*>(Item);
                unsigned char Locations[4] = {};
                if (!Point || !Point->m_SpawnData.m_Data.GetGraphPoint(Locations))
                    continue;
                ++Points;
                bool Found = false;
                for (u32 Index = 0; Index < Count && !Found; ++Index)
                {
                    const auto Vertex = Graph.vertex(Index);
                    Found = Vertex->game_point().similar(Point->GetPosition()) &&
                        !memcmp(Vertex->vertex_type(), Locations, sizeof(Locations));
                }
                if (!Found)
                {
                    Msg("! SDK graph missing point %s in %u vertices", Item->GetName(), u32(Count));
                    return false;
                }
            }
            Msg("* SDK graph %u points, %u vertices", Points, u32(Count));
            return Points == 11 && Points == Count;
        };
        auto Point = Scene.FindObjectByName("test_graph_point", OBJCLASS_SPAWNPOINT);
        if (!Check(Point && VerifyGraph(Point->GetPosition()), "AXR graph points match game graph"))
            return false;
        {
            auto Level = Scene.m_level_graph.get();
            auto Graph = Scene.m_game_graph.get();
            if (!Level || !Graph)
                return false;
            CMemoryWriter Serialized, Second;
            Graph->save(Serialized);
            Graph->save(Second);
            IReader Packed(Serialized.pointer(), Serialized.size());
            if (!Check(Serialized.size() == Second.size() && !memcmp(Serialized.pointer(), Second.pointer(), Second.size()) &&
                CheckSpawnGraph(Packed, Level, ExpectedPointCount), "verify packed game graph offsets and death point links"))
                return false;
            CPatrolPathStorage Live, Compiled, Loaded;
            auto& Ways = Scene.ListObj(OBJCLASS_WAY);
            if (!Check(Live.load_editor(Level, &Graph->cross_table(), Graph, Ways), "load patrols into editor graph"))
                return false;
            ObjectList Repeated = Ways;
            Repeated.push_back(Ways.front());
            CPatrolPathStorage Invalid;
            if (!Check(!Invalid.load_editor(Level, &Graph->cross_table(), Graph, Repeated) &&
                Invalid.load_editor(Level, &Graph->cross_table(), Graph, Ways), "reject duplicate patrol without partial load"))
                return false;
            SExportStreams Output;
            if (!Check(Scene.GetOTool(OBJCLASS_WAY)->ExportGame(&Output) && Output.patrolpath.chunk == 2,
                "export both patrol routes"))
                return false;
            CMemoryWriter Game, SceneRoutes, GameRoutes, Reloaded;
            Game.w_chunk(WAY_PATROLPATH_CHUNK, Output.patrolpath.stream.pointer(), Output.patrolpath.stream.size());
            IReader Raw(Game.pointer(), Game.size());
            Compiled.load_raw(Level, &Graph->cross_table(), Graph, Raw);
            Live.save(SceneRoutes);
            Compiled.save(GameRoutes);
            if (!Check(Live.patrol_paths().size() == 2 && Compiled.patrol_paths().size() == 2 &&
                SceneRoutes.size() == GameRoutes.size() &&
                !memcmp(SceneRoutes.pointer(), GameRoutes.pointer(), GameRoutes.size()),
                "live and exported patrol routes match byte for byte"))
                return false;
            ExpectedRoutes.assign(SceneRoutes.pointer(), SceneRoutes.pointer() + SceneRoutes.size());
            IReader Input(SceneRoutes.pointer(), SceneRoutes.size());
            Loaded.load(Input);
            Loaded.save(Reloaded);
            if (!Check(Loaded.patrol_paths().size() == 2 && Reloaded.size() == SceneRoutes.size() &&
                !memcmp(Reloaded.pointer(), SceneRoutes.pointer(), Reloaded.size()), "reload patrol graph for all.spawn"))
                return false;
        }
        Fvector Initial = Point->GetPosition(), RaisedPoint = Initial;
        RaisedPoint.y += 0.05f;
        Point->NumSetPosition(RaisedPoint);
        Point->UpdateTransform(true);
        Scene.UndoSave();
        if (!Check(VerifyGraph(RaisedPoint), "rebuild edited graph point") ||
            !Check(!!ExecCommand(COMMAND_UNDO) && VerifyGraph(Initial), "rebuild graph after undo") ||
            !Check(!!ExecCommand(COMMAND_REDO) && VerifyGraph(RaisedPoint) && !!ExecCommand(COMMAND_UNDO) &&
                VerifyGraph(Initial), "redo graph edit and restore"))
            return false;
        // Spawn visuals are rebuilt by CSpawnPoint::OnFrame after undo.
        CheckFrame = 49;
        return true;
    }
    case 49:
    {
        Scene.SelectObjects(false, OBJCLASS_SPAWNPOINT);
        auto Actor = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("zaton_actor", OBJCLASS_SPAWNPOINT));
        if (!Check(Actor && Actor->ObjectKinematics(), "actor spawn kinematics"))
            return false;
        {
            auto& Data = Actor->m_SpawnData;
            xrSDKALifeProperties Before{}, Reopened{};
            if (!Data.m_Data.GetALife(Before))
                return false;
            PropItemVec Fields;
            Data.FillProp("Spawn", Fields);
            LPCSTR Current = Data.m_Data.CustomData();
            if (!Current)
                return false;
            const xr_string OriginalData = Current;
            const shared_str NewData("[sdk_check]\r\nvalue = 42\r\n");
            bool TextChanged = false;
            bool Changed = false;
            for (auto Field : Fields)
            {
                if (strstr(Field->Key(), "Custom data"))
                    TextChanged = Field->ApplyValue<RTextValue, shared_str>(NewData);
                if (strstr(Field->Key(), "ALife\\Interactive"))
                {
                    Flags32 Flags;
                    Flags.assign(Before.Flags ^ xrSDKALifeProperties::Interactive);
                    Changed = Field->ApplyValue<Flag32Value, Flags32>(Flags);
                }
                xr_delete(Field);
            }
            NET_Packet Packet;
            xrSEFactoryManager Reloaded;
            const bool Saved = Data.m_Data.Write(Packet, true) && Reloaded.CreateEntity(*Data.Section, &Packet) &&
                Reloaded.GetALife(Reopened) && Reopened.Flags == (Before.Flags ^ xrSDKALifeProperties::Interactive) &&
                Reopened.StoryID == Before.StoryID && Reopened.SpawnStoryID == Before.SpawnStoryID;
            const bool TextSaved = TextChanged && Reloaded.CustomData() && !strcmp(Reloaded.CustomData(), *NewData);
            if (!Check(Data.m_Data.SetCustomData(OriginalData.c_str()) && TextSaved,
                    "edit multiline custom data in properties and reopen native spawn") ||
                !Check(Data.m_Data.SetALife(Before) && Changed && Saved, "edit actor A-Life flag in properties and reopen native spawn"))
                return false;
        }
        {
            auto Lamp = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("light_uglovaya_1_glass_0000", OBJCLASS_SPAWNPOINT));
            if (!Lamp)
                return false;
            auto& Data = Lamp->m_SpawnData;
            PropItemVec Fields;
            Data.FillProp("Spawn", Fields);
            float Original = 0.f;
            bool Changed = false;
            for (auto Item : Fields)
            {
                if (strstr(Item->Key(), "Light\\Main\\Range"))
                {
                    auto Value = dynamic_cast<FloatValue*>(Item->GetFrontValue());
                    if (Value)
                    {
                        Original = Value->GetValue();
                        Changed = Item->ApplyValue<FloatValue, float>(17.25f);
                    }
                }
                xr_delete(Item);
            }
            NET_Packet Packet;
            xrSEFactoryManager Reloaded;
            const bool Saved = Changed && Data.m_Data.Write(Packet, true) && Reloaded.CreateEntity(*Data.Section, &Packet);
            bool Correct = false;
            Reloaded.ClassFields(&Correct, [](void* Context, const xrSDKClassField& Field)
            {
                if (!strcmp(Field.Key, "Light\\Main\\Range"))
                    *static_cast<bool*>(Context) = Field.Number == 17.25;
            });
            if (!Check(Saved && Correct && Data.m_Data.SetClassField({"Light\\Main\\Range", xrSDKClassField::Decimal, Original}),
                "edit lamp range in stock Properties and reopen native lamp"))
                return false;
        }
        {
            // The legacy editor knows only the prefix ending at AssignShapes.
            const auto Create = reinterpret_cast<xrSDKCreateEntity>(
                GetProcAddress(GetModuleHandleW(L"xrGame.dll"), "xrSDK_CreateEntity"));
            xrSDKEntity Legacy{};
            auto Tail = reinterpret_cast<u8*>(&Legacy) + xrSDKEntityV1Size;
            const auto End = reinterpret_cast<u8*>(&Legacy) + sizeof(Legacy);
            std::fill(Tail, End, u8(0xA5));
            const bool Created = Create && Create(*Actor->m_SpawnData.Section, xrSDKEntityV1Size, &Legacy);
            const bool Intact = Created && std::all_of(Tail, End, [](u8 Byte) { return Byte == 0xA5; });
            if (Created)
                Legacy.Destroy(Legacy.Object);
            if (!Check(Intact, "legacy entity factory writes only the V1 prefix"))
                return false;

            auto Point = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("test_graph_point", OBJCLASS_SPAWNPOINT));
            u8 Locations[4], ReadLocations[4];
            LPCSTR Level = nullptr, Target = nullptr;
            if (!Point || !Point->m_SpawnData.m_Data.GetGraphPoint(Locations, &Level, &Target))
                return false;
            const xr_string BeforeLevel = Level ? Level : "", BeforeTarget = Target ? Target : "";
            auto& Data = Point->m_SpawnData;
            PropItemVec Fields;
            Data.FillProp("Spawn", Fields);
            bool Changed = false;
            for (auto Field : Fields)
            {
                if (strstr(Field->Key(), "Connection\\Point name"))
                    Changed = Field->ApplyValue<RTextValue, shared_str>(shared_str("sdk_link"));
                xr_delete(Field);
            }
            NET_Packet Packet;
            xrSEFactoryManager Reloaded;
            const bool Reopened = Changed && Data.m_Data.Write(Packet, true) &&
                Reloaded.CreateEntity(*Data.Section, &Packet) &&
                Reloaded.GetGraphPoint(ReadLocations, &Level, &Target) && Target && !strcmp(Target, "sdk_link") &&
                !memcmp(ReadLocations, Locations, sizeof(Locations)) && BeforeLevel == (Level ? Level : "");
            if (!Check(Data.m_Data.SetGraphPoint(Locations, BeforeLevel.c_str(), BeforeTarget.c_str()) && Reopened,
                "edit graph point connection in properties and reopen native spawn"))
                return false;
        }
        auto EntityPicker = UIChooseForm::GetEvents(smEntityType);
        ChooseItemVec Sections;
        if (EntityPicker)
            EntityPicker->on_fill(Sections, nullptr);
        if (!Check(!Sections.empty() && pSettings->line_exist(*Sections.front().name, "$spawn"),
            "enumerate spawn sections from profile"))
            return false;
        {
            char Section[] = "fireball_zone";
            auto Zone = static_cast<CSpawnPoint*>(Scene.GetOTool(OBJCLASS_SPAWNPOINT)->CreateObject(Section, "sdk_motion"));
            bool Played = false, Missing = false;
            if (Zone && Zone->m_SpawnData.m_Motion)
            {
                auto& Data = Zone->m_SpawnData;
                const shared_str Name = "artefact_test_fireball_1_cam.anm";
                auto Picker = UIChooseForm::GetEvents(smGameAnim);
                ChooseItemVec Choices;
                if (Picker)
                    Picker->on_fill(Choices, nullptr);
                const bool Listed = std::count_if(Choices.begin(), Choices.end(),
                    [&](const SChooseItem& Item) { return Item.name == Name; }) == 1;
                Data.MotionName = "sdk_absent_motion.anm";
                Data.OnChangeMotion(nullptr);
                Missing = !Data.m_Motion->animator;
                Data.MotionName = Name;
                Data.OnChangeMotion(nullptr);
                auto Animator = Data.m_Motion->animator;
                Played = Listed && Animator && Animator->m_Current && Animator->IsPlaying() &&
                    Animator->m_Current->KeyCount() > 0 && !stricmp(Data.m_Data.Motion(), *Name);
            }
            xr_delete(Zone);
            if (!Check(Missing && Played, "select project motion on native spawn and recover from missing motion"))
                return false;
        }
        PropItemVec Props;
        Actor->m_SpawnData.FillProp("Spawn", Props);
        bool HasVisual = false, HasAnimation = false;
        auto Visual = Actor->m_SpawnData.m_Visual->visual;
        auto Animated = Visual->dcast_PKinematicsAnimated();
        ButtonValue* Controls = nullptr;
        PropItem* Animation = nullptr;
        shared_str Motion;
        for (auto Prop : Props)
        {
            if (auto Buttons = dynamic_cast<ButtonValue*>(Prop->GetFrontValue()))
                Controls = Buttons;
            auto Value = dynamic_cast<ChooseValue*>(Prop->GetFrontValue());
            if (!Value || (Value->m_ChooseID != smVisual && Value->m_ChooseID != smSkeletonAnims))
                continue;
            auto Events = UIChooseForm::GetEvents(Value->m_ChooseID);
            if (!Events)
                continue;
            ChooseItemVec Items;
            Events->on_fill(Items, Value->m_FillParam);
            if (Value->m_ChooseID == smVisual)
            {
                for (const auto& Item : Items)
                    if (!stricmp(*Item.name, *Value->GetValue()))
                        HasVisual = true;
            }
            else
            {
                xr_set<shared_str> Unique;
                for (const auto& Item : Items)
                    Unique.insert(Item.name);
                HasAnimation = !Items.empty() && Items.size() == Unique.size();
                Animation = Prop;
                for (const auto& Item : Items)
                    if (Animated && Item.name != Actor->m_SpawnData.StartAnimation &&
                        Animated->ID_Cycle_Safe(Item.name).valid())
                    {
                        Motion = Item.name;
                        break;
                    }
            }
        }
        bool Playback = false;
        if (Animation && Controls && Motion.size())
        {
            const auto Saved = Actor->m_SpawnData.StartAnimation;
            const MotionID Cycle = Animated->ID_Cycle_Safe(Motion);
            auto Press = [&](int Button)
            {
                bool Modified = false, Safe = true;
                Controls->btn_num = Button;
                Controls->OnBtnClickEvent(Controls, Modified, Safe);
            };
            struct CheckBlend : IterateBlendsCallback
            {
                MotionID Cycle;
                int Count = 0;
                float Time = 0, Length = 0;
                bool Playing = false;
                void operator()(CBlend& Blend) override
                {
                    if (Blend.motionID == Cycle)
                    {
                        ++Count;
                        Playing = !!Blend.playing;
                        Time = Blend.timeCurrent;
                        Length = Blend.timeTotal;
                    }
                }
            };
            const auto State = [&]()
            {
                CheckBlend Blend;
                Blend.Cycle = Cycle;
                Animated->LL_IterateBlends(Blend);
                return Blend;
            };
            Playback = Animation->ApplyValue<ChooseValue, shared_str>(Motion);
            Actor->m_SpawnData.OnFrame();
            Playback = Playback && Actor->m_SpawnData.m_Visual->visual == Visual &&
                Actor->m_SpawnData.m_Data.Animation() && !stricmp(Actor->m_SpawnData.m_Data.Animation(), *Motion);
            if (Playback)
            {
                const auto First = State();
                Press(1);
                const auto Play = State();
                Press(2);
                const auto Pause = State();
                Press(4);
                const auto Last = State();
                Press(0);
                const auto Rewind = State();
                Press(3);
                Playback = First.Count && !First.Playing && fis_zero(First.Time) && Play.Playing &&
                    Pause.Count && !Pause.Playing && Last.Count && !Last.Playing &&
                    fsimilar(Last.Time, _max(0.f, Last.Length - SAMPLE_SPF)) &&
                    Rewind.Count && fis_zero(Rewind.Time) && !State().Count;
            }
            Animation->ApplyValue<ChooseValue, shared_str>(Saved);
            Actor->m_SpawnData.OnFrame();
        }
        for (auto& Prop : Props)
            xr_delete(Prop);
        if (!Check(HasVisual, "find actor OGF in visual picker") ||
            !Check(HasAnimation, "load unique motions in spawn picker") ||
            !Check(Playback, "set startup motion and play, pause, last, first, stop without replacing visual"))
            return false;
        ChooseItemVec Bones;
        auto Event = UIChooseForm::GetEvents(smSkeletonBones);
        if (Event)
            Event->on_fill(Bones, (void*)*Actor->m_SpawnData.VisualName);
        if (!Check(!Bones.empty() && Bones.size() == Actor->ObjectKinematics()->LL_BoneCount(),
            "enumerate actor skeleton bones"))
            return false;
        Actor->Select(1);
        if (SDKArgument(L"-sdk_check_properties"))
        {
            UI->Camera.Set(PI, -0.1f, 0, 0, 2, 0);
            LTools->ZoomObject(TRUE);
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
            UI->RedrawScene();
            PreviewStart = GetTickCount64();
        }
        CheckFrame = 117;
        return true;
    }
    case 117:
    {
        if (SDKArgument(L"-sdk_check_properties"))
        {
            if (GetTickCount64() - PreviewStart < 22000 || UIChooseForm::IsActive())
            {
                --CheckFrame;
                return true;
            }
            UI->Camera.Set(Scene.Document.HPB, Scene.Document.Position);
            if (Scene.IsModified() && !Check(!!ExecCommand(COMMAND_UNDO) &&
                !Scene.IsModified(), "undo interactive spawn property"))
                return false;
            return true;
        }
        CheckFrame = 118;
        return true;
    }
    case 118:
    {
        auto Actor = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("zaton_actor", OBJCLASS_SPAWNPOINT));
        if (!Actor || !Actor->ObjectKinematics())
            return false;
        Actor->Select(1);
        SavedPosition = Actor->GetPosition();
        Fvector Raised = SavedPosition;
        Raised.y += 2.f;
        Actor->NumSetPosition(Raised);
        Actor->UpdateTransform(true);
        Scene.UndoSave();
        if (!Check(!!ExecCommand(COMMAND_SIMULATE, TRUE) && g_scene_physics.Simulating() &&
            Actor->HasPhysicsShell(), "simulate selected spawn"))
            return false;
        FirstStep = physics_world()->StepsNum();
        SimulationStart = GetTickCount64();
        CheckFrame = 50;
        return true;
    }
    case 50:
    {
        if (physics_world()->StepsNum() - FirstStep < 10 && GetTickCount64() - SimulationStart < 3000)
        {
            --CheckFrame;
            return true;
        }
        const auto Actor = [&]() { return Scene.FindObjectByName("zaton_actor", OBJCLASS_SPAWNPOINT); };
        const auto Before = Actor()->GetPosition();
        if (!Check(physics_world()->StepsNum() > FirstStep && !!ExecCommand(COMMAND_USE_SIMULATE_POSITIONS, TRUE) &&
            !Actor()->GetPosition().similar(Before), "apply simulated spawn pose") ||
            !Check(!!ExecCommand(COMMAND_SIMULATE, TRUE) && !physics_world(), "end level simulation") ||
            !Check(!!ExecCommand(COMMAND_UNDO) && Actor() && Actor()->GetPosition().similar(Before) &&
                !!ExecCommand(COMMAND_UNDO) && Actor() && Actor()->GetPosition().similar(SavedPosition),
                "undo simulated spawn and restore original"))
            return false;
        Scene.SelectObjects(false, OBJCLASS_SPAWNPOINT);
        CheckFrame = 6;
    }
    [[fallthrough]];
    case 51:
        if (!Check(!!ExecCommand(COMMAND_CLEAR_SCENE_SUMMARY) && !!ExecCommand(COMMAND_COLLECT_SCENE_SUMMARY),
            "collect summary"))
            return false;
        LevelCommands = GetEditorCommands()[COMMAND_LOAD];
        SavedCount = Scene.ObjCount();
        SavedCamera = UI->Camera.GetPosition();
        return Check(Activate(TUI::Actor), "activate actor");
    case 6:
    {
        if (!Check(InspectCommands() && GetEditorCommands()[COMMAND_LOAD] != LevelCommands, "independent actor commands"))
            return false;
        const auto& Workspace = CheckFolder;
        string_path Model;
        FS.update_path(Model, "$objects$", "dynamics\\user\\user_shaderball_dinamic__normals.object");
        const auto Recent = EPrefs->scene_recent_list;
        OpenDocument(Model);
        if (!Check(Active == TUI::Actor && !stricmp(Tools->GetEditFileName().c_str(), Model) &&
            ATools->CurrentObject() && ATools->CurrentObject()->BoneCount(), "load model with skeleton"))
            return false;
        auto RigPicker = UIChooseForm::GetEvents(smSkeletonBonesInObject);
        ChooseItemVec RigBones;
        if (RigPicker)
            RigPicker->on_fill(RigBones, ATools->CurrentObject());
        if (!Check(RigBones.size() == ATools->CurrentObject()->BoneCount(), "list editable model bones"))
            return false;
        const auto ModelFile = Workspace + "\\roundtrip.object";
        if (!Check(!!ExecCommand(COMMAND_SAVE, ModelFile, 0) && FS.exist(ModelFile.c_str()) &&
            !!ExecCommand(COMMAND_CLEAR), "save skeleton and clear actor"))
            return false;
        OpenDocument(ModelFile.c_str());
        const auto Skl = Workspace + "\\turntable.skl";
        if (!ATools->CurrentObject())
            return false;
        auto& Rig = *ATools->CurrentObject();
        if (!Check(Rig.BoneCount() && !Rig.SMotionCount(), "reopen skeleton"))
            return false;
        CSMotion Motion;
        Motion.SetName("turntable");
        Motion.SetParam(0, 30, 30.f);
        const auto RootBone = Rig.GetBone(Rig.GetRootBoneID());
        for (auto Bone : Rig.Bones())
        {
            Motion.add_empty_motion(Bone->Name());
            auto& Track = Motion.BoneMotions().back();
            Track.m_Flags.zero();
            const auto P = Bone->_RestOffset();
            const auto R = Bone->_RestRotate();
            for (int Frame = 0; Frame <= 30; Frame += 5)
            {
                const float Time = float(Frame) / 30.f;
                Track.envs[ctPositionX]->InsertKey(Time, P.x);
                Track.envs[ctPositionY]->InsertKey(Time, P.y);
                Track.envs[ctPositionZ]->InsertKey(Time, P.z);
                Track.envs[ctRotationH]->InsertKey(Time, R.y + (Bone == RootBone ? PI_MUL_2 * Time : 0.f));
                Track.envs[ctRotationP]->InsertKey(Time, R.x);
                Track.envs[ctRotationB]->InsertKey(Time, R.z);
            }
        }
        Motion.SaveMotion(Skl.c_str());
        OpenDocument(Skl.c_str());
        EPrefs->scene_recent_list = Recent;
        if (!Check(Tools->IsModified() && Rig.FindSMotionByName("turntable"), "append SKL") ||
            !Check(Activate(TUI::Level) && Scene.ObjCount() == SavedCount && Activate(TUI::Actor) &&
                Tools->IsModified() && !!ExecCommand(COMMAND_UNDO) && !ATools->CurrentObject()->SMotionCount() &&
                !!ExecCommand(COMMAND_REDO) && ATools->CurrentObject()->SMotionCount() == 1, "actor undo redo across tabs"))
            return false;
        const auto Animated = Workspace + "\\turntable.object";
        if (!Check(!!ExecCommand(COMMAND_SAVE, Animated, 0) && !!ExecCommand(COMMAND_CLEAR), "save animated model"))
            return false;
        OpenDocument(Animated.c_str());
        EPrefs->scene_recent_list = Recent;
        const auto Run = [](LPCSTR Name, const xr_string& File)
        {
            for (auto Cmd : GetEditorCommands())
                if (Cmd && !strcmp(Cmd->Name(), Name))
                    return !!ExecCommand(Cmd->idx, File, 0);
            return false;
        };
        const auto Omf = Workspace + "\\turntable.omf";
        if (!Check(Run("COMMAND_EXPORT_OMF", Omf), "export OMF"))
            return false;
        IReader* File = FS.r_open(Omf.c_str());
        IReader* Keys = File ? File->open_chunk(OGF_S_MOTIONS) : nullptr;
        shared_str Name;
        bool Valid = Keys && Keys->find_chunk(0) == sizeof(u32) && Keys->r_u32() == 1 && Keys->find_chunk(1);
        if (Valid)
        {
            Keys->r_stringZ(Name);
            Valid = Name == "turntable" && Keys->r_u32() == 31 && Keys->elapsed() > 0 &&
                File->find_chunk(OGF_S_SMPARAMS);
        }
        if (Keys)
            Keys->close();
        if (File)
            FS.r_close(File);
        if (!Check(Valid, "verify OMF clip and keys"))
            return false;
        for (auto File : {"turntable.ogf", "turntable.obj", "turntable.cpp"})
        {
            const auto Path = Workspace + "\\" + File;
            const auto Cmd = strext(File);
            WIN32_FILE_ATTRIBUTE_DATA Data;
            const bool Model = !strcmp(Cmd, ".ogf");
            if (Model)
                ATools->CurrentObject()->m_SMotionRefs.push_back("turntable");
            const bool Exported = Run(Model ? "COMMAND_EXPORT_OGF" :
                !strcmp(Cmd, ".obj") ? "COMMAND_EXPORT_OBJ" : "COMMAND_EXPORT_CPP", Path);
            if (Model)
                ATools->CurrentObject()->m_SMotionRefs.pop_back();
            if (!Check(Exported &&
                GetFileAttributesExA(Path.c_str(), GetFileExInfoStandard, &Data) && Data.nFileSizeLow, File))
                return false;
        }
        {
            string_path Folder;
            xr_sprintf(Folder, "%s\\", Workspace.c_str());
            ScopedCheckPath Meshes("$sdk_meshes$", Folder);
            bool Resolved = true;
            for (auto Mode : {smVisual, smGameSMotions, smSkeletonAnims})
            {
                ChooseItemVec Choices;
                auto Picker = UIChooseForm::GetEvents(Mode);
                if (Picker)
                    Picker->on_fill(Choices, Mode == smSkeletonAnims ? (void*)"turntable" : nullptr);
                Resolved = Resolved && std::count_if(Choices.begin(), Choices.end(),
                    [](const SChooseItem& Item) { return Item.name == "turntable"; }) == 1;
            }
            if (!Check(Resolved, "pick exported project OGF and external OMF cycle in level properties"))
                return false;
        }
        const auto LightWave = Workspace + "\\turntable.lwo";
        auto Object = ATools->CurrentObject();
        if (!Check(Object && Object->ExportLWO(LightWave.c_str()), "export LightWave object") ||
            !Check(CheckLightWave(Object, LightWave), "verify LWO2 layers, surfaces, points, polygons and UV maps"))
            return false;
        ATools->SetCurrentMotion("turntable", 0);
        ATools->MakePreview();
        if (!Check(ATools->GetCurrentMotion() && ATools->IsVisualPresent(), "R4 animated actor preview") ||
            !Check(!stricmp(Object->GetName(), Animated.c_str()), "thumbnail target in private object directory"))
            return false;
        return Check(Run("COMMAND_MAKE_THUMBNAIL", Animated), "schedule actor thumbnail from viewport");
    }
    case 7:
    {
        const auto Object = ATools->CurrentObject();
        string_path Folder;
        strconcat(sizeof(Folder), Folder, CheckFolder.c_str(), "\\");
        ScopedCheckPath Objects("$objects$", Folder);
        EObjectThumbnail Thumb("turntable.object", false);
        if (!Check(Object && Thumb.Load() && Thumb.Valid() && Thumb._VertexCount() == Object->GetVertexCount() &&
            Thumb._FaceCount() == Object->GetFaceCount(), "read actor thumbnail and mesh counts"))
            return false;
        auto Pixels = Thumb.Pixels();
        bool Visible = false;
        for (u32 I = 1; I < THUMB_SIZE; ++I)
            if ((Pixels[I] ^ Pixels[0]) & 0xffffff)
            {
                Visible = true;
                break;
            }
        if (!Check(Visible, "actor thumbnail contains rendered geometry"))
            return false;
    }
        ATools->StopMotion();
        ATools->PhysicsSimulate();
        if (!Check(ATools->IsPhysics(), "actor physics start"))
            return false;
        CheckFrame = 70;
        return true;
    case 70:
    {
        ATools->PhysicsStopSimulate();
        if (!Check(!ATools->IsPhysics() && !physics_world(), "stop actor physics"))
            return false;
        if (SDKArgument(L"-sdk_check_build"))
        {
            string_path Path;
            FS.update_path(Path, "$objects$", "statics\\user\\user_shaderball.object");
            const auto Recent = EPrefs->scene_recent_list;
            OpenDocument(Path);
            if (!Check(ATools->CurrentObject() && ATools->CurrentObject()->IsStatic(), "load static mesh for LOD"))
                return false;
            PropItemVec Items;
            ATools->FillObjectProperties(Items, "", nullptr);
            UIPropertiesForm Properties;
            Properties.AssignItems(Items);
            auto Type = Properties.FindItem("Object\\Object Type");
            u32 Usage = CEditableObject::eoMultipleUsage;
            if (!Check(Type && Type->ApplyValue<TokenValue<u32>, u32>(Usage) &&
                ATools->CurrentObject()->IsMUStatic() && ATools->CurrentObject()->HasFlag(CEditableObject::eoUsingLOD),
                "enable multiple usage and LOD in actor properties"))
                return false;
            Properties.ClearProperties();
            ATools->Modified();
            if (!Check(!!ExecCommand(COMMAND_SAVE, CheckFolder + "\\shaderball.object", 0), "save multiple usage object"))
                return false;
            EPrefs->scene_recent_list = Recent;
        }
        CheckFrame = 8;
        return Check(Activate(TUI::Particles), "activate particles after simulation");
    }
    case 8:
    {
        static LPCSTR const Steps[] = {"start nested particle group", "stop group and play collision effect",
            "particle floor and mesh collision, restart", "remove action before switching editor",
            "particle edit retained, undo redo after switch"};
        if (!ParticleStep && !Check(InspectCommands(), "particle commands"))
            return false;
        if (Active == TUI::Level)
        {
            --CheckFrame;
            return Check(Activate(TUI::Particles), "return to particles");
        }
        if (!ParticleStep)
        {
            SavedFlags = UI->ViewFlags;
            UI->ViewFlags.set(rsRenderRealTime, TRUE);
            UI->ViewFlags.set(rsDrawGrid, FALSE);
            PreviewStart = GetTickCount64();
        }
        if (ParticleStep == 1 && GetTickCount64() - PreviewStart < (SDKArgument(L"-sdk_check_previews") ? 1500 : 500))
        {
            Tools->ZoomObject(TRUE);
            --CheckFrame;
            return true;
        }
        if (ParticleStep == 3)
            UI->ViewFlags = SavedFlags;
        if (!Check(CheckParticleWorkspace(ParticleStep, CheckedEffect, ActionCount), Steps[ParticleStep]))
            return false;
        if (++ParticleStep == std::size(Steps))
            return Check(Activate(TUI::Shaders), "activate shaders");
        --CheckFrame;
        return ParticleStep != 4 || Check(Activate(TUI::Level), "return to level with particle edit");
    }
    case 9:
    {
        if (!Check(InspectCommands() && Materials.CountMaterial(), "shader commands and materials") ||
            !Check(CheckSoundPreview(true, true), "activate sound environment preview") ||
            !Check(Activate(TUI::Actor) && CheckSoundPreview(false, false), "suspend sound environment in actor") ||
            !Check(Activate(TUI::Shaders) && CheckSoundPreview(false, true), "resume sound environment in shaders"))
            return false;
        auto Material = *Materials.FirstMaterial();
        const auto OriginalFriction = Material->fPHFriction;
        const float NewFriction = OriginalFriction == 0.375f ? 0.625f : 0.375f;
        Material->fPHFriction = NewFriction;
        if (!Check(CheckPairModification(), "pair edit marks shared material document") ||
            !Check(Activate(TUI::Actor) && Activate(TUI::Shaders) && Tools->IsModified(), "retain material across tabs") ||
            !Check(!!ExecCommand(COMMAND_UNDO) && !Tools->IsModified() &&
                (*Materials.FirstMaterial())->fPHFriction == OriginalFriction &&
                !!ExecCommand(COMMAND_REDO) && Tools->IsModified() &&
                (*Materials.FirstMaterial())->fPHFriction == NewFriction &&
                !!ExecCommand(COMMAND_UNDO) && !Tools->IsModified(), "shared material and pair undo redo"))
            return false;
        if (!Check(CheckShaderHistory(), "compiler, sound and engine library undo redo"))
            return false;
        CheckFrame = 90;
        return CheckShaderTemplate(0);
    }
    case 90:
        PreviewStart = GetTickCount64();
        return Check(CheckShaderTemplate(1), "R4 model template, properties and preview");
    case 91:
        if (SDKArgument(L"-sdk_check_previews") && GetTickCount64() - PreviewStart < 10000)
        {
            --CheckFrame;
            return true;
        }
        CheckFrame = 10;
        return Check(CheckShaderTemplate(2), "undo R4 template creation") &&
            Check(Activate(TUI::Level), "return from shaders to level");
    case 10:
        if (!Check(GetEditorCommands()[COMMAND_LOAD] == LevelCommands && Scene.ObjCount() == SavedCount &&
            UI->Camera.GetPosition().similar(SavedCamera), "restore level documents, commands and camera"))
            return false;
        if (!Check(!!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT) && !!ExecCommand(COMMAND_SELECT_ALL) &&
            !!ExecCommand(COMMAND_DUPLICATE) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 50,
            "duplicate without clipboard"))
            return false;
        return true;
    case 11:
        if (!Check(!!ExecCommand(COMMAND_UNDO) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25 &&
            !!ExecCommand(COMMAND_REDO) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 50 &&
            !!ExecCommand(COMMAND_UNDO) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25, "undo redo duplicate"))
            return false;
        if (SDKArgument(L"-sdk_check_clipboard"))
        {
            // The Windows clipboard belongs to a window station. Never clear
            // the user's clipboard, even if this flag is passed interactively.
            wchar_t Station[128] = {};
            DWORD Size;
            USEROBJECTFLAGS Flags{};
            const auto Handle = GetProcessWindowStation();
            wchar_t Desktop[128] = {};
            const bool PrivateDesktop = GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),
                UOI_NAME, Desktop, sizeof(Desktop), &Size) && !wcsncmp(Desktop, L"AXRClipboard-", 13);
            if (!Check(GetUserObjectInformationW(Handle, UOI_NAME, Station, sizeof(Station), &Size) &&
                (!wcsncmp(Station, L"AXRClipboard-", 13) || (PrivateDesktop && !wcsncmp(Station, L"Service-", 8))) &&
                GetUserObjectInformationW(Handle, UOI_FLAGS, &Flags, sizeof(Flags), &Size) &&
                !(Flags.dwFlags & WSF_VISIBLE) && OpenClipboard(nullptr), "private clipboard station"))
                return false;
            const bool InitiallyEmpty = !CountClipboardFormats() && !GetClipboardOwner();
            CloseClipboard();
            if (!Check(InitiallyEmpty, "empty private clipboard"))
                return false;
            if (!Check(!!ExecCommand(COMMAND_SELECT_ALL) && !!ExecCommand(COMMAND_COPY) &&
                !!ExecCommand(COMMAND_PASTE) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 50 &&
                !!ExecCommand(COMMAND_UNDO) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25,
                "copy, paste and undo with Windows clipboard"))
                return false;
            if (!Check(!!ExecCommand(COMMAND_SELECT_ALL) && !!ExecCommand(COMMAND_CUT) &&
                Scene.ListObj(OBJCLASS_SCENEOBJECT).empty() && !!ExecCommand(COMMAND_PASTE) &&
                Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25 && !!ExecCommand(COMMAND_UNDO) &&
                Scene.ListObj(OBJCLASS_SCENEOBJECT).empty() && !!ExecCommand(COMMAND_UNDO) &&
                Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25, "cut, paste and undo with Windows clipboard"))
                return false;
            if (!OpenClipboard(Device.m_hWnd))
                return false;
            const bool Cleared = GetClipboardOwner() == Device.m_hWnd && EmptyClipboard();
            CloseClipboard();
            if (!Check(Cleared, "release test selection from private clipboard"))
                return false;
        }
        CheckFrame = 112;
        return true;
    case 112:
    {
        if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_WM))
            return false;
        auto Wall = static_cast<ESceneWallmarkTool*>(Scene.GetTool(OBJCLASS_WM));
        auto Bar = MainForm->GetLeftBarForm();
        const bool WasEnabled = Bar->IsUseSnapList();
        auto& Snap = *Scene.GetSnapList(true);
        ObjectList Previous;
        Previous.swap(Snap);
        for (auto Base : Scene.ListObj(OBJCLASS_SCENEOBJECT))
        {
            auto Object = static_cast<CSceneObject*>(Base);
            if (Object->RefCompare("mp_test\\mp_test_arena"))
                Snap.push_back(Base);
        }
        Bar->m_UseSnapList = true;
        static LPCSTR const Modes[] = {"effects\\wallmarkmult", "effects\\wallmarkblend", "effects\\wallmarkset"};
        Wall->m_ShName = Modes[WallMode];
        Wall->m_TxName = "user\\user_smallballs";
        Wall->m_Flags.set(ESceneWallmarkTool::flDrawWallmark, TRUE);
        Wall->m_MarkWidth = Wall->m_MarkHeight = 2.f;
        const bool Added = Wall->AddWallmark(Fvector().set(5.3f, 6.f, 4.2f), Fvector().set(0.f, -1.f, 0.f));
        Bar->m_UseSnapList = WasEnabled;
        Previous.swap(Snap);
        if (!Check(Added && Wall->ObjectCount() == 1 && Wall->marks.front()->items.front()->verts.size() >= 3,
            "project wallmark onto map_test arena"))
            return false;
        Scene.UndoSave();
        if (!Check(!!ExecCommand(COMMAND_UNDO) && !Wall->ObjectCount() &&
            !!ExecCommand(COMMAND_REDO) && Wall->ObjectCount() == 1, "undo redo wallmark"))
            return false;
        Wall->SelectObjects(false);
        Wall->m_Flags.set(ESceneWallmarkTool::flDrawWallmark, FALSE);
        auto Mark = Wall->marks.front()->items.front();
        auto Box = Mark->bbox;
        Box.grow(0.25f);
        UI->Camera.ZoomExtents(Box);
        UI->RedrawScene();
        PreviewStart = GetTickCount64();
        return true;
    }
    case 113:
    {
        if (!UI->Viewport.ReadPixels(WallBackground, WallWidth, WallHeight))
            return false;
        auto Wall = static_cast<ESceneWallmarkTool*>(Scene.GetTool(OBJCLASS_WM));
        Wall->m_Flags.set(ESceneWallmarkTool::flDrawWallmark, TRUE);
        UI->RedrawScene();
        PreviewStart = GetTickCount64();
        return true;
    }
    case 114:
    {
        if (!WallMode && SDKArgument(L"-sdk_check_wallmark") && GetTickCount64() - PreviewStart < 9000)
        {
            --CheckFrame;
            return true;
        }
        auto Wall = static_cast<ESceneWallmarkTool*>(Scene.GetTool(OBJCLASS_WM));
        xr_vector<u32> Pixels;
        u32 Width, Height;
        if (!UI->Viewport.ReadPixels(Pixels, Width, Height) || Width != WallWidth || Height != WallHeight)
            return false;
        unsigned Changed = 0;
        for (u32 Y = Height / 3; Y < Height * 2 / 3; ++Y)
            for (u32 X = Width / 3; X < Width * 2 / 3; ++X)
            {
                const size_t I = Y * Width + X;
                if ((Pixels[I] ^ WallBackground[I]) & 0xffffff)
                    ++Changed;
            }
        WallBackground.clear();
        Msg("* SDK wallmark %s changed pixels %u", *Wall->m_ShName, Changed);
        if (!Check(Changed > 100, "wallmark affects DX11 target without selection"))
            return false;
        if (!Check(Wall->Export((CheckFolder + "\\").c_str()), "export level.wallmarks"))
            return false;
        IReader* File = FS.r_open((CheckFolder + "\\level.wallmarks").c_str());
        if (!File)
            return false;
        shared_str Shader, Texture;
        const bool Header = File->find_chunk(1) && File->r_u32() == 1 && File->r_u32() == 1;
        if (Header)
        {
            File->r_stringZ(Shader);
            File->r_stringZ(Texture);
            File->advance(sizeof(Fsphere));
        }
        auto& Verts = Wall->marks.front()->items.front()->verts;
        const auto Bytes = Verts.size() * sizeof(ESceneWallmarkTool::LIT);
        bool Match = Header && Shader == Wall->m_ShName && Texture == Wall->m_TxName &&
            File->r_u32() == Verts.size() && File->elapsed() >= Bytes && !memcmp(File->pointer(), Verts.data(), Bytes);
        FS.r_close(File);
        if (!Check(Match && !!ExecCommand(COMMAND_UNDO) && !Wall->ObjectCount() && !Scene.IsModified(),
            "read exported wallmark vertices and restore scene"))
            return false;
        UI->Camera.Set(Scene.Document.HPB, Scene.Document.Position);
        CheckFrame = ++WallMode < 3 ? 112 : 12;
        return !!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT);
    }
    case 12:
    {
        const auto& Workspace = CheckFolder;
        const auto Recent = EPrefs->scene_recent_list;
        const xr_string LevelFile = Workspace + "\\roundtrip.level";
        const xr_string Report = Workspace + "\\summary.txt";
        const auto RoundTrip = [&]()
        {
            if (!Check(!!ExecCommand(COMMAND_EXPORT_SCENE_SUMMARY, Report) &&
                GetFileAttributesA(Report.c_str()) != INVALID_FILE_ATTRIBUTES, "export summary"))
                return false;
            Scene.m_LevelOp.m_LevelPrefix = "workspace_check";
            Scene.UndoSave();
            if (!Check(!!ExecCommand(COMMAND_SAVE, LevelFile, 66) && !Scene.IsModified() &&
                FS.exist(LevelFile.c_str()), "save level and parts"))
                return false;
            if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SPAWNPOINT))
                return false;
            auto Actor = Scene.FindObjectByName("zaton_actor", OBJCLASS_SPAWNPOINT);
            if (!Actor)
                return false;
            xr_string Section = *static_cast<CSpawnPoint*>(Actor)->m_SpawnData.Section;
            Actor->Select(1);
            if (!Check(!!ExecCommand(COMMAND_SIMULATE, TRUE) && g_scene_physics.Simulating() &&
                !!ExecCommand(COMMAND_CLEAR) && !Scene.ObjCount() && !physics_world(), "clear level during simulation"))
                return false;
            auto Navigation = static_cast<ESceneAIMapTool*>(Scene.GetTool(OBJCLASS_AIMAP));
            if (!Check(Navigation && Scene.AIMap.Available() && Scene.Wallmarks.Available() &&
                Scene.Details.Available(), "new level binary histories"))
                return false;
            const float Distance = Navigation->m_VisRadius;
            Navigation->m_VisRadius += 1.f;
            Navigation->SetChanged(TRUE);
            Scene.UndoSave();
            if (!Check(Scene.IsModified() && !!ExecCommand(COMMAND_UNDO) &&
                fsimilar(Navigation->m_VisRadius, Distance) && !!ExecCommand(COMMAND_REDO) &&
                fsimilar(Navigation->m_VisRadius, Distance + 1.f) && !!ExecCommand(COMMAND_UNDO) &&
                !Scene.IsModified(), "first AI map edit in new level undo redo"))
                return false;
            auto NewGlow = Scene.GetOTool(OBJCLASS_GLOW)->CreateObject(nullptr, "sdk_new_glow");
            Scene.AppendObject(NewGlow, false);
            Scene.UndoSave();
            if (!Check(Scene.FindObjectByName("sdk_new_glow", OBJCLASS_GLOW) &&
                !!ExecCommand(COMMAND_UNDO) && !Scene.ObjCount() &&
                !!ExecCommand(COMMAND_REDO) && Scene.FindObjectByName("sdk_new_glow", OBJCLASS_GLOW) &&
                !!ExecCommand(COMMAND_UNDO) && !Scene.IsModified(), "first glow in new level undo redo"))
                return false;
            const auto NewEntry = [&](ObjClassID Class, LPCSTR Name, void* Data = nullptr)
            {
                auto Entry = Scene.GetOTool(Class)->CreateObject(Data, Name);
                Scene.AppendObject(Entry, false);
                return Entry;
            };
            auto Route = static_cast<CWayObject*>(NewEntry(OBJCLASS_WAY, "sdk_route"));
            auto OriginPoint = Route->m_WayPoints.front();
            auto Fork = Route->AppendWayPoint();
            auto EndPoint = Route->AppendWayPoint();
            Fork->MoveTo(Fvector().set(1, 0, 3));
            EndPoint->MoveTo(Fvector().set(2, 0, 4));
            Fork->m_Flags.assign(0x104);
            if (!Check(OriginPoint->AppendLink(Fork, 0.75f) && OriginPoint->AppendLink(EndPoint, 0.25f) &&
                EndPoint->AppendLink(OriginPoint, 1.f), "create branching patrol with return link"))
                return false;
            const auto VerifyRoute = [&]()
            {
                auto Way = dynamic_cast<CWayObject*>(Scene.FindObjectByName("sdk_route", OBJCLASS_WAY));
                if (!Way || Way->m_WayPoints.size() != 3)
                    return false;
                auto& Points = Way->m_WayPoints;
                auto& Links = Points.front()->m_Links;
                return Links.size() == 2 && Links[0]->way_point == Points[1] &&
                    fsimilar(Links[0]->probability, 0.75f) && Links[1]->way_point == Points[2] &&
                    fsimilar(Links[1]->probability, 0.25f) && Points[1]->m_Flags.get() == 0x104 &&
                    Points[2]->m_Links.size() == 1 && Points[2]->m_Links[0]->way_point == Points[0];
            };
            Scene.UndoSave();
            if (!Check(VerifyRoute() && !!ExecCommand(COMMAND_UNDO) && !Scene.ObjCount() &&
                !!ExecCommand(COMMAND_REDO) && VerifyRoute(), "restore weighted patrol links after redo"))
                return false;
            auto NewObject = static_cast<CSceneObject*>(NewEntry(OBJCLASS_SCENEOBJECT, "sdk_cube"));
            if (!Check(NewObject->SetReference("editor\\pcube"), "set new level object reference"))
                return false;
            NewEntry(OBJCLASS_LIGHT, "sdk_light");
            NewEntry(OBJCLASS_FOG_VOL, "sdk_fog");
            auto NewActor = static_cast<CSpawnPoint*>(NewEntry(OBJCLASS_SPAWNPOINT, "sdk_actor", Section.data()));
            NewActor->NumSetPosition(Fvector().set(1.f, 0.f, 3.f));
            NewActor->UpdateTransform(true);
            const auto VerifyEntries = [&]()
            {
                auto Cube = dynamic_cast<CSceneObject*>(Scene.FindObjectByName("sdk_cube", OBJCLASS_SCENEOBJECT));
                auto Point = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("sdk_actor", OBJCLASS_SPAWNPOINT));
                return Cube && Cube->GetReference() && !stricmp(Cube->RefName(), "editor\\pcube") &&
                    Scene.FindObjectByName("sdk_light", OBJCLASS_LIGHT) && Scene.FindObjectByName("sdk_fog", OBJCLASS_FOG_VOL) &&
                    Point && Point->m_SpawnData.Valid() && Point->m_SpawnData.Section == Section.c_str() &&
                    Point->GetPosition().similar(Fvector().set(1, 0, 3)) && VerifyRoute();
            };
            Scene.UndoSave();
            if (!Check(VerifyEntries() && !!ExecCommand(COMMAND_UNDO) && Scene.ObjCount() == 1 &&
                VerifyRoute() && !!ExecCommand(COMMAND_REDO) && VerifyEntries(), "new level geometry, light, fog and actor history"))
                return false;
            const auto Fresh = Workspace + "\\fresh.level";
            if (!Check(!!ExecCommand(COMMAND_SAVE, Fresh, 66) && !!ExecCommand(COMMAND_CLEAR),
                "save a new project with a weighted patrol"))
                return false;
            OpenDocument(Fresh.c_str());
            if (!Check(VerifyEntries() && !Scene.IsModified(), "reopen new project and patrol weights"))
                return false;
            OpenDocument(LevelFile.c_str());
            if (!Check(Scene.ObjCount() == SavedCount && Scene.m_LevelOp.m_LevelPrefix.size() &&
                !strcmp(*Scene.m_LevelOp.m_LevelPrefix, "workspace_check") && Scene.ListObj(OBJCLASS_GROUP).size() == 5 &&
                Scene.ListObj(OBJCLASS_SPAWNPOINT).size() == 19, "reload edited level and parts"))
                return false;
            const xr_string Way = Workspace + "\\roundtrip\\way.part";
            auto Original = FS.r_open(Way.c_str());
            if (!Original)
                return Check(false, "route layer file");
            xr_vector<u8> Before(Original->length());
            Original->r(Before.data(), Original->length());
            FS.r_close(Original);
            const bool Unloaded = !!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_WAY, FALSE);
            Scene.m_LevelOp.m_LevelPrefix = "second_save";
            const bool Saved = Unloaded && !!ExecCommand(COMMAND_SAVE, LevelFile, 66);
            auto Current = FS.r_open(Way.c_str());
            const bool Equal = Current && Before.size() == Current->length() &&
                !memcmp(Before.data(), Current->pointer(), Current->length());
            if (Current)
                FS.r_close(Current);
            if (!Check(Saved && Equal && !!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_WAY, TRUE) &&
                Scene.ListObj(OBJCLASS_WAY).size() == 2, "save with disabled routes preserves layer"))
                return false;
            const xr_string Macro = Workspace + "\\select.xrmac";
            CMemoryWriter Script;
            Script.w_string("COMMAND_DESELECT_ALL()");
            Script.w_string("COMMAND_SELECT_ALL()");
            if (!Check(Script.save_to(Macro.c_str()) && !!ExecCommand(COMMAND_RUN_MACRO, Macro) &&
                Scene.SelectionCount(true, OBJCLASS_SCENEOBJECT) == 25, "select by file macro"))
                return false;
            const xr_string Selection = Workspace + "\\geometry.selection";
            if (!Check(!!ExecCommand(COMMAND_SAVE_SELECTION, Selection) &&
                !!ExecCommand(COMMAND_LOAD_SELECTION, Selection) && Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 50,
                "save and load selection"))
                return false;
            if (!Check(Scene.MultiRenameObjects() > 0, "rename selected objects"))
                return false;
            Scene.UndoSave();
            if (!Check(!!ExecCommand(COMMAND_UNDO) && !!ExecCommand(COMMAND_UNDO) &&
                Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25, "undo rename and imported selection"))
                return false;
            const auto RootObject = [&](ObjClassID Type) -> CCustomObject*
            {
                for (auto Object : Scene.ListObj(Type))
                    if (!Object->GetOwner())
                        return Object;
                return nullptr;
            };
            auto Light = dynamic_cast<CLight*>(RootObject(OBJCLASS_LIGHT));
            auto Glow = dynamic_cast<CGlow*>(RootObject(OBJCLASS_GLOW));
            auto Animations = EditorLightAnimations();
            auto Fog = dynamic_cast<ESceneFogVolumeTool*>(Scene.GetTool(OBJCLASS_FOG_VOL));
            if (!Check(Light && Glow && Animations && !Animations->Items().empty() && Fog, "light, glow, animation and fog tools"))
                return false;
            const shared_str LightName = Light->GetName();
            const shared_str GlowName = Glow->GetName();
            const shared_str Anim = Animations->Items().front()->cName;
            const float Brightness = Light->m_Brightness;
            const float Radius = Glow->m_fRadius;
            auto CheckLight = [&](bool Edited)
            {
                auto L = dynamic_cast<CLight*>(Scene.FindObjectByName(*LightName, OBJCLASS_LIGHT));
                auto G = dynamic_cast<CGlow*>(Scene.FindObjectByName(*GlowName, OBJCLASS_GLOW));
                return L && G && fsimilar(L->m_Brightness, Brightness + (Edited ? 0.25f : 0.f)) &&
                    fsimilar(G->m_fRadius, Radius + (Edited ? 0.125f : 0.f)) && (!Edited || L->m_AnimRef == Anim);
            };
            Light->m_Brightness += 0.25f;
            Light->m_AnimRef = Anim;
            Glow->NumSetScale(Fvector().set(Radius + 0.125f, Radius + 0.125f, Radius + 0.125f));
            Scene.UndoSave();
            if (!Check(CheckLight(true) && !!ExecCommand(COMMAND_UNDO) && CheckLight(false) &&
                !!ExecCommand(COMMAND_REDO) && CheckLight(true), "light and glow undo redo"))
                return false;

            CCustomObject* Member = nullptr;
            for (auto Object : Scene.ListObj(OBJCLASS_SPAWNPOINT))
                if (dynamic_cast<CGroupObject*>(Object->GetOwner()))
                {
                    Member = Object;
                    break;
                }
            if (!Check(Member != nullptr, "find grouped spawn"))
                return false;
            const shared_str MemberName = Member->GetName();
            const Fvector Origin = Member->GetPosition();
            auto Group = Member->GetOwner();
            const shared_str GroupName = Group->GetName();
            {
                auto Groups = static_cast<ESceneGroupTool*>(Scene.GetTool(OBJCLASS_GROUP));
                auto Selected = static_cast<CGroupObject*>(Group);
                string_path Folder;
                strconcat(sizeof(Folder), Folder, CheckFolder.c_str(), "\\");
                ScopedCheckPath GroupFiles("$groups$", Folder);
                const shared_str Reference = Selected->RefName();
                const std::filesystem::path Relative(*Reference);
                if (Relative.empty() || Relative.has_root_path() || Relative.lexically_normal() != Relative ||
                    std::find(Relative.begin(), Relative.end(), std::filesystem::path("..")) != Relative.end())
                    return false;
                std::error_code Error;
                std::filesystem::create_directories(std::filesystem::path(CheckFolder.c_str()) / Relative.parent_path(), Error);
                if (!Check(!Error, "private directory for nested group reference"))
                    return false;
                const auto Asset = CheckFolder + "\\" + *Reference + ".group";
                CMemoryWriter Source;
                Selected->SaveStream(Source);
                if (!Source.save_to(Asset.c_str()))
                    return false;
                Scene.RemoveSelection(OBJCLASS_GROUP);
                Selected->Select(true);
                const auto Flags = UI->ViewFlags.get();
                Groups->MakeThumbnail();
                EGroupThumbnail Thumb(*Reference, false);
                ObjectList Members;
                Selected->GetObjects(Members);
                if (!Check(Selected->Selected() && UI->ViewFlags.get() == Flags && Thumb.Load() &&
                    Thumb.Valid(), "group thumbnail restores selection and viewport flags"))
                    return false;
                string_path Icon;
                FS.update_path(Icon, "$groups$", (xr_string(*Reference) + ".thm").c_str());
                IReader* File = FS.r_open(Icon);
                IReader* List = File ? File->open_chunk(1) : nullptr;
                bool Match = List && List->elapsed() >= 4 && List->r_u32() == Members.size() && !Members.empty();
                for (auto Child : Members)
                {
                    if (!Match)
                        break;
                    shared_str Name;
                    List->r_stringZ(Name);
                    Match = !xr_strcmp(*Name, Child->GetName());
                }
                Match = Match && !List->elapsed();
                if (List)
                    List->close();
                if (File)
                    FS.r_close(File);
                if (!Check(Match, "group thumbnail contains selected members"))
                    return false;
            }
            const Fvector Delta = Fvector().set(0.5f, 0.125f, -0.75f);
            const Fvector Offset = Fvector().add(Origin, Delta);
            const auto CheckGroup = [&](const Fvector& Position)
            {
                auto Object = Scene.FindObjectByName(*MemberName, OBJCLASS_SPAWNPOINT);
                if (Object)
                    Msg("* SDK group %s member %s owner %s found %.4f,%.4f,%.4f expected %.4f,%.4f,%.4f", *GroupName,
                        *MemberName, Object->GetOwner() ? Object->GetOwner()->GetName() : "-", VPUSH(Object->GetPosition()), VPUSH(Position));
                return Object && Object->GetOwner() && !xr_strcmp(Object->GetOwner()->GetName(), *GroupName) &&
                    Object->GetPosition().similar(Position, 0.001f);
            };
            Group->NumSetPosition(Fvector().add(Group->GetPosition(), Delta));
            Scene.UndoSave();
            if (!Check(CheckGroup(Offset), "move group with nested spawn") ||
                !Check(!!ExecCommand(COMMAND_UNDO) && CheckGroup(Origin), "undo group move") ||
                !Check(!!ExecCommand(COMMAND_REDO) && CheckGroup(Offset), "redo group move"))
                return false;
            auto Emitter = Fog->CreateObject(nullptr, "sdk_fog_emitter");
            auto Occluder = Fog->CreateObject(nullptr, "sdk_fog_occluder");
            static_cast<EFogVolume*>(Occluder)->m_volumeType = fvOcclusion;
            Scene.AppendObject(Emitter, false);
            Scene.AppendObject(Occluder, false);
            Emitter->Select(true);
            Occluder->Select(true);
            Fog->GroupSelected();
            auto CheckFog = [&]()
            {
                auto A = dynamic_cast<EFogVolume*>(Scene.FindObjectByName("sdk_fog_emitter", OBJCLASS_FOG_VOL));
                auto B = dynamic_cast<EFogVolume*>(Scene.FindObjectByName("sdk_fog_occluder", OBJCLASS_FOG_VOL));
                return A && B && A->m_volumeType == fvEmitter && B->m_volumeType == fvOcclusion &&
                    A->m_group_id != u32(-1) && A->m_group_id == B->m_group_id;
            };
            if (!Check(CheckFog() && !!ExecCommand(COMMAND_UNDO) && Scene.ListObj(OBJCLASS_FOG_VOL).empty() &&
                !!ExecCommand(COMMAND_REDO) && CheckFog(), "fog emitter and occluder group undo redo"))
                return false;
            auto Front = dynamic_cast<CSector*>(RootObject(OBJCLASS_SECTOR));
            if (!Check(Front && !Front->IsEmpty(), "level has resolved sector geometry"))
                return false;
            CSceneObject* Moved = nullptr;
            CEditableMesh* SectorMesh = nullptr;
            for (auto Object : Scene.ListObj(OBJCLASS_SCENEOBJECT))
            {
                auto Placement = static_cast<CSceneObject*>(Object);
                if (!Placement->Meshes())
                    continue;
                for (auto& Candidate : *Placement->Meshes())
                    if (Front->Contains(Placement, &Candidate))
                    {
                        Moved = Placement;
                        SectorMesh = &Candidate;
                        break;
                    }
                if (SectorMesh)
                    break;
            }
            CSectorData OriginalSector;
            Front->Capture(OriginalSector);
            if (!Check(SectorMesh && OriginalSector.sector_items.size() > 1, "select sector mesh"))
                return false;
            auto Back = static_cast<CSector*>(Scene.GetOTool(OBJCLASS_SECTOR)->CreateObject(nullptr, "sdk_back"));
            Scene.AppendObject(Back, false);
            if (!Check(Front->DelMesh(Moved, SectorMesh) == 1 && Back->AddMesh(Moved, SectorMesh) &&
                !Front->Contains(Moved, SectorMesh) && Back->Contains(Moved, SectorMesh), "transfer mesh to second sector"))
                return false;
            auto Portal = static_cast<CPortal*>(Scene.GetOTool(OBJCLASS_PORTAL)->CreateObject(nullptr, "sdk_portal"));
            Portal->SetSectors(Front, Back);
            auto& Points = Portal->Vertices();
            Points.push_back(Fvector().set(-1, 0, 0));
            Points.push_back(Fvector().set(1, 0, 0));
            Points.push_back(Fvector().set(1, 2, 0));
            Points.push_back(Fvector().set(-1, 2, 1));
            Scene.AppendObject(Portal, false);
            if (!Check(!Portal->Update(), "reject bent portal"))
                return false;
            Points.back().z = 0;
            if (!Check(Portal->Update(), "create planar four point portal"))
                return false;
            Scene.UndoSave();
            const Fvector Initial = Points.front(), Reversed = Points.back();
            const auto CheckPortal = [&](const Fvector& First)
            {
                auto P = dynamic_cast<CPortal*>(Scene.FindObjectByName("sdk_portal", OBJCLASS_PORTAL));
                auto A = dynamic_cast<CSector*>(Scene.FindObjectByName(*OriginalSector.Name, OBJCLASS_SECTOR));
                auto B = dynamic_cast<CSector*>(Scene.FindObjectByName("sdk_back", OBJCLASS_SECTOR));
                if (!A || !B || !P || P->Vertices().size() != 4 || !P->Vertices().front().similar(First))
                    return false;
                CSectorData DataA, DataB;
                A->Capture(DataA);
                B->Capture(DataB);
                CPortalData DataP;
                P->Capture(DataP);
                return DataA.sector_items.size() + 1 == OriginalSector.sector_items.size() &&
                    DataB.sector_items.size() == 1 && DataP.m_SectorFront == DataA.Name && DataP.m_SectorBack == DataB.Name;
            };
            Portal->InvertOrientation(true);
            if (!Check(CheckPortal(Reversed) && !!ExecCommand(COMMAND_UNDO) && CheckPortal(Initial) &&
                !!ExecCommand(COMMAND_REDO) && CheckPortal(Reversed), "invert portal with sector links and undo redo"))
                return false;
            auto Shape = static_cast<CEditShape*>(Scene.GetOTool(OBJCLASS_SHAPE)->CreateObject(nullptr, "sdk_shape"));
            Fsphere Sphere;
            Sphere.P.set(0, 0, 0);
            Sphere.R = 0.75f;
            Shape->add_sphere(Sphere);
            Shape->add_box(Fidentity);
            Scene.AppendObject(Shape, false);

            const auto& Effects = Scene.ListObj(OBJCLASS_PS);
            auto SourceEffect = Effects.empty() ? nullptr : dynamic_cast<EParticlesObject*>(Effects.front());
            xr_vector<shared_str> Envs;
            GetSoundEnvironmentNames(Envs);
            if (!Check(SourceEffect && Envs.size() > 1, "grouped particle and acoustic environment library"))
                return false;
            const shared_str Effect = SourceEffect->GetReferenceName();
            auto Particle = static_cast<EParticlesObject*>(Scene.GetOTool(OBJCLASS_PS)->CreateObject(nullptr, "sdk_effect"));
            auto Sound = static_cast<ESoundSource*>(Scene.GetOTool(OBJCLASS_SOUND_SRC)->CreateObject(nullptr, "sdk_fire1"));
            Scene.AppendObject(Particle, false);
            Scene.AppendObject(Sound, false);
            const shared_str SoundName = Sound->GetName();
            if (!Check(Particle->Compile(*Effect), "resolve scene particle"))
                return false;
            Sound->SetSourceWAV("ambient\\fire1");
            auto Extra = static_cast<ESoundSource*>(Scene.GetOTool(OBJCLASS_SOUND_SRC)->CreateObject(nullptr, "sdk_fire2"));
            Extra->SetSourceWAV("ambient\\fire2");
            Scene.AppendObject(Extra, false);
            auto Zone = static_cast<ESoundEnvironment*>(Scene.GetOTool(OBJCLASS_SOUND_ENV)->CreateObject(nullptr, "sdk_zone"));
            ESoundEnvironmentData Config;
            Zone->Capture(Config);
            Config.m_EnvInner = Envs.front();
            Config.m_EnvOuter = Envs.back();
            Zone->Bind(Config, 0);
            Scene.AppendObject(Zone, false);
            Scene.UndoSave();
            const auto CheckMedia = [&]()
            {
                auto Volume = dynamic_cast<CEditShape*>(Scene.FindObjectByName("sdk_shape", OBJCLASS_SHAPE));
                auto FX = dynamic_cast<EParticlesObject*>(RootObject(OBJCLASS_PS));
                auto One = dynamic_cast<ESoundSource*>(Scene.FindObjectByName(*SoundName, OBJCLASS_SOUND_SRC));
                auto Two = dynamic_cast<ESoundSource*>(Scene.FindObjectByName("sdk_fire2", OBJCLASS_SOUND_SRC));
                auto Environment = dynamic_cast<ESoundEnvironment*>(Scene.FindObjectByName("sdk_zone", OBJCLASS_SOUND_ENV));
                if (!Volume || !FX || !One || !Two || !Environment)
                    return false;
                ESoundEnvironmentData Env;
                Environment->Capture(Env);
                return Volume->GetShapes().size() == 2 && FX->RefCompare(*Effect) &&
                    !xr_strcmp(One->GetSourceWAV(), "ambient\\fire1") && !xr_strcmp(Two->GetSourceWAV(), "ambient\\fire2") &&
                    Env.m_EnvInner == Config.m_EnvInner && Env.m_EnvOuter == Config.m_EnvOuter;
            };
            if (!Check(CheckMedia() && !!ExecCommand(COMMAND_UNDO) && Scene.ListObj(OBJCLASS_SOUND_ENV).empty() &&
                !!ExecCommand(COMMAND_REDO) && CheckMedia(), "shape, particle, sound pair and environment undo redo"))
                return false;
            if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SOUND_SRC))
                return false;
            Scene.SelectObjects(false, OBJCLASS_SOUND_SRC);
            Scene.FindObjectByName(*SoundName, OBJCLASS_SOUND_SRC)->Select(true);
            if (!Check(!!ExecCommand(COMMAND_DELETE_SELECTION) &&
                !Scene.FindObjectByName(*SoundName, OBJCLASS_SOUND_SRC) &&
                Scene.FindObjectByName("sdk_fire2", OBJCLASS_SOUND_SRC) &&
                !!ExecCommand(COMMAND_UNDO) && CheckMedia() && !!ExecCommand(COMMAND_REDO) &&
                !Scene.FindObjectByName(*SoundName, OBJCLASS_SOUND_SRC) && !!ExecCommand(COMMAND_UNDO) && CheckMedia(),
                "delete first sound without losing second, undo redo"))
                return false;
            if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT))
                return false;
            const xr_string LayersFile = Workspace + "\\layers.level";
            if (!Check(!!ExecCommand(COMMAND_SAVE, LayersFile, 66) && !!ExecCommand(COMMAND_CLEAR), "save tool layers"))
                return false;
            OpenDocument(LayersFile.c_str());
            if (!Check(CheckPortal(Reversed), "reopen sectors and portal") || !Check(CheckMedia(), "reopen shape, sound zone and sources"))
                return false;
            if (!Check(CheckLight(true) && CheckGroup(Offset) && CheckFog() &&
                FS.exist((Workspace + "\\layers\\group.part1").c_str()), "reopen edited lights, glow, grouped spawn and fog"))
                return false;
            const auto ReloadLayers = [&](LPCSTR Format)
            {
                const auto Toggle = [&](ObjClassID Id, bool Enabled)
                {
                    auto Tool = Scene.GetTool(Id);
                    const bool OK = !!ExecCommand(COMMAND_ENABLE_TARGET, Id, Enabled ? TRUE : FALSE) &&
                        !!Tool->IsEnabled() == Enabled;
                    if (!OK)
                        Msg("! SDK cannot set %s to %d", Tool->ClassName(), int(Enabled));
                    return OK;
                };
                auto Navigation = static_cast<ESceneAIMapTool*>(Scene.GetTool(OBJCLASS_AIMAP));
                const size_t Nodes = Navigation->Nodes().size();
                if (!Check(!ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_SCENEOBJECT, FALSE) &&
                    Scene.GetTool(OBJCLASS_SCENEOBJECT)->IsEnabled(), "keep mandatory static layer"))
                    return false;
                for (auto Id : {OBJCLASS_LIGHT, OBJCLASS_GLOW, OBJCLASS_SHAPE, OBJCLASS_SOUND_SRC, OBJCLASS_SOUND_ENV,
                    OBJCLASS_PS, OBJCLASS_FOG_VOL, OBJCLASS_WAY, OBJCLASS_SPAWNPOINT, OBJCLASS_GROUP, OBJCLASS_AIMAP,
                    OBJCLASS_DO, OBJCLASS_WM})
                {
                    auto Tool = Scene.GetTool(Id);
                    auto Objects = Scene.GetOTool(Id);
                    const auto Count = Objects ? Objects->GetObjects().size() : 0;
                    if (!Toggle(Id, false))
                        return false;
                    bool Cleared = Id != OBJCLASS_AIMAP || Navigation->Nodes().empty();
                    if (Objects)
                        for (auto Entry : Objects->GetObjects())
                            Cleared &= Entry->GetOwner() != nullptr;
                    if (!Check(Cleared && Toggle(Id, true) &&
                        (!Objects || Count == Objects->GetObjects().size()) && Nodes == Navigation->Nodes().size(),
                        make_string("%s reload %s", Format, Tool->ClassName()).c_str()))
                        return false;
                }
                if (!Check(Toggle(OBJCLASS_PORTAL, false) && Toggle(OBJCLASS_SECTOR, false) &&
                    !ExecCommand(COMMAND_ENABLE_TARGET, OBJCLASS_PORTAL, TRUE) &&
                    Toggle(OBJCLASS_SECTOR, true) && Toggle(OBJCLASS_PORTAL, true) && CheckPortal(Reversed),
                    "reload sectors before dependent portal"))
                    return false;
                return Check(CheckMedia() && CheckLight(true) && CheckGroup(Offset) && CheckFog(),
                    "retain edited properties after layer reload");
            };
            if (!ReloadLayers("split"))
                return false;
            const xr_string BinaryFile = Workspace + "\\binary.level";
            if (!Check(LTools->SaveDocument(BinaryFile.c_str(), true, true) &&
                !!ExecCommand(COMMAND_CLEAR), "save binary tool streams"))
                return false;
            OpenDocument(BinaryFile.c_str());
            if (!Check(!stricmp(Scene.FileName.c_str(), BinaryFile.c_str()), "reopen binary level") ||
                !Check(CheckPortal(Reversed), "binary sectors and portal") ||
                !Check(CheckMedia(), "binary shape, effect and sound") ||
                !Check(CheckLight(true) && CheckGroup(Offset) && CheckFog(), "binary light, glow, group and fog"))
                return false;
            if (!ReloadLayers("binary"))
                return false;
            if (!Check(!!ExecCommand(COMMAND_UNLOAD_LEVEL_PART, OBJCLASS_GLOW, TRUE), "disable glow tool") ||
                !Check(!RootObject(OBJCLASS_GLOW), "clear ungrouped glow") ||
                !Check(!!ExecCommand(COMMAND_LOAD_LEVEL_PART, OBJCLASS_GLOW, TRUE), "enable glow tool") ||
                !Check(CheckLight(true),
                "unload and reload embedded glow"))
                return false;
            if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_GLOW))
                return false;
            Scene.SelectObjects(true, OBJCLASS_GLOW);
            if (!Check(!!ExecCommand(COMMAND_DELETE_SELECTION) && !RootObject(OBJCLASS_GLOW) &&
                !!ExecCommand(COMMAND_UNDO) && CheckLight(true) && !!ExecCommand(COMMAND_REDO) &&
                !RootObject(OBJCLASS_GLOW), "delete binary glow layer, undo redo"))
                return false;
            if (!Check(LTools->SaveDocument(LayersFile.c_str(), false, true) &&
                FS.exist((Workspace + "\\layers\\glow.part").c_str()) && !!ExecCommand(COMMAND_CLEAR),
                "save binary over split project"))
                return false;
            OpenDocument(LayersFile.c_str());
            if (!Check(!stricmp(Scene.FileName.c_str(), LayersFile.c_str()) && !RootObject(OBJCLASS_GLOW) &&
                CheckMedia() && CheckPortal(Reversed) && CheckGroup(Offset) && CheckFog(),
                "deleted inline layer masks obsolete external part"))
                return false;
            // Exercise the tool-load rollback after the project header and static
            // geometry have already been accepted. Only touch our saved fixture.
            const auto RejectGlowVersion = [&]()
            {
                std::fstream Stream(BinaryFile.c_str(), std::ios::in | std::ios::out | std::ios::binary);
                Stream.seekg(0, std::ios::end);
                const auto Length = Stream.tellg();
                if (Length <= 0 || Length > INT_MAX)
                    return false;
                xr_vector<char> Bytes(static_cast<size_t>(Length));
                Stream.seekg(0);
                if (!Stream.read(Bytes.data(), Bytes.size()))
                    return false;
                IReader Level(Bytes.data(), u32(Bytes.size()));
                const auto Size = Level.find_chunk(0x8000 + OBJCLASS_GLOW);
                if (!Size || Size > Level.elapsed())
                    return false;
                IReader Layer(Level.pointer(), Size);
                if (Layer.find_chunk(0x1001) != sizeof(u16))
                    return false;
                const u16 Unsupported = 0xffff;
                Stream.seekp(Level.tell() + Layer.tell());
                return !!Stream.write(reinterpret_cast<const char*>(&Unsupported), sizeof(Unsupported)).flush();
            };
            if (!Check(RejectGlowVersion() && !LTools->Load(BinaryFile.c_str()) &&
                !stricmp(Scene.FileName.c_str(), LayersFile.c_str()) && !Scene.IsModified() &&
                !RootObject(OBJCLASS_GLOW) && CheckMedia() && CheckPortal(Reversed) && CheckGroup(Offset) && CheckFog(),
                "reject invalid embedded glow and preserve current project"))
                return false;
            if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT))
                return false;
            if (!ExecCommand(COMMAND_CLEAR))
                return false;
            OpenDocument(LevelFile.c_str());
            if (!Check(CheckLight(false) && CheckGroup(Origin) && Scene.ObjCount() == SavedCount, "reopen original layer state"))
                return false;
            {
                string_path Source, Import, Raw, Compiled;
                if (!Check(!!FS.exist(Source, "$sdk_textures$", "user\\user_shaderball_metal.tga"),
                    "original shaderball source texture"))
                    return false;
                xr_sprintf(Import, "%s\\import\\", Workspace.c_str());
                xr_sprintf(Raw, "%s\\raw\\", Workspace.c_str());
                xr_sprintf(Compiled, "%s\\compiled\\", Workspace.c_str());
                ScopedCheckPath ImportPath("$import$", Import);
                ScopedCheckPath RawPath("$sdk_textures$", Raw);
                ScopedCheckPath CompiledPath("$sdk_game_textures$", Compiled);
                LPCSTR Local = "user_shaderball_metal.tga";
                LPCSTR Name = "user\\user_shaderball_metal";
                FS.file_copy(Source, (xr_string(Import) + Local).c_str());
                FS_FileSet Files, RawFiles;
                ETextureThumbnail Thumb(Name, false);
                if (!Check(!!FS.exist("$import$", Local) && ImageLib.GetLocalNewTextures(Files) == 1, "list new texture") ||
                    !Check(ImageLib.CreateTextureThumbnail(&Thumb, Local, "$import$", true), "create TGA thumbnail") ||
                    !Check(ImageLib.SafeCopyLocalToServer(Files), "save imported TGA") ||
                    !Check(ImageLib.GetTexturesRaw(RawFiles) == 1,
                    "import shaderball TGA into texture library"))
                    return false;
                if (!Check(ImageLib.SynchronizeTextures(&RawFiles) && Thumb.Valid() &&
                    FS.exist("$sdk_game_textures$", "user\\user_shaderball_metal.thm") &&
                    FS.exist("$sdk_game_textures$", "user\\user_shaderball_metal.dds"),
                    "synchronize THM and DDS"))
                    return false;
                ETextureThumbnail Params(Name, false), Preview(Name, false);
                if (!Check(Params.Load() && Params._Width() == Thumb._Width() && Params._Height() == Thumb._Height() &&
                    ImageLib.CreateTextureThumbnail(&Preview, "user\\user_shaderball_metal.dds", "$sdk_game_textures$", false) &&
                    Preview._Width() == Thumb._Width() && Preview._Height() == Thumb._Height(),
                    "reopen THM and decode DX11 DDS"))
                    return false;
                if (!Check(!!ExecCommand(COMMAND_IMAGE_EDITOR) && UIImageEditorForm::Form, "open texture library"))
                    return false;
                auto RawPicker = UIChooseForm::GetEvents(smTextureRaw);
                ChooseItemVec RawItems;
                if (RawPicker)
                    RawPicker->on_fill(RawItems, nullptr);
                bool FoundSource = false;
                for (auto& Item : RawItems)
                    if (!stricmp(*Item.name, Name))
                    {
                        PropItemVec Info;
                        ImTextureID Texture = nullptr;
                        RawPicker->on_sel(&Item, Info);
                        RawPicker->on_get_texture(*Item.name, Texture);
                        FoundSource = Info.size() == 5 && Texture;
                        if (Texture)
                            Texture->Release();
                        for (auto& Field : Info)
                            xr_delete(Field);
                        break;
                    }
                if (!Check(FoundSource, "source texture picker metadata and DX11 preview"))
                    return false;
                auto Images = UIImageEditorForm::Form;
                Images->m_ItemList->SelectItem(Name);
                auto Format = Images->m_ItemProps->FindItem("Format");
                if (!Check(!Images->bReadonlyMode && Images->m_Texture && Images->m_THM_Current.size() == 1 &&
                    Images->m_THM_Current.front()->Valid() && Format, "select source texture with DX11 preview"))
                    return false;
                u32 Compression = Params._Format().fmt == STextureParams::tfDXT5 ?
                    STextureParams::tfDXT1 : STextureParams::tfDXT5;
                if (!Check(Format->AfterEdit<TokenValue<u32>, u32>(Compression) &&
                    Format->ApplyValue<TokenValue<u32>, u32>(Compression), "edit compression through Format"))
                    return false;
                Images->m_ItemProps->setModified(true);
                if (!Check(Images->UpdateLib(), "apply texture library changes"))
                    return false;
                Images->OnItemsFocused(nullptr);
                if (!Check(!Images->m_Texture && Images->m_THM_Current.empty() && Images->m_ItemProps->Empty(),
                    "clear texture selection"))
                    return false;
                UIImageEditorForm::Shutdown();
                ETextureThumbnail Updated(Name, false);
                if (!Check(Updated.Load() && u32(Updated._Format().fmt) == Compression,
                    "resynchronize changed compression"))
                    return false;
            }
            string_path WaveFile;
            if (SDKArgument(L"-sdk_check_wave", WaveFile, sizeof(WaveFile)))
            {
                string_path Raw, Compiled;
                xr_sprintf(Raw, "%s\\wav\\", Workspace.c_str());
                xr_sprintf(Compiled, "%s\\ogg\\", Workspace.c_str());
                ScopedCheckPath WavPath("$sounds$", Raw);
                ScopedCheckPath OggPath("$sdk_sounds$", Compiled);
                std::ifstream Input(WaveFile, std::ios::binary);
                std::vector<char> Bytes((std::istreambuf_iterator<char>(Input)), std::istreambuf_iterator<char>());
                CMemoryWriter Wave;
                if (!Check(!Bytes.empty() && Bytes.size() <= UINT_MAX, "read source PCM"))
                    return false;
                Wave.w(Bytes.data(), u32(Bytes.size()));
                const xr_string Source = xr_string(Raw) + "sdk_pickup.wav";
                if (!Check(Wave.save_to(Source.c_str()) && CSoundManager::SynchronizeSounds() &&
                    FS.exist("$sounds$", "sdk_pickup.thm") && FS.exist("$sdk_sounds$", "sdk_pickup.ogg"),
                    "encode WAV with AXR metadata"))
                    return false;
                ESoundThumbnail Thumb("sdk_pickup", false);
                auto Play = [](float Distance)
                {
                    ref_sound Preview;
                    Preview.create("sdk_pickup", st_Effect, sg_Undefined);
                    const auto Source = static_cast<CSoundRender_Source*>(Preview._handle());
                    if (!Source || !Source->length_ms())
                        return false;
                    Preview.play(nullptr, sm_2D);
                    const bool Valid = Preview._feedback() && fsimilar(Source->m_fMinDist, Distance);
                    Preview.stop();
                    Preview.destroy();
                    return Valid;
                };
                if (!Check(Thumb.Load() && Play(Thumb.MinDist()), "play synchronized sound"))
                    return false;
                Thumb.SetMinDist(4.f);
                Thumb.Save(int(time(nullptr)));
                FS_FileSet Selection;
                Selection.insert(FS_File(xr_string("sdk_pickup")));
                if (!Check(CSoundManager::SynchronizeSounds(&Selection) && Thumb.Load() && fsimilar(Thumb.MinDist(), 4.f) &&
                    Play(4.f), "play updated OGG with edited distance"))
                    return false;
            }
            if (!SDKArgument(L"-sdk_check_build"))
                return true;
            {
                CEditableObject Model(Materials);
                if (!Check(Model.Load((Workspace + "\\shaderball.object").c_str()) && Model.IsMUStatic() &&
                    Model.HasFlag(CEditableObject::eoUsingLOD), "reopen multiple usage object"))
                    return false;
                string_path Textures;
                xr_sprintf(Textures, "%s\\", Workspace.c_str());
                ScopedCheckPath TextureDirectory("$sdk_textures$", Textures);
                if (!Check(CreateDirectoryA((Workspace + "\\lod").c_str(), nullptr) &&
                    ImageLib.CreateLODTexture(Model, "lod\\lod_shaderball", 1), "generate LOD color and hemi normals"))
                    return false;
                FS.rescan_path((Workspace + "\\lod\\").c_str(), FALSE);
                SceneBuilder LODBuilder;
                if (!Check(LODBuilder.BuildObjectLOD(Fidentity, &Model, 0, "shaderball") == 0 &&
                    LODBuilder.l_lods.size() == 1 && !LODBuilder.l_lods.front().data.empty() &&
                    LODBuilder.l_lods.front().data.size() == LODBuilder.l_lods.front().ndata.size(),
                    "level builder reads both LOD atlases"))
                    return false;
            }
            string_path Destination;
            xr_sprintf(Destination, "%s\\levels\\", Workspace.c_str());
            ScopedCheckPath LevelDirectory("$sdk_levels$", Destination);
            if (!Check(Builder.Compile(false, false), "export current scene"))
                return false;
            const auto HasOutput = [&](LPCSTR Name)
            {
                WIN32_FILE_ATTRIBUTE_DATA Data = {};
                const auto Path = Builder.MakeLevelPath(Name);
                if (!Check(!strnicmp(Path.c_str(), Destination, xr_strlen(Destination)) &&
                    GetFileAttributesExA(Path.c_str(), GetFileExInfoStandard, &Data) &&
                    (Data.nFileSizeLow || Data.nFileSizeHigh), Name))
                    return false;
                Msg("* SDK exported %s: %lu bytes", Name, Data.nFileSizeLow);
                return true;
            };
            for (LPCSTR Name : { "build.prj", "level.spawn", "level.ps_static", "level.game", "build.aimap" })
                if (!HasOutput(Name))
                    return false;
            {
                auto Export = FS.r_open(Builder.MakeLevelPath("level.spawn").c_str());
                if (!Check(Export != nullptr, "open exported level.spawn"))
                    return false;
                xr_set<shared_str> Names;
                u32 GraphPoints = 0;
                bool Valid = true;
                for (u32 Index = 0; Valid; ++Index)
                {
                    NET_Packet Packet, Saved;
                    Packet.B.count = Export->find_chunk(Index);
                    if (!Packet.B.count)
                        break;
                    if (Packet.B.count <= sizeof(u16) || Packet.B.count >= NET_PacketSizeLimit ||
                        Packet.B.count > u32(Export->elapsed()))
                    {
                        Valid = false;
                        break;
                    }
                    Packet.timeReceive = 0;
                    Export->r(Packet.B.data, Packet.B.count);
                    const auto Section = reinterpret_cast<LPCSTR>(Packet.B.data + sizeof(u16));
                    xrSEFactoryManager Entity;
                    Valid = memchr(Section, 0, Packet.B.count - sizeof(u16)) &&
                        Entity.CreateEntity(Section, &Packet) && Entity.GetName() && *Entity.GetName() &&
                        Names.insert(Entity.GetName()).second;
                    auto Point = Valid ? dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName(Entity.GetName(), OBJCLASS_SPAWNPOINT)) : nullptr;
                    float Position[3], Angle[3];
                    Valid = Point && !stricmp(*Point->m_SpawnData.Section, Section) &&
                        Entity.GetTransform(Position, Angle) &&
                        Point->GetPosition().similar(Fvector().set(Position[0], Position[1], Position[2])) &&
                        Point->GetRotation().similar(Fvector().set(Angle[0], Angle[1], Angle[2])) &&
                        Entity.Write(Saved, true) && Saved.B.count == Packet.B.count &&
                        !memcmp(Saved.B.data, Packet.B.data, Packet.B.count);
                    unsigned char Locations[4] = {};
                    if (Entity.GetGraphPoint(Locations))
                        ++GraphPoints;
                    if (!Valid)
                        Msg("! SDK spawn mismatch at record %u, bytes %u, saved %u", Index, Packet.B.count, Saved.B.count);
                }
                FS.r_close(Export);
                if (!Check(Valid && Names.size() == 19 && GraphPoints == 11,
                    "round trip 19 level.spawn packets through xrGame including 11 graph points"))
                    return false;
            }
            {
                auto Static = Scene.GetOTool(OBJCLASS_SCENEOBJECT);
                auto& Library = Scene.GetMaterials();
                auto AddPart = [&](LPCSTR Model, LPCSTR Name, u32 Flag, float X)
                {
                    auto Material = std::find_if(Library.FirstMaterial(), Library.LastMaterial(),
                        [Flag](const auto M) { return M->Flags.is(Flag); });
                    if (Material == Library.LastMaterial())
                        return false;
                    auto Item = static_cast<CSceneObject*>(Static->CreateObject(nullptr, Name));
                    if (!Item->SetReference(Model) || !Item->IsStatic() || Item->m_Surfaces.empty())
                    {
                        Msg("! SDK part %s not static or unresolved", Model);
                        xr_delete(Item);
                        return false;
                    }
                    auto Placement = Item->Capture();
                    Placement.Position.set(X, 1.f, 0.f);
                    Placement.Flags |= CSceneObject::flUseSurface;
                    Placement.Overrides = Item->m_Surfaces;
                    for (auto& Surface : Placement.Overrides)
                    {
                        Surface.GameMtl = (*Material)->m_Name;
                        Surface.Shader = "models\\model";
                    }
                    Msg("* SDK part %s material %s", Model, *(*Material)->m_Name);
                    Item->Bind(Placement);
                    Scene.AppendObject(Item, false);
                    Item->Select(true);
                    return true;
                };
                Scene.SelectObjects(false, OBJCLASS_SCENEOBJECT);
                if (!Check(AddPart("editor\\pcube", "sdk_breakable", SDKMaterial::flBreakable, -4.f),
                        "bind breakable material to cube") ||
                    !Check(AddPart("editor\\shadertest_plane", "sdk_climb", SDKMaterial::flClimable, 4.f),
                        "bind ladder material to plane"))
                    return false;
                SExportStreams Output;
                if (!Check(Static->ExportGame(&Output) && Output.spawn.chunk == 2,
                    "export breakable and ladder spawn records") || !HasOutput("meshes\\brkbl#0.ogf"))
                    return false;
                IReader Data(Output.spawn.stream.pointer(), Output.spawn.stream.size());
                for (u32 Index = 0; Index < 2; ++Index)
                {
                    NET_Packet Packet;
                    Packet.B.count = Data.find_chunk(Index);
                    if (!Packet.B.count || Packet.B.count >= NET_PacketSizeLimit || Packet.B.count > Data.elapsed())
                        return false;
                    Data.r(Packet.B.data, Packet.B.count);
                    Packet.timeReceive = 0;
                    xrSEFactoryManager Entity;
                    const auto Section = Index ? "climable_object" : "breakable_object";
                    if (!Check(Entity.CreateEntity(Section, &Packet) && Entity.GetName() &&
                        !stricmp(Entity.GetName(), Index ? "clmbl#0" : "meshes\\brkbl#0.ogf") &&
                        (Index ? Entity.HasShape() : Entity.Visual() && *Entity.Visual()), Section))
                        return false;
                }
                Scene.RemoveSelection(OBJCLASS_SCENEOBJECT);
                if (!Check(Scene.ListObj(OBJCLASS_SCENEOBJECT).size() == 25, "remove export fixtures"))
                    return false;
            }
            // The Abakan HUD mesh also fails xrLC face validation. Keep validation on for the build selection.
            const int FullCount = Scene.ObjCount();
            for (auto Object : Scene.ListObj(OBJCLASS_SCENEOBJECT))
            {
                auto Model = static_cast<CSceneObject*>(Object);
                Model->Select(Model->RefCompare("statics\\user\\user_shaderbox") ||
                    Model->RefCompare("statics\\user\\user_shaderbox_kub") ||
                    Model->RefCompare("statics\\weapons\\wpn_abakan\\wpn_abakan_hud_static_shakal"));
            }
            Scene.RemoveSelection(OBJCLASS_SCENEOBJECT);
            Msg("* SDK build selection: %d of %d objects", Scene.ObjCount(), FullCount);
            // Exercise the original detail placement and atlas generator on the donor arena.
            auto Details = static_cast<EDetailManager*>(Scene.GetTool(OBJCLASS_DO));
            const LPCSTR Mesh = "statics\\user\\user_shaderball";
            for (auto Object : Scene.ListObj(OBJCLASS_SCENEOBJECT))
                if (static_cast<CSceneObject*>(Object)->RefCompare("mp_test\\mp_test_arena"))
                    Details->GetSnapList()->push_back(Object);
            if (!Check(!Details->GetSnapList()->empty() && Details->m_Base.LoadImage("user\\user_smallballs") &&
                Details->AppendDO(Mesh), "load detail mesh and density texture"))
                return false;
            Details->AppendIndexObject(0xffffffff, Mesh);
            Details->AppendIndexObject(0xffffffff, Mesh);
            if (!Check(Details->m_ColorIndices.size() == 1 && Details->m_ColorIndices.begin()->second.size() == 1,
                "unique detail mesh assignment"))
                return false;
            // map_test.detail_object.part explicitly disables drawing (0x1006 = 0).
            // Enable it through the original tool property in the unsaved scene.
            // The sample shader ball is much larger than a blade of grass.
            Details->Density = 2.f;
            if (!Check(SetDetailDrawFlag(*Details, "Draw objects", true), "enable detail objects in tool properties") ||
                !Check(Details->Initialize(), "generate detail slots"))
                return false;
            if (!Check(FullCount - Scene.ObjCount() == 6 &&
                Builder.Compile(false, false), "export build selection") || !HasOutput("build.prj"))
                return false;
            if (!HasOutput("build.details") || !HasOutput("build_details.dds"))
                return false;
            if (!SDKArgument(L"-sdk_check_workers"))
                return true;
            if (!Check(FS.path_exist("$sdk_configs$"), "project spawn level definitions"))
                return false;
            // Use the project's worker mappings for source data. Keep every build
            // output (including spawn, error reports and worker logs) local to the check.
            const std::string Project = FS.get_path("$sdk_root$")->m_Path;
            std::ifstream Source(Project + "fs.ltx");
            std::ofstream Paths((Workspace + "\\fs.ltx").c_str());
            if (!Source || !Paths)
                return Check(false, "open worker mappings");
            unsigned Redirected = 0;
            for (std::string Line; std::getline(Source, Line); )
            {
                if (Line.empty() || Line.front() == ';')
                    continue;
                if (!Line.compare(0, 13, "$game_levels$"))
                {
                    Line = "$game_levels$ = true | false | $fs_root$ | levels\\";
                    Redirected |= 1;
                }
                else if (!Line.compare(0, 12, "$game_spawn$"))
                {
                    Line = "$game_spawn$ = true | false | $fs_root$ | spawns\\";
                    Redirected |= 2;
                }
                else if (!Line.compare(0, 13, "$server_root$"))
                    Line = "$server_root$ = false | false | $fs_root$";
                else if (!Line.compare(0, 11, "$game_data$") || !Line.compare(0, 18, "$server_data_root$"))
                {
                    const size_t Root = Line.find("$fs_root$");
                    if (Root == std::string::npos)
                        return Check(false, "unexpected source mapping");
                    Line.replace(Root, 9, Project);
                }
                Paths << Line << '\n';
            }
            Paths.close();
            if (!Check(Paths && Source.eof() && Redirected == 3 && CreateDirectoryA((Workspace + "\\spawns").c_str(), nullptr),
                "private worker mappings"))
                return false;
            return true;
        };
        const bool Passed = RoundTrip();
        EPrefs->scene_recent_list = Recent;
        if (!Passed)
            return false;
        if (!(SDKArgument(L"-sdk_check_build") && SDKArgument(L"-sdk_check_workers")))
            CheckFrame = 21;
        else if (SDKArgument(L"-sdk_check_compile_menu"))
        {
            WorkerStart = GetTickCount64();
            CheckFrame = 119;
            Msg("* SDK check waiting for Compile menu");
        }
        return true;
    }
    case 119:
        if (!LTools->IsCompilerRunning())
        {
            --CheckFrame;
            return GetTickCount64() - WorkerStart < 90000 || Check(false, "Compile menu timeout");
        }
        WorkerStart = GetTickCount64();
        CheckFrame = 14;
        return Check(Activate(TUI::Actor), "Compile menu worker started");
    case 13:
    case 14:
    case 15:
    case 116:
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 125:
    {
        // The regular session frame polls the job, including while Actor is active.
        if (LTools->IsCompilerRunning())
        {
            if (GetTickCount64() - WorkerStart > 120000)
                LTools->Terminated();
            --CheckFrame;
            return true;
        }
        string_path JobRoot;
        xr_sprintf(JobRoot, "%s\\", CheckFolder.c_str());
        ScopedCheckPath Jobs("$sdk_root$", JobRoot);
        ScopedCheckPath Library("$sdk_library$", JobRoot);
        const auto Finished = [&](LPCSTR Name)
        {
            Msg("* SDK worker %s exit %lu", Name, LTools->BuildResult());
            return Check(LTools->BuildResult() == ERROR_SUCCESS, Name);
        };
        const auto Built = [&](LPCSTR File)
        {
            WIN32_FILE_ATTRIBUTE_DATA Data = {};
            const auto Path = CheckFolder + "\\levels\\map_test\\" + File;
            return Check(GetFileAttributesExA(Path.c_str(), GetFileExInfoStandard, &Data) &&
                (Data.nFileSizeLow || Data.nFileSizeHigh), File);
        };
        WorkerStart = GetTickCount64();
        switch (CheckFrame - 1)
        {
        case 13:
            LTools->RunXrLC();
            return Check(LTools->IsCompilerRunning() && Activate(TUI::Actor), "model editor during level build");
        case 14:
            if (!Finished("xrLC") || !Built("level") || !Built("level.cform") ||
                !Built("level.geom") || !Built("level.geomx") || !Check(Activate(TUI::Level), "return from model editor"))
                return false;
            LTools->RunXrDO();
            return Check(LTools->IsCompilerRunning(), "start detail lighting");
        case 15:
            if (!Finished("xrDO_Light") || !Built("level.details"))
                return false;
            LTools->RunXrAI_AIMap(true);
            return Check(LTools->IsCompilerRunning(), "start draft navigation build");
        case 16:
            if (!Finished("xrAI draft") || !Built("level.ai"))
                return false;
            LTools->RunXrAI_Verify();
            if (!Check(LTools->IsCompilerRunning(), "start cancellable xrAI verification"))
                return false;
            LTools->Terminated();
            CheckFrame = 116;
            return true;
        case 116:
            if (!Check(LTools->BuildResult() == ERROR_CANCELLED && Built("level.ai"),
                "cancel xrAI verification without losing navigation"))
                return false;
            CheckFrame = 17;
            LTools->RunXrAI_Verify();
            return Check(LTools->IsCompilerRunning(), "restart draft navigation check");
        case 17:
            if (!Finished("xrAI draft verify"))
                return false;
            LTools->RunXrAI_AIMap(false);
            return Check(LTools->IsCompilerRunning(), "start navigation build");
        case 18:
            if (!Finished("xrAI") || !Built("level.ai"))
                return false;
            LTools->RunXrAI_Verify();
            return Check(LTools->IsCompilerRunning(), "start navigation check");
        case 19:
            if (!Finished("xrAI verify"))
                return false;
            LTools->RunXrAI_Spawn(true, "all");
            return Check(LTools->IsCompilerRunning(), "start spawn build");
        case 20:
        {
            if (!Finished("native all.spawn"))
                return false;
            const auto Spawns = CheckFolder + "\\spawns\\";
            const auto Target = Spawns + "all.spawn";
            IReader* Spawn = FS.r_open(Target.c_str());
            if (!Check(Spawn != nullptr, "open all.spawn"))
                return false;
            const bool Header = Spawn->find_chunk(0) >= 44;
            u32 Objects = 0, Levels = 0;
            if (Header)
            {
                Spawn->advance(4 + 2 * 16);
                Objects = Spawn->r_u32();
                Levels = Spawn->r_u32();
            }
            Msg("* SDK spawn: %u objects, %u levels", Objects, Levels);
            const bool Valid = Objects && Levels == 1 && Spawn->find_chunk(1) && Spawn->find_chunk(3) && Spawn->find_chunk(4);
            Spawn->seek(0);
            xr_vector<u8> Before(Spawn->length());
            Spawn->r(Before.data(), Spawn->length());
            const bool Entities = Valid && CheckSpawnObjects(*Spawn, Scene, Objects);
            IReader* Routes = Valid ? Spawn->open_chunk(3) : nullptr;
            CMemoryWriter Saved;
            if (Routes)
            {
                CPatrolPathStorage Loaded;
                Loaded.load(*Routes);
                Loaded.save(Saved);
                Routes->close();
            }
            auto Graph = Valid ? Spawn->open_chunk(4) : nullptr;
            u32 PointCount = 0;
            const bool GraphValid = Graph && CheckSpawnGraph(*Graph, nullptr, PointCount);
            if (Graph)
                Graph->close();
            FS.r_close(Spawn);
            if (!Check(Entities, "read and reserialize all.spawn entities with game factory") ||
                !Check(GraphValid && PointCount == ExpectedPointCount, "compare all.spawn graph death points with editor"))
                return false;
            Msg("* SDK patrol editor %u bytes, compiler %u bytes", u32(ExpectedRoutes.size()), Saved.size());
            if (!Check(Valid, "read all.spawn header, objects, patrol paths and graph") ||
                !Check(!ExpectedRoutes.empty() && ExpectedRoutes.size() == Saved.size() &&
                    !memcmp(ExpectedRoutes.data(), Saved.pointer(), Saved.size()), "all.spawn patrol chunk matches editor"))
                return false;
            // Start a real rebuild of the same project, then cancel before publishing.
            PublishedSpawn.swap(Before);
            if (!Check(LTools->Run(CLevelToolResources::BuildSpawn, "map_test", "all"), "restart published spawn build"))
                return false;
            LTools->Terminated();
            CheckFrame = 125;
            return true;
        }
        case 125:
        {
            const auto Spawns = CheckFolder + "\\spawns\\";
            std::ifstream Input((Spawns + "all.spawn").c_str(), std::ios::binary | std::ios::ate);
            if (Input.tellg() != PublishedSpawn.size())
                return Check(false, "published spawn size after cancellation");
            xr_vector<u8> Actual(PublishedSpawn.size());
            Input.seekg(0);
            if (!Check(LTools->BuildResult() == ERROR_CANCELLED &&
                Input.read(reinterpret_cast<char*>(Actual.data()), Actual.size()) && Actual == PublishedSpawn,
                "cancel spawn rebuild without changing published bytes"))
                return false;
            WIN32_FIND_DATAA Entry;
            HANDLE Staged = FindFirstFileA((Spawns + "sdk_*.spawn").c_str(), &Entry);
            if (Staged != INVALID_HANDLE_VALUE)
                FindClose(Staged);
            if (!Check(Staged == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND,
                "remove cancelled spawn output"))
                return false;
            CheckFrame = 21;
            break;
        }
        }
        return true;
    }
    case 21:
        if (!SDKArgument(L"-sdk_check_build"))
            break;
        UI->Camera.Set(Scene.Document.HPB, Scene.Document.Position);
        if (!ExecCommand(COMMAND_SHOW_TARGET, OBJCLASS_DO, FALSE))
            return false;
        CheckFrame = 120;
        return true;
    case 120:
        if (!UI->Viewport.ReadPixels(WallBackground, WallWidth, WallHeight) ||
            !ExecCommand(COMMAND_SHOW_TARGET, OBJCLASS_DO, TRUE))
            return false;
        PreviewStart = GetTickCount64();
        return true;
    case 121:
    {
        if (GetTickCount64() - PreviewStart < (SDKArgument(L"-sdk_check_details") ? 12000 : 400))
        {
            UI->RedrawScene();
            --CheckFrame;
            return true;
        }
        xr_vector<u32> Pixels;
        u32 Width = 0, Height = 0;
        if (!UI->Viewport.ReadPixels(Pixels, Width, Height) || Width != WallWidth || Height != WallHeight)
            return false;
        u32 Changed = 0;
        for (u32 I = 0; I < Pixels.size(); ++I)
            if ((Pixels[I] ^ WallBackground[I]) & 0xffffff)
                ++Changed;
        auto Details = static_cast<EDetailManager*>(Scene.GetTool(OBJCLASS_DO));
        u32 Placed = 0, Instances = 0, Visible = 0;
        for (const auto& Slot : Details->cache_pool)
        {
            if (Slot.empty)
                continue;
            ++Placed;
            for (const auto& Group : Slot.G)
            {
                Instances += u32(Group.items.size());
                for (const auto& Wave : Group.r_items)
                    Visible += u32(Wave.size());
            }
        }
        Msg("* SDK detail layer: %u slots, %u instances, %u visible, %u changed pixels",
            Placed, Instances, Visible, Changed);
        if (!Check(Placed && Instances && Visible, "decompress and cull detail instances"))
            return false;
        if (!Check(Changed > Width * Height / 100, "detail layer affects DX11 target") ||
            !SetDetailDrawFlag(*Details, "Draw objects", false) ||
            !SetDetailDrawFlag(*Details, "Draw base texture", true) ||
            !SetDetailDrawFlag(*Details, "Base texture blended", false) ||
            !Check(Details->DrawBase() && !Details->DrawObjects(), "switch to density projection"))
            return false;
        UI->RedrawScene();
        PreviewStart = GetTickCount64();
        return true;
    }
    case 122:
    case 123:
    {
        const bool Blend = CheckFrame == 124;
        if (SDKArgument(L"-sdk_check_projection") && GetTickCount64() - PreviewStart < 8000)
        {
            --CheckFrame;
            return true;
        }
        xr_vector<u32> Pixels;
        u32 Width = 0, Height = 0;
        if (!UI->Viewport.ReadPixels(Pixels, Width, Height) || Width != WallWidth || Height != WallHeight)
            return false;
        u32 Changed = 0;
        for (u32 I = 0; I < Pixels.size(); ++I)
            if ((Pixels[I] ^ WallBackground[I]) & 0xffffff)
                ++Changed;
        Msg("* SDK detail projection: %u changed pixels, blended %d", Changed, int(Blend));
        if (!Check(Changed > Width * Height / 100, Blend ? "blend detail density map" : "project detail density map"))
            return false;
        auto Details = static_cast<EDetailManager*>(Scene.GetTool(OBJCLASS_DO));
        if (Blend)
        {
            CMemoryWriter Stored, Restored;
            const auto Snap = *Details->GetSnapList();
            Details->SaveStream(Stored);
            IReader File(Stored.pointer(), Stored.size());
            if (!Check(Details->LoadSelection(File) && Details->DrawBase() && Details->BlendBase() &&
                !Details->DrawObjects() && Details->Density == 2.f && Details->m_Base.Valid() &&
                *Details->GetSnapList() == Snap && Details->FindObjectInColorIndices(0xffffffff, "statics\\user\\user_shaderball"),
                "restore detail slots, snap objects, texture, flags and mesh"))
                return false;
            Details->SaveStream(Restored);
            if (!Check(Stored.size() == Restored.size() && !memcmp(Stored.pointer(), Restored.pointer(), Stored.size()),
                "detail layer repeat save") || !SetDetailDrawFlag(*Details, "Draw base texture", false) ||
                !SetDetailDrawFlag(*Details, "Draw objects", true))
                return false;
            UI->RedrawScene();
            PreviewStart = GetTickCount64();
            return true;
        }
        WallBackground.swap(Pixels);
        if (!SetDetailDrawFlag(*Details, "Base texture blended", true))
            return false;
        UI->RedrawScene();
        PreviewStart = GetTickCount64();
        return true;
    }
    case 124:
    {
        if (GetTickCount64() - PreviewStart < 400)
        {
            UI->RedrawScene();
            --CheckFrame;
            return true;
        }
        auto Details = static_cast<EDetailManager*>(Scene.GetTool(OBJCLASS_DO));
        u32 Visible = 0;
        for (const auto& Slot : Details->cache_pool)
            if (!Slot.empty)
                for (const auto& Group : Slot.G)
                    for (const auto& Wave : Group.r_items)
                        Visible += u32(Wave.size());
        if (!Check(Details->DrawObjects() && !Details->DrawBase() && Visible, "redisplay restored detail instances"))
            return false;
        break;
    }
    default:
        return false;
    }
    if (!Activate(TUI::Level) || !ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SPAWNPOINT))
        return false;
    auto Actor = dynamic_cast<CSpawnPoint*>(Scene.FindObjectByName("zaton_actor", OBJCLASS_SPAWNPOINT));
    if (!Check(Actor && Actor->ObjectKinematics(), "restored actor kinematics"))
        return false;
    Actor->Select(1);
    if (!Check(!!ExecCommand(COMMAND_SIMULATE, TRUE) && g_scene_physics.Simulating(),
        "exit with active level simulation"))
        return false;
    if (Check(CleanCheckFolder(), "clean workspace"))
        Msg("* SDK check complete");
    FlushLog();
    return false;
}

bool EditorSession::CleanCheckFolder()
{
    if (CheckFolder.empty())
        return true;
    std::error_code Error;
    std::filesystem::remove_all(std::filesystem::path(CheckFolder.c_str()), Error);
    if (!Error)
        CheckFolder.clear();
    return !Error;
}
