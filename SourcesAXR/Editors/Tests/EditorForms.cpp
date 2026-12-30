#include "../xrEProps/stdafx.h"
#include "../../xrCore/FileDialogFilter.h"
#include "../../xrEngine/SDKPlayPaths.h"
#include "../ShaderEditor/SHCompilerTools.h"
#include "../ShaderEditor/SHGameMtlTools.h"
#include "../xrECore/Editor/EditorChooseEvents.h"


#include "../xrECore/Editor/EThumbnail.h"
#include "../xrECore/Editor/ui_main.h"
#include "../xrECore/Editor/EditorTexture.h"
#include "../LevelEditor/Editor/UI_LevelTools.h"
#include "../LevelEditor/Scene/LevelSave.h"
#include "../LevelEditor/UI/UILPropertiesFrom.h"
#include "../LevelEditor/UI/UIWorldPropertiesFrom.h"
#include "../../3rd party/imgui/backends/imgui_impl_dx11.h"

#include "../xrECore/Editor/EditorRenderDevice.h"
#include "../xrECore/Editor/EditObject.h"
#include "../xrECore/Engine/xrGameMaterialLibraryEditors.h"
#include "../LevelEditor/Scene/Scene.h"
#include "../LevelEditor/Editor/Tools/AIMap/ESceneAIMapTools.h"
#include "../LevelEditor/AI/level_graph_editor.h"
#include "../LevelEditor/AI/game_graph_editor.h"
#include "../LevelEditor/AI/SoCSpawnFiles.h"
#include <fstream>
#include "../LevelEditor/Editor/Builder/Builder.h"
#include "../LevelEditor/Editor/Utils/GeometryPartExtractor.h"
#include "../xrECore/Editor/ShaderNames.h"
#include "../LevelEditor/Editor/Entry/Light/LightDefs.h"
#include <d3dx11tex.h>
#include "../../xrCDB/xr_area.h"
#include "../../xrCDB/ISpatial.h"
#include "../../xrEngine/xrLevel.h"
#include "../xrECore/Editor/ImageManager.h"

static bool CheckTextureThumbnail(ID3D11Device* Device)
{
    auto Image = CreateThumbnail("user\\user_smallballs", ECustomThumbnail::ETTexture, true);
    auto Texture = dynamic_cast<ETextureThumbnail*>(Image);
    ImTextureID Preview = nullptr;
    bool Ok = Texture && Texture->Valid() && Texture->_Width() == 128 && Texture->_Height() == 128 &&
        Texture->_Format().fmt == STextureParams::tfDXT1 && Texture->Upload(Device, Preview) && Preview;
    if (Preview)
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC Desc = {};
        Preview->GetDesc(&Desc);
        Ok = Ok && Desc.Format == DXGI_FORMAT_B8G8R8X8_UNORM && Desc.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D;
        Preview->Release();
    }
    xr_delete(Image);
    if (!Ok)
        return false;
    IReader* Source = FS.r_open("$sdk_game_textures$", "user\\user_smallballs.thm");
    if (!Source)
        return false;
    SEditorTextureParams Params, Reloaded;
    Ok = Params.Read(*Source);
    FS.r_close(Source);
    if (!Ok)
        return false;
    CMemoryWriter Output;
    Params.Save(Output);
    IReader Input(Output.pointer(), Output.size());
    IReader Short(Output.pointer(), Output.size() - 1);
    if (!Reloaded.Read(Input) || Reloaded.fmt != Params.fmt || Reloaded.flags.get() != Params.flags.get() ||
        Reloaded.width != Params.width || Reloaded.height != Params.height || Reloaded.Read(Short))
        return false;
    printf("DX11 texture thumbnail: user_smallballs THM/TGA, 128x128 DXT1, round trip and truncated input PASS\n");
    return true;
}

static bool CheckDetailAtlas(ID3D11Device* Device)
{
    CImageManager Images(Device);
    RStringVec Names;
    Names.push_back("user\\user_smallballs");
    Names.push_back(Names.front());
    Fvector2Vec Offsets, Scales;
    boolVec Rotated;
    U32Vec Remap;
    string_path Temp;
    if (!GetTempFileNameA(Core.ApplicationPath, "dtx", 0, Temp))
        return false;
    const xr_string Atlas = xr_string(Temp) + ".dds";
    if (GetFileAttributesA(Atlas.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        DeleteFileA(Temp);
        return false;
    }
    int Result = Images.CreateMergedTexture(Names, Atlas.c_str(), STextureParams::tfDXT5, 256, 2048,
        256, 2048, Offsets, Scales, Rotated, Remap);
    D3DX11_IMAGE_INFO Info = {};
    const HRESULT Read = D3DX11GetImageInfoFromFileA(Atlas.c_str(), nullptr, &Info, nullptr);
    DeleteFileA(Temp);
    const bool Removed = DeleteFileA(Atlas.c_str()) != FALSE;
    if (Result != 1 || FAILED(Read) || !Removed || Info.Format != DXGI_FORMAT_BC3_UNORM ||
        Info.MipLevels <= 1 || Remap.size() != 2 || Remap[0] != Remap[1] || Offsets.size() != 1 ||
        Scales.size() != 1 || Rotated.size() != 1)
    {
        printf("Details: merge %d, read %08x, format %u, mips %u\n", Result, Read, Info.Format, Info.MipLevels);
        return false;
    }
    printf("Details: %ux%u BC3 atlas, %u mip levels, shared texture remap PASS\n",
        Info.Width, Info.Height, Info.MipLevels);
    return true;
}

static bool CheckStaticCollision(EScene& Scene)
{
    CSHCompilerTools Shaders(1);
    CSHGameMtlTools Materials(1);
    string_path Path;
    if (!FS.exist(Path, "$sdk_library$", "shaders_xrlc.xr") || !Shaders.Load(Path) ||
        !FS.exist(Path, "$sdk_library$", "gamemtl.xr") || !Materials.Load(Path))
        return false;
    mesh_build_data Data;
    for (const auto& Instance : Scene.Placements())
    {
        Data.l_vert_cnt += Instance.Model->GetVertexCount();
        Data.l_face_cnt += Instance.Model->GetFaceCount() * 2;
    }
    xr_vector<Fvector> Points(Data.l_vert_cnt);
    xr_vector<CDB::TRI> Faces(Data.l_face_cnt);
    Data.l_verts = Points.data();
    Data.l_faces = Faces.data();
    bool Valid = true;
    for (const auto& Instance : Scene.Placements())
    {
        if (!GetStaticCformData(Instance.Transform(), *Instance.Model, Instance.Overrides,
            Materials.Materials(), Shaders.Items(), Data))
        {
            printf("CFORM failed on %s\n", *Instance.Name);
            Valid = false;
            break;
        }
    }
    Data.l_verts = nullptr;
    Data.l_faces = nullptr;
    if (!Valid || Data.l_vert_it < 4 || Data.l_face_it < 2)
        return false;
    for (int Index = 0; Index < Data.l_face_it; ++Index)
    {
        const auto& Face = Faces[Index];
        for (const auto Point : Face.verts)
            if (Point >= u32(Data.l_vert_it))
                return false;
        if (Face.material >= Materials.Materials().CountMaterial())
            return false;
    }
    CDB::MODEL Model;
    Model.build(Points.data(), Data.l_vert_it, Faces.data(), Data.l_face_it, nullptr, nullptr, false);
    const auto& Triangle = Faces.front();
    auto& A = Points[Triangle.verts[0]];
    auto& B = Points[Triangle.verts[1]];
    auto& C = Points[Triangle.verts[2]];
    Fvector Start, Direction;
    Direction.mknormal(A, B, C);
    Start.add(A, B).add(C).div(3.f).mad(Direction, 0.1f);
    Direction.invert();
    CDB::COLLIDER Pick;
    Pick.ray_query(&Model, Start, Direction, 0.2f);
    if (!Pick.r_count())
        return false;
    if (strstr(Core.Params, "-sdk"))
    {
        if (g_SpatialSpace || g_SpatialSpacePhysic)
            return false;
        ISpatial_DB Space, Physics;
        g_SpatialSpace = &Space;
        g_SpatialSpacePhysic = &Physics;
        hdrCFORM Header = {};
        Header.version = CFORM_CURRENT_VERSION;
        Header.vertcount = Data.l_vert_it;
        Header.facecount = Data.l_face_it;
        Header.aabb.invalidate();
        for (u32 I = 0; I < Header.vertcount; ++I)
            Header.aabb.modify(Points[I]);
        for (int Pass = 0; Pass != 2; ++Pass)
        {
            CObjectSpace Collision;
            Collision.Create(Points.data(), Faces.data(), Header, nullptr, nullptr, nullptr);
            Pick.ray_query(Collision.GetStaticModel(), Start, Direction, 0.2f);
            Valid = Valid && Pick.r_count() && g_SpatialSpace == &Space && g_SpatialSpacePhysic == &Physics;
            for (u32 I = 0; Valid && I < Header.facecount; ++I)
            {
                const auto& Actual = Collision.GetStaticTris()[I];
                Valid = Actual.material == Faces[I].material && Actual.sector == Faces[I].sector;
                for (int K = 0; K < 3; ++K)
                    Valid = Valid && Actual.verts[K] == Faces[I].verts[K];
            }
        }
        g_SpatialSpace = g_SpatialSpacePhysic = nullptr;
        if (!Valid)
            return false;
        printf("CFORM SDK: two in-memory builds, spatial database ownership, native triangles and ray hits PASS\n");
    }
    printf("CFORM map_test: %d points, %d triangles, material indices and AXR ray hit PASS\n", Data.l_vert_it, Data.l_face_it);
    return true;
}

// Exercise SBPart using an actual pair of adjacent textured faces, without a spawn session.
static bool CheckPartExport(const EScene& Scene)
{
    for (const auto& Item : Scene.Placements())
    {
        if (!Item.Model)
            return false;
        for (const auto& Mesh : Item.Model->Meshes())
        for (const auto& Entry : Mesh.SurfaceFaces())
        {
            if (Entry.second.size() < 2)
                continue;
            const auto& Source = Item.Model->Surfaces();
            const auto It = std::find_if(Source.begin(), Source.end(),
                [&](const CSurface& S) { return !stricmp(*S.Name, Entry.first.c_str()); });
            if (It == Source.end())
                return false;
            CSurface Surface = *It;
            if (!Surface.Shader.size() || !Surface.Texture.size() || !Surface.GameMtl.size())
                continue;
            const auto& A = Mesh.Faces()[Entry.second.front()];
            const auto Adjacent = std::find_if(Entry.second.begin() + 1, Entry.second.end(), [&](int Index)
            {
                int Count = 0;
                for (const auto& Left : A.pv)
                    for (const auto& Right : Mesh.Faces()[Index].pv)
                        Count += Left.pindex == Right.pindex;
                return Count == 2;
            });
            if (Adjacent == Entry.second.end())
                continue;

            SBPart Part;
            SBAdjVec Adjacency(Mesh.Vertices().size());
            xr_vector<SBFace> Pair;
            Pair.reserve(2);
            for (int Index : {Entry.second.front(), *Adjacent})
            {
                const auto& Face = Mesh.Faces()[Index];
                const Fvector2* UV[3];
                for (int K = 0; K < 3; ++K)
                {
                    const auto& Refs = Mesh.References()[Face.pv[K].vmref];
                    const auto Ref = std::find_if(Refs.begin(), Refs.end(), [&](const st_VMapPt& Point)
                    {
                        return Mesh.Maps()[Point.vmap_index].type == vmtUV;
                    });
                    if (Ref == Refs.end())
                        return false;
                    UV[K] = &Mesh.Maps()[Ref->vmap_index].getUV(Ref->index);
                }
                Pair.emplace_back(&Surface, UV);
                auto& Triangle = Pair.back();
                Part.append_face(&Triangle);
                for (int K = 0; K < 3; ++K)
                {
                    const int Vertex = Face.pv[K].pindex;
                    Triangle.vert_id[K] = Vertex;
                    Triangle.o[K] = Mesh.Vertices()[Vertex];
                    Adjacency[Vertex].push_back(&Triangle);
                }
                for (auto& Normal : Triangle.n)
                    Normal.mknormal(Triangle.o[0], Triangle.o[1], Triangle.o[2]);
            }
            Fbox Bounds;
            Bounds.invalidate();
            for (const auto& Triangle : Pair)
                for (const auto& Vertex : Triangle.o)
                    Bounds.modify(Vertex);
            GCPacked Collector(Bounds);
            for (int Pass = 0; Pass != 2; ++Pass)
            {
                for (const auto& Triangle : Pair)
                    Collector.add_face(Triangle.o[0], Triangle.o[1], Triangle.o[2], 0);
                if (Collector.getVS() != 4 || Collector.getFS() != 2)
                    return false;
                Collector.clear();
                if (Collector.getVS() || Collector.getFS())
                    return false;
            }
            CMemoryWriter Data;
            if (!Part.prepare(Adjacency, 2) || !Part.Valid() || !Part.Export(Data, 1))
                return false;
            IReader File(Data.pointer(), Data.size());
            if (File.find_chunk(OGF_HEADER) != sizeof(ogf_header) || File.r_u8() != xrOGF_FormatVersion ||
                File.r_u8() != MT_SKELETON_RIGID || !File.find_chunk(OGF_S_BONE_NAMES) ||
                File.r_u32() != 1 || !File.find_chunk(OGF_S_IKDATA))
                return false;
            const auto ChildSize = File.find_chunk(OGF_CHILDREN);
            if (!ChildSize)
                return false;
            IReader Children(File.pointer(), ChildSize);
            const auto Size = Children.find_chunk(0);
            if (!Size)
                return false;
            IReader Child(Children.pointer(), Size);
            const auto VertexBytes = Child.find_chunk(OGF_VERTICES);
            if (VertexBytes < 8 || Child.r_u32() != (xrGameManager::GetGame() == EGame::SHOC ? OGF_VERTEXFORMAT_FVF_1L : 1))
                return false;
            const u32 Count = Child.r_u32();
            if (Count < 4 || VertexBytes != 8 + Count * 60)
                return false;
            for (u32 Index = 0; Index < Count; ++Index)
            {
                for (u32 Value = 0; Value < 14; ++Value)
                    if (!_valid(Child.r_float()))
                        return false;
                if (Child.r_u32() != 0)
                    return false;
            }
            const auto IndexBytes = Child.find_chunk(OGF_INDICES);
            if (IndexBytes < 4)
                return false;
            const u32 Indices = Child.r_u32();
            if (Indices != (Surface.Flags.is(CSurface::sf2Sided) ? 12 : 6) || IndexBytes != 4 + Indices * 2)
                return false;
            for (u32 Index = 0; Index < Indices; ++Index)
                if (Child.r_u16() >= Count)
                    return false;
            printf("OGF map_test %s: %u vertices, %u indices, one bone, IK and finite attributes PASS\n",
                *Item.Name, Count, Indices);
            return true;
        }
    }
    return false;
}

static bool CheckBuildProject(const EScene& Scene)
{
    const auto& Options = Scene.m_LevelOp;
    SceneBuilder Project;
    Project.BuildHemiLights(Options.m_LightHemiQuality, LCONTROL_HEMI);
    if (Project.l_light_static.empty() ||
        !Project.BuildSun(Options.m_LightSunQuality, Options.m_LightSunDispersion, Scene.Lights.SunDirection) ||
        Project.l_light_dynamic.size() != 1 || Project.l_light_control.size() != 2)
        return false;

    Fvector Sun;
    Sun.setHP(Scene.Lights.SunDirection.y, Scene.Lights.SunDirection.x);
    if (!Project.l_light_dynamic.front().data.direction.similar(Sun))
        return false;
    const auto& Params = Options.m_BuildParams;
    for (const bool SoC : {true, false})
    {
        CMemoryWriter Output;
        Project.WriteBuild(Output, Params, SoC);
        IReader Input(Output.pointer(), Output.size());
        u32 Seen = 0;
        while (!Input.eof())
        {
            if (Input.elapsed() < 8)
                return false;
            const u32 ID = Input.r_u32();
            const u32 Size = Input.r_u32();
            if (Size > Input.elapsed() || ID > EB_SmoothGroups || (Seen & (1u << ID)))
                return false;
            Seen |= 1u << ID;
            if (ID == EB_Version && (Size != 4 || Input.r_u32() != (SoC ? 17u : 18u)))
                return false;
            if (ID == EB_Version)
                continue;
            if (ID == EB_Parameters && (Size != sizeof(Params) || memcmp(Input.pointer(), &Params, Size)))
                return false;
            if (ID == EB_Light_static && (Size != sizeof(b_light_static) * Project.l_light_static.size() ||
                memcmp(Input.pointer(), Project.l_light_static.data(), Size)))
                return false;
            if (ID == EB_Light_dynamic && (Size != sizeof(b_light_dynamic) ||
                memcmp(Input.pointer(), Project.l_light_dynamic.data(), Size)))
                return false;
            Input.advance(Size);
        }
        if (Seen != (1u << (SoC ? EB_SmoothGroups : EB_SmoothGroups + 1)) - 1)
            return false;
    }
    printf("build.prj map_test: v17/v18, chunks, params, %zu static lights and sun direction PASS\n",
        Project.l_light_static.size());
    return true;
}

static bool CheckProjectSpawn()
{
    string_path Directory;
    FS.update_path(Directory, "$sdk_library$", "spawns\\");
    FS.rescan_path(Directory, FALSE);
    IReader* Spawn = FS.r_open("$sdk_library$", "spawns\\all.spawn");
    if (!Spawn)
        return false;
    const bool Valid = CheckEmbeddedSpawn(*Spawn);
    FS.r_close(Spawn);
    printf("Validate project all.spawn with embedded graph and level cross tables: %s\n", Valid ? "PASS" : "FAIL");
    return Valid;
}

static bool CheckSoCGraphFiles(CMemoryWriter& Packed, u32 GraphSize, const CGameGraphEditor& Game)
{
    string_path Folder;
    xr_sprintf(Folder, "%ssdk_graph_%lu", Core.ApplicationPath, GetCurrentProcessId());
    if (!CreateDirectoryA(Folder, nullptr))
        return false;
    const auto Root = xr_string(Folder) + "\\";
    const auto Levels = Root + "levels";
    const auto Level = Levels + "\\" + *Game.header().levels().begin()->second.name();
    const auto GraphPath = Root + "game.graph";
    const auto TablePath = Level + "\\level.gct";
    bool Valid = CreateDirectoryA(Levels.c_str(), nullptr) && CreateDirectoryA(Level.c_str(), nullptr);
    Valid = Valid && !MountSDKPlayGraph(Root.c_str());
    CLevelSave Files;
    IReader Input(Packed.pointer(), Packed.size());
    Valid = Valid && StageSoCGameGraph(Input, Game.header().guid(), Root, Files) && Files.Commit();
    auto Matches = [](const xr_string& Path, const void* Data, u32 Size)
    {
        std::ifstream File(Path.c_str(), std::ios::binary | std::ios::ate);
        if (File.tellg() != Size)
            return false;
        xr_vector<u8> Actual(Size);
        File.seekg(0);
        return File.read(reinterpret_cast<char*>(Actual.data()), Size) && !memcmp(Data, Actual.data(), Size);
    };
    CMemoryWriter Table;
    const auto& Cross = Game.cross_table();
    Table.open_chunk(CROSS_TABLE_CHUNK_VERSION);
    Table.w(&Cross.header(), sizeof(Cross.header()));
    Table.close_chunk();
    Table.open_chunk(CROSS_TABLE_CHUNK_DATA);
    for (u32 I = 0; I < Cross.header().level_vertex_count(); ++I)
        Table.w(&Cross.vertex(I), sizeof(Cross.vertex(I)));
    Table.close_chunk();
    Valid = Valid && Matches(GraphPath, Packed.pointer(), GraphSize) && Matches(TablePath, Table.pointer(), Table.size());
    Valid = Valid && MountSDKPlayGraph(Root.c_str());
    IReader* Mounted = Valid ? FS.r_open(SDKGameGraphAlias(), "game.graph") : nullptr;
    Valid = Valid && Mounted && Mounted->length() == GraphSize && !memcmp(Mounted->pointer(), Packed.pointer(), GraphSize);
    if (Mounted)
        FS.r_close(Mounted);
    xrGUID Different = Game.header().guid();
    Different.g[0] ^= 1;
    CLevelSave Rejected;
    IReader ShortHeader(Packed.pointer(), 29);
    IReader ShortTable(Packed.pointer(), Packed.size() - 1);
    Valid = Valid && !StageSoCGameGraph(Input, Different, Root, Rejected) &&
        !StageSoCGameGraph(ShortHeader, Game.header().guid(), Root, Rejected) &&
        !StageSoCGameGraph(ShortTable, Game.header().guid(), Root, Rejected);
    DeleteFileA(TablePath.c_str());
    DeleteFileA(GraphPath.c_str());
    RemoveDirectoryA(Level.c_str());
    RemoveDirectoryA(Levels.c_str());
    return RemoveDirectoryA(Folder) && Valid;
}

static bool CheckGameGraph(CLevelGraphEditor& Level, const EScene& Scene)
{
    if (!CheckProjectSpawn())
        return false;
    xr_vector<SGraphPoint> Points;
    for (const auto& Spawn : Scene.Spawns.Items())
    {
        if (!Spawn.Section.size() || stricmp(*Spawn.Section, "graph_point"))
            continue;
        SGraphPoint Point = {};
        Point.Name = Spawn.Name;
        Point.Position = Spawn.Position;
        unsigned Count = 0;
        for (const auto& Section : Spawn.Sections)
            if (Section.Suffix == "_spawndata")
                for (const auto& Field : Section.Fields)
                {
                    if (!Field.first.size() || !Field.second.size())
                        continue;
                    const int Index = atoi(*Field.first) - 21;
                    if (Index >= 0 && Index < 4)
                    {
                        Point.Locations[Index] = u8(atoi(*Field.second));
                        ++Count;
                    }
                }
        if (Count != 4)
            return false;
        Points.push_back(Point);
    }
    if (Points.size() != 11)
        return false;
    for (bool SoC : { false, true })
    {
        CGameGraphEditor Game;
        if (!Game.build(Level, Points, Scene.m_LevelOp.m_FNLevelPath, SoC))
            return false;
        const auto& Cross = Game.cross_table();
        const auto& Header = Game.header();
        if (Header.version() != (SoC ? 8 : 10) || Header.vertex_count() != Points.size() ||
            !Header.edge_count() || Cross.header().game_vertex_count() != Points.size() ||
            Cross.header().level_vertex_count() != Level.header().vertex_count() ||
            Cross.header().level_guid() != Level.header().guid() || Cross.header().game_guid() != Header.guid())
            return false;
        for (u32 I = 0; I < Level.header().vertex_count(); ++I)
        {
            const auto& Cell = Cross.vertex(I);
            if (Cell.game_vertex_id() >= Points.size() || !_valid(Cell.distance()) || Cell.distance() < 0)
                return false;
        }
        for (u32 I = 0; I < Points.size(); ++I)
        {
            const auto Vertex = Game.vertex(I);
            if (Vertex->level_vertex_id() >= Level.header().vertex_count() ||
                Cross.vertex(Vertex->level_vertex_id()).game_vertex_id() != I ||
                Cross.vertex(Vertex->level_vertex_id()).distance() != 0 ||
                memcmp(Vertex->vertex_type(), Points[I].Locations, 4))
                return false;
        }
        CMemoryWriter F, Repeat;
        Game.save(F);
        Game.save(Repeat);
        if (F.size() != Repeat.size() || memcmp(F.pointer(), Repeat.pointer(), F.size()))
            return false;
        IReader File(F.pointer(), F.size());
        GameGraph::CHeader Saved;
        Saved.load(&File);
        if (Saved.guid() != Header.guid() || Saved.level_count() != 1 ||
            Saved.vertex_count() != Header.vertex_count() || Saved.edge_count() != Header.edge_count() ||
            Saved.death_point_count() != Header.death_point_count() || Header.death_point_count() != 180)
            return false;
        u32 Edges = 0;
        std::vector<u32> Owners;
        for (u32 I = 0; I < Points.size(); ++I)
        {
            GameGraph::CVertex V;
            File.r(&V, sizeof(V));
            if (V.edge_offset() != Points.size() * sizeof(V) + Edges * sizeof(GameGraph::CEdge))
                return false;
            if (V.death_point_offset() != Points.size() * sizeof(V) + Header.edge_count() * sizeof(GameGraph::CEdge)
                + Owners.size() * sizeof(IGameGraph::CLevelPoint))
                return false;
            Owners.insert(Owners.end(), V.death_point_count(), I);
            Edges += V.edge_count();
        }
        if (Edges != Header.edge_count())
            return false;
        for (u32 I = 0; I < Edges; ++I)
        {
            GameGraph::CEdge E;
            File.r(&E, sizeof(E));
            if (E.vertex_id() >= Points.size() || !_valid(E.distance()) || E.distance() <= 0)
                return false;
        }
        if (Owners.size() != Saved.death_point_count())
            return false;
        std::vector<bool> Used(Level.header().vertex_count(), false);
        for (u32 Owner : Owners)
        {
            IGameGraph::CLevelPoint Entry;
            File.r(&Entry, sizeof(Entry));
            const auto Node = Entry.level_vertex_id();
            if (Node >= Used.size() || Used[Node] || Cross.vertex(Node).game_vertex_id() != Owner ||
                !fsimilar(Cross.vertex(Node).distance(), Entry.distance()) ||
                !Entry.level_point().similar(Level.vertex_position(Node)))
                return false;
            Used[Node] = true;
        }
        const auto Remaining = File.elapsed();
        if (SoC)
        {
            if (!CheckSoCGraphFiles(F, File.tell(), Game))
                return false;
            printf("SoC map_test: standalone game.graph and chunked level.gct match editor graph PASS\n");
        }
        else
        {
            IReader Modern(F.pointer(), F.size());
            CLevelSave Files;
            if (StageSoCGameGraph(Modern, Header.guid(), "", Files))
                return false;
        }
        if (File.r_u32() != Remaining || Remaining != sizeof(u32) + sizeof(IGameLevelCrossTable::CHeader)
            + Level.header().vertex_count() * sizeof(IGameLevelCrossTable::CCell))
            return false;
        printf("game.graph map_test: version %u, %u points, %u edges, 180 death points, cross table and repeat save PASS\n",
            Header.version(), Header.vertex_count(), Header.edge_count());
    }
    return true;
}

static bool CheckLevelGraph(const EScene& Scene)
{
    const auto& Source = Scene.AIMap;
    const auto& Items = Source.Items();
    if (Items.size() != 1840)
        return false;
    std::vector<SAINode> Storage(Items.size());
    AINodeVec Nodes;
    for (u32 I = 0; I < Items.size(); ++I)
    {
        auto& Node = Storage[I];
        Node.idx = I;
        Node.Pos = Source.UnpackPosition(I);
        pvDecompress(Node.Plane.n, Items[I].Plane);
        for (u8 L = 0; L < 4; ++L)
        {
            const u32 Link = Items[I].n[L];
            if (Link != SPackedAINode::InvalidNode && Link >= Items.size())
                return false;
            Node.n[L] = Link == SPackedAINode::InvalidNode ? nullptr : &Storage[Link];
        }
        Nodes.push_back(&Node);
    }
    CLevelGraphEditor Graph;
    if (!Graph.build(Nodes, Source.PatchSize()) || Graph.header().count != Items.size())
        return false;
    const auto& Sorted = Graph.vertices();
    const auto& Order = Graph.renumbering();
    u32 Links = 0;
    for (u32 I = 0; I < Items.size(); ++I)
    {
        if (I && Sorted[I - 1].p.xz() > Sorted[I].p.xz())
            return false;
        const auto& Vertex = Sorted[Order[I]];
        for (u8 L = 0; L < 4; ++L)
        {
            const auto Next = Nodes[I]->n[L];
            if (Vertex.link(L) != (Next ? Order[Next->idx] : 0x7fffff))
                return false;
            Links += Next != nullptr;
        }
    }
    for (bool SoC : {false, true})
    {
        CMemoryWriter Data;
        if (!Graph.save(Data, SoC) || Data.size() != sizeof(hdrNODES) + Items.size() * (SoC ? 21 : 23))
            return false;
        IReader File(Data.pointer(), Data.size());
        hdrNODES Header;
        File.r(&Header, sizeof(Header));
        if (Header.version != (SoC ? 8 : 10) || Header.count != Items.size() ||
            Header.guid != Graph.header().guid() || Header.size != Source.PatchSize())
            return false;
        for (const auto& Expected : Sorted)
        {
            NodeCompressed Vertex = {};
            File.r(Vertex.data, sizeof(Vertex.data));
            File.r(&Vertex.high, sizeof(Vertex.high));
            if (!SoC)
                File.r(&Vertex.low, sizeof(Vertex.low));
            Vertex.plane = File.r_u16();
            File.r(&Vertex.p, sizeof(Vertex.p));
            if (memcmp(Vertex.data, Expected.data, sizeof(Vertex.data)) ||
                Vertex.p.xz() != Expected.p.xz() || Vertex.p.y() != Expected.p.y() ||
                Vertex.plane != Expected.plane() || (Vertex.data[11] >> 4) != 15)
                return false;
        }
        if (!File.eof())
            return false;
    }
    if (!CheckGameGraph(Graph, Scene))
        return false;
    SAINode Foreign;
    Nodes[0]->n[0] = &Foreign;
    if (Graph.build(Nodes, Source.PatchSize()) || !Graph.empty())
        return false;
    printf("level.ai map_test: %u sorted nodes, %u links, v8/v10 and rejected foreign link PASS\n",
        unsigned(Items.size()), Links);
    return true;
}

bool PoseEditorActor(CEditableObject& Actor, float Time);

#include "EditorCapture.h"

static bool CheckActorRender(ID3D11Device* Device, ID3D11DeviceContext* Context)
{
    using Microsoft::WRL::ComPtr;
    xrGameMaterialLibraryEditors Materials;
    CEditableObject Actor(Materials);
    string_path Path;
    if (!FS.exist(Path, "$objects$", "dynamics\\user\\user_shaderball_dinamic__normals.object") || !Actor.Load(Path))
        return false;
    TUI::RenderTargets Target;
    _vector2<u32> Size;
    Size.set(800, 800);
    if (!Target.ResizeRenderTarget(Device, Size, 1.f))
        return false;

    Fvector Center, Eye, Up;
    float Radius;
    Actor.GetBox().getsphere(Center, Radius);
    Eye.mad(Center, Fvector().set(.48f, .43f, -2.34f), Radius);
    Fmatrix View, Projection, Full, World;
    World.identity();
    View.build_camera(Eye, Center, Up.set(0.f, 1.f, 0.f));
    Projection.build_projection(deg2rad(56.f), 1.f, Radius * .01f, Radius * 6.f);
    Full.mul(Projection, View);
    ComPtr<ID3D11Resource> Resource;
    Target.RT->GetResource(&Resource);
    ComPtr<ID3D11Texture2D> Image, Staging;
    if (FAILED(Resource.As(&Image)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Image->GetDesc(&Desc);
    Desc.BindFlags = 0;
    Desc.Usage = D3D11_USAGE_STAGING;
    Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Staging)))
        return false;
    CEditorRenderDevice Graphics;
    xr_vector<u32> Original(Size.x * Size.y);
    u32 Changed = 0;
    for (int Pass = 0; Pass < 3; ++Pass)
    {
        const float Clear[] = { 1.f/3.f, 1.f/3.f, 1.f/3.f, 1.f };
        Context->ClearRenderTargetView(Target.RT.Get(), Clear);
        Context->ClearDepthStencilView(Target.ZB.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
        if (!PoseEditorActor(Actor, Pass == 1 ? 1.f : 0.f) ||
            !Graphics.Begin(Target.RT.Get(), Target.ZB.Get(), Full, CEditorRenderDevice::Solid, false, true))
            return false;
        const bool Result = Actor.Render(Graphics, World, nullptr, true);
        Graphics.End();
        if (!Result || !Graphics.DrawCount())
            return false;
        Context->CopyResource(Staging.Get(), Image.Get());
        D3D11_MAPPED_SUBRESOURCE Data;
        if (FAILED(Context->Map(Staging.Get(), 0, D3D11_MAP_READ, 0, &Data)))
            return false;
        u32 Visible = 0, Diff = 0;
        for (u32 Y = 0; Y < Size.y; ++Y)
        {
            auto Row = reinterpret_cast<const u32*>(static_cast<const u8*>(Data.pData) + Y * Data.RowPitch);
            for (u32 X = 0; X < Size.x; ++X)
            {
                auto& Color = Original[Y * Size.x + X];
                if (!Pass)
                    Color = Row[X];
                Visible += (Row[X] & 0xffffff) != 0x555555;
                Diff += Row[X] != Color;
            }
        }
        Context->Unmap(Staging.Get(), 0);
        if (Pass == 1)
            Changed = Diff;
        if (Visible < 1000 || (Pass == 2 && Diff))
            return false;
        if (Pass < 2)
        {
            string_path Capture;
            const DWORD Length = GetEnvironmentVariableA(Pass ? "AXR_SDK_CAPTURE_POSE" : "AXR_SDK_CAPTURE_BIND", Capture, sizeof(Capture));
            if (Length && (Length >= sizeof(Capture) || !SaveEditorCapture(Device, Context, Target, Capture)))
                return false;
        }
    }
    printf("DX11 actor: %u changed pixels after posing child bone, exact bind pose restored\n", Changed);
    return Changed > 500;
}

static bool CheckSceneRender(ID3D11Device* Device, ID3D11DeviceContext* Context)
{
    using Microsoft::WRL::ComPtr;
    xrGameMaterialLibraryEditors Materials;
    EScene Scene(Materials);
    SDKSourceReport Report;
    string_path Path;
    if (!FS.exist(Path, "$maps$", "map_test.level") || !Scene.Load(Path, Report))
        return false;
    if (!CheckStaticCollision(Scene) || !CheckLevelGraph(Scene))
        return false;
    Fbox Bounds;
    Bounds.invalidate();
    for (const auto& Instance : Scene.Placements())
    {
        if (!Instance.Model)
            return false;
        for (const auto& Mesh : Instance.Model->Meshes())
        {
            Fbox World;
            World.xform(Mesh.Box(), Instance.Transform());
            Bounds.merge(World);
        }
    }
    Fvector Center, Eye, Up;
    float Radius;
    Bounds.getsphere(Center, Radius);
    Eye.mad(Center, Fvector().set(0.65f, 1.42f, -1.30f), Radius);
    Fmatrix View, Projection, Full;
    View.build_camera(Eye, Center, Up.set(0.f, 1.f, 0.f));
    Projection.build_projection(deg2rad(55.f), 0.625f, 0.1f, Radius * 5.f);
    Full.mul(Projection, View);

    TUI::RenderTargets Target;
    _vector2<u32> Size;
    Size.set(1280, 800);
    if (!Target.ResizeRenderTarget(Device, Size, 1.f))
        return false;
    // Use a second real target on the same device to catch a leaked editor binding.
    TUI::RenderTargets Previous;
    _vector2<u32> PreviousSize;
    PreviousSize.set(320, 240);
    if (!Previous.ResizeRenderTarget(Device, PreviousSize, 1.f))
        return false;
    const D3D11_VIEWPORT PreviousArea = { 3.f, 4.f, 314.f, 232.f, 0.1f, 0.75f };
    const D3D11_RECT PreviousRect = { 5, 7, 310, 231 };
    Context->OMSetRenderTargets(1, Previous.RT.GetAddressOf(), Previous.ZB.Get());
    Context->RSSetViewports(1, &PreviousArea);
    Context->RSSetScissorRects(1, &PreviousRect);
    CEditorRenderDevice Graphics;
    xr_set<xr_string> MaterialsUsed;
    for (const auto& Object : Scene.Placements())
        for (const auto& Surface : Object.Overrides.empty() ? Object.Model->Surfaces() : Object.Overrides)
            if (Surface.Texture.size())
                MaterialsUsed.insert(*Surface.Texture);
    if (MaterialsUsed.find("user\\user_smallballs") == MaterialsUsed.end() ||
        MaterialsUsed.count("_pbr\\metall\\_pbr_metal_kent") || MaterialsUsed.count("_pbr\\metall\\_pbr_metal_kub"))
        return false;
    for (const auto& Name : MaterialsUsed)
    {
        const xr_string Path = Name + ".dds";
        if (FS.exist("$sdk_game_textures$", Path.c_str()) ||
            (FS.path_exist("$game_textures$") && FS.exist("$game_textures$", Path.c_str())))
            continue;
        printf("map_test missing surface: %s\n", Name.c_str());
        return false;
    }
    if (Scene.Lights.Items().size() != 2)
        return false;
    SEditorLighting Lights = {};
    Fvector Sun;
    Sun.setHP(Scene.Lights.SunDirection.y, Scene.Lights.SunDirection.x);
    Lights.SunDirection.set(Sun.x, Sun.y, Sun.z, 0);
    Lights.SunColor.set(1.f, 1.f, 1.f, 0.f);
    u64 SunEnergy = 0, LitEnergy = 0;
    xr_vector<u8> LitPixels(Size.x * Size.y * 4);
    for (int Pass = 0; Pass < 9; ++Pass)
    {
        const bool Textured = Pass >= 2 && Pass != 5;
        if (Pass == 6)
            Graphics.SetFog(color_rgba(142, 161, 176, 255), 1.3f * Radius, 2.9f * Radius);
        if (Pass >= 7)
            Graphics.SetFog(0, 0, 0, Pass == 8);
        if (Pass == 3)
            Graphics.SetLighting(&Lights);
        if (Pass == 4)
            for (const auto& Source : Scene.Lights.Items())
            {
                Fvector Direction;
                Direction.setHP(Source.Rotation.y, Source.Rotation.x);
                Lights.Local.emplace_back().Set(Source.Position, Source.m_Range, Direction,
                    Source.m_Type == 2 ? Source.m_Cone : 0.f, Source.m_Color, Source.m_Brightness,
                    Source.m_Attenuation0, Source.m_Attenuation1, Source.m_Attenuation2);
            }
        const auto Mode = Pass == 0 ? CEditorRenderDevice::Wireframe : CEditorRenderDevice::Solid;
        const float Clear[] = { 1.f/3.f, 1.f/3.f, 1.f/3.f, 1.f };
        Context->ClearRenderTargetView(Target.RT.Get(), Clear);
        Context->ClearDepthStencilView(Target.ZB.Get(), D3D11_CLEAR_DEPTH, 1.f, 0);
        if (!Graphics.Begin(Target.RT.Get(), Target.ZB.Get(), Full, Mode, Textured, true))
            return false;
        if (Pass == 5)
        {
            Fcolor Color;
            Graphics.SetOverlay(Color.set(1, 0, 1, 1));
        }
        if (!Scene.Render(Graphics) || !Graphics.End() || !Graphics.DrawCount())
            return false;
        ComPtr<ID3D11RenderTargetView> Bound;
        ComPtr<ID3D11DepthStencilView> BoundDepth;
        Context->OMGetRenderTargets(1, &Bound, &BoundDepth);
        UINT Areas = 1, Rects = 1;
        D3D11_VIEWPORT Area = {};
        D3D11_RECT Rect = {};
        Context->RSGetViewports(&Areas, &Area);
        Context->RSGetScissorRects(&Rects, &Rect);
        if (Bound.Get() != Previous.RT.Get() || BoundDepth.Get() != Previous.ZB.Get() ||
            Areas != 1 || Rects != 1 || memcmp(&Area, &PreviousArea, sizeof(Area)) ||
            memcmp(&Rect, &PreviousRect, sizeof(Rect)))
            return false;
        ComPtr<ID3D11Resource> Resource;
        Target.RT->GetResource(&Resource);
        ComPtr<ID3D11Texture2D> Image, Staging;
        if (FAILED(Resource.As(&Image)))
            return false;
        D3D11_TEXTURE2D_DESC Desc;
        Image->GetDesc(&Desc);
        Desc.BindFlags = 0;
        Desc.Usage = D3D11_USAGE_STAGING;
        Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Staging)))
            return false;
        Context->CopyResource(Staging.Get(), Image.Get());
        D3D11_MAPPED_SUBRESOURCE Data;
        if (FAILED(Context->Map(Staging.Get(), 0, D3D11_MAP_READ, 0, &Data)))
            return false;
        bool Changed = false;
        UINT Magenta = 0;
        u64 Energy = 0;
        UINT Visible = 0;
        for (UINT Y = 0; Y < Size.y; ++Y)
        {
            const auto Row = static_cast<const u8*>(Data.pData) + Y * Data.RowPitch;
            auto LitRow = LitPixels.data() + Y * Size.x * 4;
            if (Pass == 4)
                memcpy(LitRow, Row, Size.x * 4);
            if (Pass >= 6 && memcmp(LitRow, Row, Size.x * 4))
                Changed = true;
            for (UINT X = 0; X < Size.x; ++X)
            {
                if (Row[X * 4] != 85)
                    ++Visible;
                if (Row[X * 4] == 255 && Row[X * 4 + 1] == 0 && Row[X * 4 + 2] == 255)
                    ++Magenta;
                Energy += Row[X * 4] + Row[X * 4 + 1] + Row[X * 4 + 2];
            }
        }
        Context->Unmap(Staging.Get(), 0);
        if (Pass == 3)
            SunEnergy = Energy;
        if (Pass == 4)
        {
            xr_vector<u32> Thumbnail;
            u32 Width = 0, Height = 0;
            if (!Target.ReadPixels(Thumbnail, Width, Height) || Width != Size.x || Height != Size.y)
                return false;
            u64 Total = 0;
            for (auto Pixel : Thumbnail)
                Total += color_get_R(Pixel) + color_get_G(Pixel) + color_get_B(Pixel);
            if (Total != Energy)
                return false;
            printf("DX11 thumbnail: render target RGB preserved PASS\n");
        }
        if (Pass == 4)
        {
            LitEnergy = Energy;
            if (Energy <= SunEnergy)
                return false;
            printf("DX11: two map_test local lights, RGB sum increase %llu PASS\n", Energy - SunEnergy);
        }
        if (Pass >= 5)
            printf("DX11 pass %d: RGB=%llu, lit=%llu, pixels=%u, overlay=%u, radius=%.2f\n", Pass, Energy, LitEnergy, Visible, Magenta, Radius);
        if (Pass >= 6 && Changed != (Pass != 7))
            return false;
        printf("DX11 map_test %s: %u draws, %u pixels\n", Pass == 8 ? "flat" : Pass == 6 ? "fog" : Pass == 7 ? "fog off" : Pass == 5 ? "sector overlay" : Pass == 4 ? "lit" : Pass == 3 ? "sun" : Textured ? "textures" : Mode == CEditorRenderDevice::Solid ? "solid" : "wire", Graphics.DrawCount(), Visible);
        if (Textured)
        {
            printf("DX11 map_test: %u surfaces missing DDS, omitted from texture mode\n", Graphics.MissingSurfaces());
            if (Graphics.MissingSurfaces() != 0)
                return false;
        }
        if (Graphics.DrawCount() + Graphics.MissingSurfaces() != 28 || Visible < 1000)
            return false;
        if (Pass == 5 && Magenta != Visible)
            return false;
        if (Pass == 2 || Pass == 4 || Pass == 6)
        {
            string_path Capture;
            const DWORD Length = GetEnvironmentVariableA(Pass == 2 ? "AXR_SDK_CAPTURE" : Pass == 6 ? "AXR_SDK_CAPTURE_FOG" : "AXR_SDK_CAPTURE_LIT", Capture, sizeof(Capture));
            if (Length && (Length >= sizeof(Capture) || !SaveEditorCapture(Device, Context, Target, Capture)))
                return false;
        }
    }
    Context->OMSetRenderTargets(0, nullptr, nullptr);
    Context->RSSetViewports(0, nullptr);
    Context->RSSetScissorRects(0, nullptr);
    printf("DX11 mesh pass restored color, depth, viewport and scissor PASS\n");
    return true;
}

static bool CheckLevelSave(const SLevelDocument& Header, st_LevelOptions& Options)
{
    string_path Folder;
    xr_sprintf(Folder, "%ssdk_save_%lu", Core.ApplicationPath, GetCurrentProcessId());
    if (!CreateDirectoryA(Folder, nullptr))
        return false;
    const auto Level = xr_string(Folder) + "\\map_test.level";
    const auto Part = xr_string(Folder) + "\\detail_object.part";
    const auto NewPart = xr_string(Folder) + "\\light.part";
    CLevelSave Save;
    Header.Save(Save.Add(Level), Options);
    string_path Original;
    if (!FS.exist(Original, "$maps$", "map_test\\detail_object.part"))
    {
        RemoveDirectoryA(Folder);
        return false;
    }
    auto File = FS.r_open(Original);
    if (!File)
    {
        RemoveDirectoryA(Folder);
        return false;
    }
    Save.Add(Part).w(File->pointer(), File->length());
    FS.r_close(File);
    bool Valid = Save.Commit();
    HANDLE Lock = CreateFileA(Part.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (Lock != INVALID_HANDLE_VALUE)
    {
        Save.Add(Level).w_u32(1);
        Save.Add(NewPart).w_u32(2);
        Save.Add(Part).w_u32(3);
        Valid = !Save.Commit() && Valid && GetFileAttributesA(NewPart.c_str()) == INVALID_FILE_ATTRIBUTES;
        CloseHandle(Lock);
    }
    else
        Valid = false;
    CMemoryWriter Expected;
    Header.Save(Expected, Options);
    HANDLE Map = CreateFileA(Level.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (Map != INVALID_HANDLE_VALUE)
    {
        xr_vector<u8> Saved(Expected.size());
        DWORD Count = 0;
        Valid = Valid && GetFileSize(Map, nullptr) == Expected.size() &&
            ReadFile(Map, Saved.data(), Expected.size(), &Count, nullptr) && Count == Expected.size() &&
            !memcmp(Saved.data(), Expected.pointer(), Expected.size());
        CloseHandle(Map);
    }
    else
        Valid = false;
    DeleteFileA(NewPart.c_str());
    DeleteFileA(Level.c_str());
    DeleteFileA(Part.c_str());
    return RemoveDirectoryA(Folder) && Valid;
}

static bool CheckInspectorTargets(ID3D11Device* Device, ID3D11DeviceContext* Context, EObjectThumbnail& Object)
{
    using Microsoft::WRL::ComPtr;
    // Exercise the actual Level Editor DDS files, including compressed icons.
    const char* Icons[] = {
        "ed\\bar\\menu",
        "ed\\bar\\select",
        "ed\\bar\\add",
        "ed\\bar\\move",
        "ed\\bar\\scale",
        "ed\\bar\\rotate",
        "ed\\bar\\gsnap",
        "ed\\bar\\osnap",
        "ed\\bar\\movetosnap",
        "ed\\bar\\nsnap",
        "ed\\bar\\vsnap",
        "ed\\bar\\asnap",
        "ed\\bar\\msnap",
        "ed\\bar\\zoom",
        "ed\\bar\\zoomsel",
        "ed\\bar\\AxisMove",
        "ed\\bar\\AxisX",
        "ed\\bar\\AxisY",
        "ed\\bar\\AxisZ",
        "ed\\bar\\AxisZX",
        "ed\\bar\\grid",
        "ed\\bar\\scale_grid",
        "ed\\bar\\angle",
        "ed\\bar\\pivot",
        "ed\\bar\\cslocal",
        "ed\\bar\\nuscale",
        "ed\\bar\\EdgedFaces",
        "ed\\bar\\ViewFront",
        "ed\\bar\\ViewB",
        "ed\\bar\\ViewLeft",
        "ed\\bar\\ViewRight",
        "ed\\bar\\ViewTop",
        "ed\\bar\\ViewReset",
        "ed\\bar\\PlaneMove",
        "ed\\bar\\ArcBall",
        "ed\\bar\\FreeFly"
    };
    for (LPCSTR Name : Icons)
    {
        EditorTexture Image = LoadEditorTexture(Device, Name);
        if (!Image)
        {
            printf("DX11 toolbar: missing DDS view for %s\n", Name);
            return false;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC Desc;
        Image->GetDesc(&Desc);
        if (Desc.ViewDimension != D3D11_SRV_DIMENSION_TEXTURE2D)
            return false;
    }
    printf("DX11 Level Editor toolbar: %zu DDS views PASS\n", _countof(Icons));
    TUI::RenderTargets Targets;
    _vector2<u32> Size;
    Size.set(1280, 800);
    if (!Targets.ResizeRenderTarget(Device, Size, 0.5f) || Targets.RenderSize.x != 640 || Targets.RenderSize.y != 400)
        return false;
    const auto First = Targets.RTView;
    CUI_Camera Camera;
    const ImVec2 Canvas(1280.f, 800.f);
    Fvector Origin, HalfRay, FullRay;
    Camera.MouseRayFromPoint(Origin, HalfRay, Targets.MousePosition(ImVec2(960, 200), Canvas), Targets.RenderSize);
    if (!Targets.ResizeRenderTarget(Device, Size, 0.5f) || First != Targets.RTView ||
        Targets.ResizeRenderTarget(Device, Size, 0.f) || First != Targets.RTView ||
        !Targets.ResizeRenderTarget(Device, Size, 1.f) || First == Targets.RTView)
        return false;

    Camera.MouseRayFromPoint(Origin, FullRay, Targets.MousePosition(ImVec2(960, 200), Canvas), Targets.RenderSize);
    if (!FullRay.similar(HalfRay) || FullRay.x <= 0.f || FullRay.y <= 0.f)
        return false;
    Camera.MouseRayFromPoint(Origin, FullRay, Targets.MousePosition(ImVec2(640, 400), Canvas), Targets.RenderSize);
    if (!FullRay.similar(Camera.GetTransform().k))
        return false;
    printf("DX11 camera: picking at 640x400 and 1280x800 PASS\n");

    xrGameMaterialLibraryEditors Materials;
    EScene Scene(Materials);
    SDKSourceReport Report;
    string_path Map;
    if (!FS.exist(Map, "$maps$", "map_test.level") || !Scene.Load(Map, Report) ||
        !Scene.m_LevelOp.m_FNLevelPath.equal("map_test") || !Scene.m_LevelOp.m_LevelPrefix.equal("test") ||
        Scene.m_LevelOp.m_BuildParams.m_quality != ebqDraft || Scene.m_LevelOp.m_mapUsage.m_GameType.get() != eGameIDSingle)
        return false;
    xr_map<shared_str, CLASS_ID> ShaderClasses;
    if (!ReadEditorShaderClasses(ShaderClasses) || !CheckPartExport(Scene) || !CheckBuildProject(Scene))
        return false;
    const auto& Source = Scene.Document;
    if (!Source.HasCamera || Source.Created != 1642452269 || Source.SnapObjects.empty() ||
        Source.Guid[0] != 5730902926000145350ull || Source.Guid[1] != 3846799431945762467ull)
        return false;
    const auto Matches = [&](const SLevelDocument& Other)
    {
        return Other.HasCamera && Other.Position.similar(Source.Position) && Other.HPB.similar(Source.HPB) &&
            Other.Owner == Source.Owner && Other.Created == Source.Created && Other.SnapObjects == Source.SnapObjects &&
            !memcmp(Other.Guid, Source.Guid, sizeof(Source.Guid));
    };
    SLevelDocument RestoredHeader;
    for (bool Legacy : {false, true})
    {
        SLevelDocument Copy = Source;
        Copy.LegacyTime = Legacy;
        CMemoryWriter MapData;
        Copy.Save(MapData, Scene.m_LevelOp);
        IReader Reader(MapData.pointer(), MapData.size());
        if (!RestoredHeader.Read(Reader) || RestoredHeader.LegacyTime != Legacy || !Matches(RestoredHeader))
            return false;
        IReader Broken(MapData.pointer(), MapData.size() - 1);
        if (RestoredHeader.Read(Broken))
            return false;
    }
    {
        CInifile Output(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
        Source.SaveLTX(Output, Scene.m_LevelOp);
        CMemoryWriter MapData;
        Output.save_as(MapData);
        IReader Reader(MapData.pointer(), MapData.size());
        CInifile Project(&Reader);
        if (!RestoredHeader.Read(Project) || !Matches(RestoredHeader))
            return false;
    }
    if (!CheckLevelSave(Source, Scene.m_LevelOp))
        return false;
    printf("Map save: locked detail layer preserves main file and discards new layer PASS\n");
    printf("Map header: %zu snap objects, camera, owner, GUID, LTX and 32/64-bit tags PASS\n", Source.SnapObjects.size());
    CMemoryWriter Binary;
    Scene.m_LevelOp.Save(Binary);
    IReader Input(Binary.pointer(), Binary.size());
    st_LevelOptions Saved;
    if (!Saved.Read(Input) || Saved.m_FNLevelPath != Scene.m_LevelOp.m_FNLevelPath ||
        memcmp(&Saved.m_BuildParams, &Scene.m_LevelOp.m_BuildParams, sizeof(b_params)) ||
        Saved.m_mapUsage.m_GameType.get() != Scene.m_LevelOp.m_mapUsage.m_GameType.get())
        return false;

    CLevelToolResources Tools;
    PropItemVec Items, World;
    Object.FillInfo(Items);
    Scene.FillProp("", World, OBJCLASS_SCENEOBJECT);
    Tools.GetProperties()->AssignItems(Items);
    Tools.GetWorldProperties()->AssignItems(World);
    auto* Panel = Tools.GetWorldProperties();
    if (!Panel->FindItem("Scene\\Build options\\Level path") ||
        !Panel->FindItem("Scene\\Build options\\Lighting\\Jitter samples") ||
        !Panel->FindItem("Scene\\Usage\\Game Type") || !Panel->FindItem("Scene\\Build options\\Quality"))
        return false;
    printf("World Properties: map_test, level options binary round trip, build parameters PASS\n");
    if (ImGui::GetCurrentContext())
        return false;

    // Exercise the original two panels without opening a window or writing a user layout.
    ImGui::CreateContext();
    ImGuiIO& IO = ImGui::GetIO();
    IO.IniFilename = nullptr;
    IO.LogFilename = nullptr;
    IO.DisplaySize = ImVec2(float(Size.x), float(Size.y));
    IO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    if (!ImGui_ImplDX11_Init(Device, Context))
    {
        ImGui::DestroyContext();
        return false;
    }
    UILPropertiesFrom Properties(*Tools.GetProperties());
    UIWorldPropertiesFrom WorldProperties(*Tools.GetWorldProperties());
    const float Clear[] = {0, 0, 0, 0};
    Context->OMSetRenderTargets(1, Targets.RT.GetAddressOf(), Targets.ZB.Get());
    Context->ClearRenderTargetView(Targets.RT.Get(), Clear);
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    Properties.Draw();
    WorldProperties.Draw();
    ImGui::Render();
    ImGui_ImplDX11_InvalidateDeviceObjects();
    const bool Restored = ImGui_ImplDX11_CreateDeviceObjects();
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    Properties.Draw();
    WorldProperties.Draw();
    ImGui::Render();
    ImDrawData* Data = ImGui::GetDrawData();
    const int DrawLists = Data->CmdListsCount;
    if (Restored)
        ImGui_ImplDX11_RenderDrawData(Data);
    Context->OMSetRenderTargets(0, nullptr, nullptr);
    ImGui_ImplDX11_Shutdown();
    ImGui::DestroyContext();
    if (!Restored || DrawLists < 2)
        return false;

    ComPtr<ID3D11Resource> Target;
    Targets.RTView->GetResource(&Target);
    ComPtr<ID3D11Texture2D> Image;
    if (FAILED(Target.As(&Image)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Image->GetDesc(&Desc);
    Desc.Usage = D3D11_USAGE_STAGING;
    Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Desc.BindFlags = 0;
    ComPtr<ID3D11Texture2D> Staging;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Staging)))
        return false;
    Context->CopyResource(Staging.Get(), Image.Get());
    D3D11_MAPPED_SUBRESOURCE Read = {};
    if (FAILED(Context->Map(Staging.Get(), 0, D3D11_MAP_READ, 0, &Read)))
        return false;
    u32 Pixels = 0;
    for (u32 Y = 0; Y < Desc.Height; ++Y)
    {
        const auto* Row = reinterpret_cast<const u32*>(static_cast<const u8*>(Read.pData) + Y * Read.RowPitch);
        for (u32 X = 0; X < Desc.Width; ++X)
            Pixels += Row[X] != 0;
    }
    Context->Unmap(Staging.Get(), 0);
    Targets.ReleaseRenderTarget();
    printf("DX11 inspectors: %d draw lists, %u pixels after device object reset\n", DrawLists, Pixels);
    return Pixels && !Targets.RT && !Targets.RTView && !Targets.ZB;
}


static bool CheckMediaHistory(const shared_str& Reference, const shared_str& Inner, const shared_str& Outer)
{
    xrGameMaterialLibraryEditors Materials;
    EScene Scene(Materials);
    SDKSourceReport Report;
    string_path Map;
    if (!Reference.size() || !Inner.size() || !Outer.size() ||
        !FS.exist(Map, "$maps$", "map_test.level") || !Scene.Load(Map, Report))
        return false;
    ESoundSourceData Source;
    Source.m_WAVName = "ambient\\fire1";
    Source.m_Params.volume = 0.25f;
    Source.m_PlayTime.set(0.5f, 1.5f);
    ESoundEnvironmentData Zone;
    Zone.m_EnvInner = Inner;
    Zone.m_EnvOuter = Outer;
    EParticlesObjectData Effect;
    Effect.m_RefName = Reference;
    Effect.m_GameType = 3;
    if (!Scene.Sources.Append("fire_sound", std::move(Source)) ||
        !Scene.Zones.Append("fire_zone", std::move(Zone)) ||
        !Scene.Effects.Append("fire_effect", std::move(Effect)))
        return false;
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() ||
        !Scene.Sources.Items().empty() || !Scene.Zones.Items().empty() || !Scene.Effects.Items().empty() ||
        !Scene.StepHistory(true) || !Scene.IsModified() ||
        Scene.Sources.Items().size() != 1 || Scene.Zones.Items().size() != 1 || Scene.Effects.Items().size() != 1 ||
        Scene.Sources.Items()[0].m_Params.volume != 0.25f || Scene.Sources.Items()[0].m_PlayTime.y != 1.5f ||
        Scene.Zones.Items()[0].m_EnvInner != Inner || Scene.Zones.Items()[0].m_EnvOuter != Outer ||
        Scene.Effects.Items()[0].m_RefName != Reference || Scene.Effects.Items()[0].m_GameType != 3)
        return false;
    printf("Scene media: sound source, environment and particle undo/redo PASS\n");
    return true;
}

static bool CheckObjectChoosers(ID3D11Device* Device)
{
    CSHGameMtlTools Materials(1);
    string_path Path;
    if (!FS.exist(Path, "$sdk_library$", "gamemtl.xr") || !Materials.Load(Path))
        return false;
    for (int Pass = 0; Pass < 2; ++Pass)
    {
        shared_str Effect, Inner, Outer;
        FillChooseEvents(Materials.Materials(), Device);
        bool Valid = true;
        for (auto Mode : { smObject, smGroup, smGameAnim, smGameSMotions, smTexture, smCShader, smEShader,
            smGameMaterial, smPE, smParticles, smSoundEnv, smSoundSource, smLAnim })
        {
            auto Event = UIChooseForm::GetEvents(Mode);
            if (!Event || Event->on_fill.empty())
            {
                Valid = false;
                break;
            }
            ChooseItemVec Items;
            Event->on_fill(Items, nullptr);
            if (Pass == 0)
                printf("Choose %s: %zu\n", *Event->caption, size_t(Items.size()));
            if (Mode == smGroup || Mode == smGameSMotions)
                continue;
            Valid &= !Items.empty();
            if (Mode == smObject)
                Valid &= Items.size() == 33;
            if (Mode == smParticles)
                Valid &= Items.size() == 1271;
            if (Mode == smPE)
            {
                Valid &= Items.size() == 921;
                if (!Items.empty())
                    Effect = Items.front().name;
            }
            if (Mode == smSoundEnv && Items.size() > 1)
            {
                Inner = Items.front().name;
                Outer = Items.back().name;
            }
            if (Mode == smSoundSource)
                Valid &= std::any_of(Items.begin(), Items.end(), [](const SChooseItem& Item)
                    { return !stricmp(*Item.name, "ambient\\fire1"); });
            if (Mode == smLAnim && !Items.empty())
            {
                u32 Packed;
                Valid &= Items.size() == 154 && !Event->on_get_texture.empty() &&
                    SampleLightAnimation(*Items.front().name, 0.f, Packed) &&
                    !SampleLightAnimation("", 0.f, Packed);
                if (!Valid)
                    break;
                ImTextureID Image = nullptr;
                Event->on_get_texture(*Items.front().name, Image);
                auto First = Image;
                Event->on_get_texture(*Items.back().name, Image);
                Valid &= Image && First == Image;
                if (Image)
                    Image->Release();
            }
            if (Mode != smTexture)
                continue;
            auto Found = std::find_if(Items.begin(), Items.end(), [](const SChooseItem& Item)
            {
                return !stricmp(*Item.name, "user\\user_smallballs");
            });
            if (Found == Items.end() || Event->on_sel.empty() || Event->on_get_texture.empty())
            {
                Valid = false;
                break;
            }
            PropItemVec Values;
            Event->on_sel(&*Found, Values);
            UIPropertiesForm Form;
            Form.AssignItems(Values);
            Valid &= Form.FindItem("Width") && Form.FindItem("Height");
            ImTextureID Image = nullptr;
            Event->on_get_texture(*Found->name, Image);
            Valid &= Image != nullptr;
            if (Image)
                Image->Release();
        }
        if (Pass == 0 && Valid)
            Valid = CheckMediaHistory(Effect, Inner, Outer);
        if (Valid && Effect.size())
        {
            extern bool RenameEditorParticle(LPCSTR Original, LPCSTR Name);
            LPCSTR Name = "sdk_scratch_effect";
            Valid = RenameEditorParticle(*Effect, Name);
            for (auto Mode : {smPE, smParticles})
            {
                ChooseItemVec Items;
                UIChooseForm::GetEvents(Mode)->on_fill(Items, nullptr);
                Valid &= std::any_of(Items.begin(), Items.end(), [Name](const SChooseItem& Item) { return Item.name == Name; });
                Valid &= std::none_of(Items.begin(), Items.end(), [&](const SChooseItem& Item) { return Item.name == Effect; });
            }
            Valid &= HasEditorParticles(Name) && !HasEditorParticles(*Effect);
            Valid &= RenameEditorParticle(nullptr, nullptr);
            Valid &= !HasEditorParticles(Name) && HasEditorParticles(*Effect);
            if (Valid)
                printf("Particle Editor: live rename in both pickers, level binding and undo PASS\n");
        }
        ClearChooseEvents();
        if (!Valid || UIChooseForm::GetEvents(smTexture))
            return false;
    }
    printf("Choose: two registration cycles, DDS properties and DX11 preview PASS\n");
    return true;
}

bool CheckObjectThumbnail()
{
    using Microsoft::WRL::ComPtr;
    EObjectThumbnail Object("mp_test\\mp_test_arena", false);
    if (!Object.Load() || !Object.Valid() || Object._FaceCount() != 24 || Object._VertexCount() != 16)
        return false;
    PropItemVec Values;
    Object.FillInfo(Values);
    UIPropertiesForm Properties;
    Properties.AssignItems(Values);
    if (!Properties.FindItem("Vertex Count") || !Properties.FindItem("Face Count"))
        return false;

    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    const D3D_FEATURE_LEVEL Level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &Level, 1,
        D3D11_SDK_VERSION, &Device, nullptr, &Context)))
        return false;

    if (!CheckTextureThumbnail(Device.Get()) || !CheckDetailAtlas(Device.Get()) || !CheckObjectChoosers(Device.Get()) || !CheckActorRender(Device.Get(), Context.Get()) || !CheckSceneRender(Device.Get(), Context.Get()))
        return false;
    ImTextureID Texture = nullptr;
    if (!Object.Upload(Device.Get(), Texture) || !Object.Upload(Device.Get(), Texture))
        return false;
    ComPtr<ID3D11Resource> Source;
    Texture->GetResource(&Source);
    EObjectThumbnail Empty("editor\\shadertest_box", false);
    if (!Empty.Upload(Device.Get(), Texture) || Texture)
        return false;

    ComPtr<ID3D11Texture2D> Image;
    if (FAILED(Source.As(&Image)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Image->GetDesc(&Desc);
    if (Desc.Width != THUMB_WIDTH || Desc.Height != THUMB_HEIGHT || Desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM)
        return false;
    Desc.BindFlags = 0;
    Desc.Usage = D3D11_USAGE_STAGING;
    Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> Readback;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Readback)))
        return false;
    Context->CopyResource(Readback.Get(), Source.Get());
    D3D11_MAPPED_SUBRESOURCE Read = {};
    if (FAILED(Context->Map(Readback.Get(), 0, D3D11_MAP_READ, 0, &Read)))
        return false;
    bool Equal = true;
    for (u32 Row = 0; Row < THUMB_HEIGHT; ++Row)
        Equal &= memcmp(static_cast<const u8*>(Read.pData) + Row * Read.RowPitch,
            Object.Pixels() + (THUMB_HEIGHT - Row - 1) * THUMB_WIDTH, THUMB_WIDTH * sizeof(u32)) == 0;
    Context->Unmap(Readback.Get(), 0);
    printf("DX11: %s, %d faces, %d vertices, %d pixels, GPU readback %s\n",
        Object.Name(), Object._FaceCount(), Object._VertexCount(), THUMB_SIZE, Equal ? "PASS" : "FAIL");
    // The editor asset was saved with no geometry counts. Its image is still valid.
    EGroupThumbnail Group("doors\\door_wood_120x240_01", false);
    return Equal && CheckInspectorTargets(Device.Get(), Context.Get(), Object) && Empty.Load() && Empty.Valid() && !Empty._FaceCount() && !Empty._VertexCount() &&
        Group.Load() && Group.Valid();
}

static bool CheckFileDialogs()
{
    std::string Filter, Ext;
    if (MakeFilter(Filter, Ext, "Level", "*.level", 0) != 1 || Ext != "level" ||
        MakeFilter(Filter, Ext, nullptr, "*.ogf;*.omf", 1) != 3 || Ext != "omf" ||
        Filter.size() < 2 || Filter.back() || Filter[Filter.size() - 2])
        return false;
    if (MakeFilter(Filter, Ext, nullptr, nullptr, -1) != 1 || !Ext.empty())
        return false;
    char One[] = "F:\\one.skl";
    char Many[64] = "F:\\data\0one.skl\0two.skl\0";
    char Root[40] = "F:\\\0one.skl\0two.skl\0";
    char Small[] = "F:\\data\0one.skl\0two.skl\0";
    char Truncated[32] = "F:\\data\0one.skl";
    if (!ExpandFileSelection(One, sizeof(One), 3) || strcmp(One, "F:\\one.skl") ||
        !ExpandFileSelection(Many, sizeof(Many), 8) || strcmp(Many, "F:\\data\\one.skl,F:\\data\\two.skl") ||
        !ExpandFileSelection(Root, sizeof(Root), 4) || strcmp(Root, "F:\\one.skl,F:\\two.skl") ||
        ExpandFileSelection(Small, sizeof(Small), 8) || ExpandFileSelection(Truncated, 15, 8))
        return false;
    printf("EFS masks and bounded multi-file selection PASS\n");
    return true;
}

bool CheckEditorForms(CSHCompilerTools& Tool)
{
    if (!CheckFileDialogs())
        return false;
    REGISTER_CMD_S(COMMAND_LOG_COMMANDS, CommandLogCommands);
    EnableReceiveCommands();
    const bool Enabled = ExecCommand(COMMAND_LOG_COMMANDS, u32(0)) && AllowLogCommands();
    const bool Disabled = ExecCommand(COMMAND_LOG_COMMANDS, u32(1)) && !AllowLogCommands();
    ClearCommands();
    if (!Enabled || !Disabled || !GetEditorCommands().empty())
        return false;
    Shader_xrLC* Shader = Tool.Current();
    if (!Shader)
        return false;
    ListItemsVec Items;
    for (const auto& Entry : Tool.Items())
        LHelper().CreateItem(Items, Entry.Name, TYPE_OBJECT);
    UIItemListForm List;
    List.AssignItems(Items);
    List.SelectItem(Shader->Name);
    RStringVec Selected;
    if (!List.GetSelected(Selected) || Selected.size() != 1 || Selected.front() != Shader->Name)
        return false;

    GameTypeChooser Usage;
    Usage.SetDefaults();
    PropItemVec Values;
    CreatePropsForGameTypeChooser(&Usage, "Scene\\Usage", Values);
    PHelper().CreateFloat(Values, "Lightmap\\Density", &Shader->lm_density, 0.f, 1000.f);
    UIPropertiesForm Properties;
    Properties.AssignItems(Values);
    PropItem* GameType = Properties.FindItem("Scene\\Usage\\Game Type");
    PropItem* Density = Properties.FindItem("Lightmap\\Density");
    if (!GameType || GameType->Type() != (xrGameManager::GetGame() == EGame::SHOC ? PROP_TOKEN : PROP_GAMETYPE) || !Density)
        return false;

    const float Original = Shader->lm_density;
    const float Edited = Original == 2.f ? 1.f : 2.f;
    if (!Density->ApplyValue<FloatValue, float>(Edited) || Shader->lm_density != Edited ||
        !Density->ApplyValue<FloatValue, float>(Original) || Shader->lm_density != Original)
        return false;
    Properties.ClearProperties();
    List.ClearList();
    printf("xrEProps: %u shader entries, property edit and restore, game type %s\n",
        Items.size(), xrGameManager::GetGame() == EGame::SHOC ? "token" : "flags");
    return !Properties.FindItem("Lightmap\\Density") && List.GetItems().empty();
}
