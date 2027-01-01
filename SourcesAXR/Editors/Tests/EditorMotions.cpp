#include "../xrECore/Editor/EditObject.h"
#include "../xrECore/Editor/ExportSkeleton.h"
#include "../../xrEngine/SkeletonMotions.h"
#include "../../xrEngine/ObjectAnimator.h"
#include "../xrECore/Editor/pick_defs.h"
#include "../LevelEditor/Scene/Scene.h"
#include "../xrECore/Engine/xrGameMaterialLibraryEditors.h"

#include "../LevelEditor/Editor/Utils/iniStreamImpl.h"
#include "../../xrServerEntities/xrMessages.h"

static bool CheckSpawnStream()
{
    string_path Path;
    if (!FS.exist(Path, "$maps$", "map_test\\spawn.part"))
        return false;
    CInifile Source(Path);
    SIniFileStream Stream;
    Stream.ini = &Source;
    Stream.sect = "object_0_spawndata";
    if (!Stream.ValidateSpawn("smart_terrain") || Stream.ValidateSpawn("actor"))
        return false;
    NET_Packet Packet;
    Packet.timeReceive = 0;
    Packet.inistream = &Stream;
    Packet.read_start();
    u16 Message;
    Packet.r_begin(Message);
    string256 Profile, Name;
    Packet.r_stringZ_s(Profile);
    Packet.r_stringZ_s(Name);
    if (Message != M_SPAWN || xr_strcmp(Profile, "smart_terrain") || xr_strcmp(Name, "test_camp_1") ||
        Packet.r_tell() != sizeof(u16) + sizeof("smart_terrain") + sizeof("test_camp_1"))
        return false;

    CInifile Saved(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Saved.set_override_names(TRUE);
    Stream.ini = &Saved;
    const xr_string Script = xr_string("[smart_terrain]\ncustom = ") + xr_string(900, 'a');
    Packet.write_start();
    Packet.w_stringZ(Script.c_str());
    Packet.w_u16(321);
    Packet.read_start();
    xr_string Result;
    Packet.r_stringZ(Result);
    if (Result != Script || Packet.r_tell() != Script.size() + 1 || Packet.r_u16() != 321 ||
        Packet.r_tell() != Packet.w_tell() || Stream.ValidateSpawn("smart_terrain"))
        return false;
    printf("Spawn: native map_test header, profile mismatch, long script and short stream PASS\n");
    return true;
}

static bool CheckScenePicking(const EScene& Scene)
{
    for (const auto& Item : Scene.Placements())
    {
        for (const auto& Mesh : Item.Model->Meshes())
        {
            if (Mesh.Faces().empty())
                continue;
            const auto& Face = Mesh.Faces().front();
            Fvector A = Mesh.Vertices()[Face.pv[0].pindex];
            Fvector B = Mesh.Vertices()[Face.pv[1].pindex];
            Fvector C = Mesh.Vertices()[Face.pv[2].pindex];
            Fvector Center, Normal, Start, Ray;
            Center.add(A, B).add(C).div(3.f);
            Normal.mknormal_non_normalized(A, B, C);
            if (Normal.square_magnitude() < EPS_S)
                continue;
            Normal.normalize();
            // A non-uniform instance must return distance in world units.
            Fmatrix Scale, Inverse;
            Scale.scale(2.f, 0.75f, 3.f);
            Scale.transform_tiny(Center);
            Scale.transform_dir(Normal);
            Normal.normalize();
            Start.mad(Center, Normal, 0.05f);
            Ray.invert(Normal);
            Inverse.invert(Scale);
            SRayPickInfo Hit;
            float Distance = 1.f;
            if (!Item.Model->RayPick(Distance, Start, Ray, Inverse, &Hit))
                continue;
            if (Hit.e_obj != Item.Model || !Hit.e_mesh || u32(Hit.inf.id) >= Hit.e_mesh->Faces().size() ||
                Distance > 0.051f || !Hit.pt.similar(Fvector().mad(Start, Ray, Distance), EPS_L))
                return false;
            SPickQuery Surface;
            Surface.prepare_rq(Start, Ray, 1.f, CDB::OPT_CULL | CDB::OPT_ONLYNEAREST);
            for (auto& Candidate : Item.Model->Meshes())
                Candidate.RayQuery(Scale, Inverse, *Item.Model, Surface);
            if (Surface.r_count() != 1 || Surface.r_begin()->e_mesh != Hit.e_mesh ||
                !fsimilar(Surface.r_begin()->range, Distance, EPS_L))
                return false;
            Fbox Contact;
            Contact.set(Hit.pt, Hit.pt);
            Contact.grow(0.01f);
            Surface.prepare_bq(Contact, CDB::OPT_FULL_TEST);
            Hit.e_mesh->BoxQuery(Scale, Inverse, *Item.Model, Surface);
            if (!Surface.r_count())
                return false;
            printf("Wallmark: scaled world ray and box, %d contact triangles PASS\n", Surface.r_count());
            float Short = Distance * 0.5f;
            if (Item.Model->RayPick(Short, Start, Ray, Inverse, nullptr))
                return false;

            const auto Placement = Item.Transform();
            Inverse.invert(Scale);
            Inverse.transform_tiny(Center);
            Inverse.transform_dir(Normal);
            Placement.transform_tiny(Center);
            Placement.transform_dir(Normal);
            Normal.normalize();
            Start.mad(Center, Normal, 0.05f);
            Ray.invert(Normal);
            Distance = 1.f;
            Hit.Reset();
            if (!Scene.RayPick(Distance, Start, Ray, &Hit) || !Hit.s_obj ||
                !Hit.e_mesh || Hit.s_obj->Model != Hit.e_obj || Distance > 0.051f)
                return false;
            printf("Scene picking: x64 xrCDB, scaled mesh, range and placement PASS (%.5f m)\n", Distance);
            return true;
        }
    }
    return false;
}

static bool CheckScene()
{
    xrGameMaterialLibraryEditors Materials;
    EScene Scene(Materials);
    SDKSourceReport Report;
    string_path Map;
    if (!FS.exist(Map, "$maps$", "map_test.level") || !Scene.Load(Map, Report) ||
        Scene.Placements().size() != 25 || Scene.ModelCount() != 9)
        return false;
    if (!CheckSpawnStream() || Scene.Spawns.Items().size() != 13)
        return false;
    auto& Spawns = Scene.Spawns.Items();
    const auto SecondSpawn = Spawns[1];
    const auto FirstSpawn = Spawns.front();
    Spawns.erase(Spawns.begin());
    Scene.Spawns.Modified();
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() || Scene.Spawns.Items().size() != 13 ||
        Scene.Spawns.Items()[0].Name != FirstSpawn.Name || !Scene.StepHistory(true) ||
        Scene.Spawns.Items().size() != 12 || Scene.Spawns.Items()[0].Name != SecondSpawn.Name ||
        Scene.Spawns.Items()[0].Section != SecondSpawn.Section || !Scene.StepHistory(false))
        return false;
    CInifile MovedSpawn(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    MovedSpawn.set_override_names(TRUE);
    auto MovedPoint = FirstSpawn;
    MovedPoint.Position.x += 3.f;
    MovedPoint.Name = "renamed_camp";
    MovedPoint.SaveLTX(MovedSpawn, "object_19");
    CSpawnPointData ReopenedSpawn;
    if (!ReopenedSpawn.LoadLTX(MovedSpawn, "object_19") || ReopenedSpawn.Name != MovedPoint.Name ||
        !MovedSpawn.r_fvector3("object_19_spawndata", "000006").similar(MovedPoint.Position) ||
        !MovedSpawn.r_fvector3("object_19_attached_0", "position").similar(MovedPoint.Position) ||
        MovedSpawn.r_string_wb("object_19_spawndata", "000003") != MovedPoint.Name ||
        MovedSpawn.section_exist("object_0_spawndata"))
        return false;
    printf("Spawn: delete, undo/redo, attachment and packet renumbering PASS\n");
    if (Scene.AIMap.Items().size() != 1840)
        return false;
    CMemoryWriter Navigation;
    if (!Scene.AIMap.Restore([&](IReader& Data)
        {
            Navigation.w(Data.pointer(), Data.length());
            return true;
        }))
        return false;
    Scene.AIMap.SelectObjects(false);
    Scene.AIMap.SelectNode(0, true);
    Scene.AIMap.RemoveSelection();
    Scene.AIMap.Modified();
    Scene.UndoSave();
    if (!Scene.IsModified() || Scene.AIMap.Items().size() != 1839 ||
        !Scene.StepHistory(false) || Scene.IsModified() || Scene.AIMap.Items().size() != 1840 ||
        !Scene.StepHistory(true) || Scene.AIMap.Items().size() != 1839)
        return false;
    CMemoryWriter Broken;
    Broken.w(Navigation.pointer(), 3);
    if (Scene.AIMap.Commit(Broken) || Scene.AIMap.Items().size() != 1839 ||
        !Scene.AIMap.Commit(Navigation) || Scene.AIMap.Items().size() != 1840 ||
        !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("AI map: linked history, truncated tool stream rejection and 1840 restored nodes PASS\n");
    const auto OriginalOptions = Scene.m_LevelOp;
    Scene.m_LevelOp.SetHighQuality();
    Scene.m_LevelOp.m_LightSunDispersion = 4.25f;
    Scene.UndoSave();
    if (!Scene.IsModified() || !Scene.StepHistory(false) || !(Scene.m_LevelOp == OriginalOptions) || Scene.IsModified() ||
        !Scene.StepHistory(true) || Scene.m_LevelOp.m_BuildParams.m_quality != ebqHigh ||
        Scene.m_LevelOp.m_LightSunDispersion != 4.25f || !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("World Properties: quality, sun dispersion, undo/redo PASS\n");
    if (Scene.Glows.Items().size() != 1 || Scene.Glows.Items().front().m_fRadius != 0.5f)
        return false;
    Scene.Glows.Items().front().m_fRadius = 2.75f;
    Scene.Glows.Flags() = 0xc0000000;
    Scene.Glows.Modified();
    CEditShapeData Shape;
    Shape.AddSphere(2.f);
    Shape.AddBox();
    if (!Scene.Shapes.Append("area", std::move(Shape)))
        return false;
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() || !Scene.Shapes.Items().empty() ||
        Scene.Glows.Items().front().m_fRadius != 0.5f || Scene.Glows.Flags() ||
        !Scene.StepHistory(true) || !Scene.IsModified() || Scene.Shapes.Items().size() != 1 ||
        Scene.Glows.Items().front().m_fRadius != 2.75f || Scene.Glows.Flags() != 0xc0000000 ||
        xr_strcmp(*Scene.Glows.Items().front().m_TexName, "glow\\glow_fire1") ||
        Scene.Shapes.Items().front().shapes.size() != 2 ||
        Scene.Shapes.Items().front().shapes.front().data.sphere.R != 2.f ||
        !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("Shape: sphere and box, Glow radius, flags and texture, scene undo/redo PASS\n");
    if (Scene.Lights.Items().size() != 2 || Scene.Lights.Controls.size() != 3)
        return false;
    Scene.Lights.Items()[0].m_Flags.set(1u << 4, TRUE);
    Scene.Lights.Items()[0].Fuzzy.m_SphereRadius = 0.75f;
    Scene.Lights.Controls.emplace_back("test_control", Scene.Lights.NextControl++);
    Scene.Lights.Items()[0].m_LControl = 3;
    Scene.Lights.Modified();
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.Lights.Controls.size() != 3 || Scene.IsModified() ||
        !Scene.StepHistory(true) || Scene.Lights.Controls.size() != 4 || Scene.Lights.Items()[0].m_LControl != 3 ||
        Scene.Lights.Items()[0].Fuzzy.m_SphereRadius != 0.75f ||
        !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("Light: custom control and fuzzy radius undo/redo PASS\n");
    if (Scene.Routes.Items().size() != 2 || Scene.Routes.Items()[0].m_WayPoints.size() != 1)
        return false;
    auto& Route = Scene.Routes.Items()[0];
    auto RouteFirst = Route.m_WayPoints.front();
    auto RouteSecond = Route.AppendWayPoint();
    RouteSecond->m_vPosition = RouteFirst->m_vPosition;
    RouteSecond->m_vPosition.x += 3.f;
    if (!RouteFirst->AppendLink(RouteSecond, 0.75f))
        return false;
    CWayObjectData RouteCopy;
    RouteCopy.CopyRoute(Route);
    if (RouteCopy.m_WayPoints.front() == RouteFirst ||
        RouteCopy.m_WayPoints.front()->m_Links.front()->way_point != RouteCopy.m_WayPoints.back())
        return false;
    Scene.Routes.Modified();
    EFogVolumeData Emitter, Occlusion;
    Emitter.m_group_id = Occlusion.m_group_id = 2;
    Occlusion.m_volumeType = EFogVolumeData::fvOcclusion;
    if (!Scene.Fog.Append("fog_emitter", std::move(Emitter)) ||
        !Scene.Fog.Append("fog_occlusion", std::move(Occlusion)))
        return false;
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() || !Scene.Fog.Items().empty() ||
        Scene.Routes.Items()[0].m_WayPoints.size() != 1 || !Scene.StepHistory(true) ||
        Scene.Fog.Items().size() != 2 || Scene.Fog.Items()[0].m_group_id != 2 ||
        Scene.Fog.Items()[1].m_volumeType != EFogVolumeData::fvOcclusion)
        return false;
    const auto& Points = Scene.Routes.Items()[0].m_WayPoints;
    if (Points.size() != 2 || Points[0]->m_Links.size() != 1 ||
        Points[0]->m_Links[0]->way_point != Points[1] || Points[0]->m_Links[0]->probability != 0.75f ||
        !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("Way: independent links, probability and fog group undo/redo PASS\n");
    if (!Scene.Details.Available() || !Scene.Details.Restore(ValidateDetailPart))
        return false;
    u32 Offset, Size;
    CMemoryWriter DetailFile;
    Scene.Details.Write(DetailFile);
    IReader DetailReader(DetailFile.pointer(), DetailFile.size());
    if (!FindSceneChunk(DetailReader, 0x8000 + OBJCLASS_DO, Offset, Size) || Size < 2)
        return false;
    IReader Truncated(DetailReader.pointer(), Size - 1);
    if (ValidateDetailPart(Truncated))
        return false;
    CMemoryWriter Edited;
    Edited.w(DetailReader.pointer(), Size);
    IReader DetailData(Edited.pointer(), Size);
    u32 At, Length;
    if (!FindSceneChunk(DetailData, 0x1005, At, Length) || Length != sizeof(float))
        return false;
    float Density = 0.5f;
    memcpy(Edited.pointer() + At, &Density, sizeof(Density));
    if (!ValidateDetailPart(DetailData))
        return false;
    Scene.Details.Modified(Edited);
    Scene.UndoSave();
    const auto CheckDensity = [&](float Expected)
    {
        return Scene.Details.Restore([&](IReader& Payload)
        {
            return FindSceneChunk(Payload, 0x1005, At, Length) && fsimilar(Payload.r_float(), Expected);
        });
    };
    if (!CheckDensity(0.5f) || !Scene.StepHistory(false) || Scene.IsModified() || !CheckDensity(0.3f) ||
        !Scene.StepHistory(true) || !CheckDensity(0.5f) || !Scene.StepHistory(false))
        return false;
    if (!FindSceneChunk(DetailData, 2, At, Length))
        return false;
    const u32 Invalid = u32(-1);
    memcpy(Edited.pointer() + At, &Invalid, sizeof(Invalid));
    if (ValidateDetailPart(DetailData))
        return false;
    printf("Details: map_test density undo/redo, invalid length and slot count rejected PASS\n");
    if (!Scene.Wallmarks.Available() || !Scene.Wallmarks.Restore(ValidateWallmarkPart))
        return false;
    CMemoryWriter WallmarkFile;
    Scene.Wallmarks.Write(WallmarkFile);
    IReader Part(WallmarkFile.pointer(), WallmarkFile.size());
    if (!FindSceneChunk(Part, 0x8000 + OBJCLASS_WM, Offset, Size) || Size < 2)
        return false;
    IReader ShortPart(Part.pointer(), Size - 1);
    if (ValidateWallmarkPart(ShortPart))
        return false;
    printf("Wallmark: native layer and GUID, truncated chunk rejected PASS\n");
    if (Scene.Sectors.Items().size() != 1 || !Scene.Portals.Items().empty())
        return false;
    const auto Count = Scene.Sectors.Items()[0].sector_items.size();
    xr_vector<Fvector> Quad(4);
    Quad[0].set(-1, 0, 0);
    Quad[1].set(1, 0, 0);
    Quad[2].set(1, 2, 0);
    Quad[3].set(-1, 2, 0);
    if (!Scene.SplitSector(0, 0, "corridor") || Scene.AddPortal(0, 0, "door", Quad) ||
        !Scene.AddPortal(0, 1, "door", Quad))
        return false;
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() || !Scene.Portals.Items().empty() ||
        Scene.Sectors.Items().size() != 1 || Scene.Sectors.Items()[0].sector_items.size() != Count ||
        !Scene.StepHistory(true) || Scene.Sectors.Items().size() != 2 || Scene.Portals.Items().size() != 1 ||
        Scene.Portals.Items()[0].m_SectorBack != Scene.Sectors.Items()[1].Name ||
        Scene.Portals.Items()[0].m_Vertices.size() != 4 || !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("Sector and Portal: split, invalid self-link, linked undo/redo PASS\n");
    if (Scene.Groups.Items().size() != 5 || Scene.Groups.Items()[0].Members.size() != 5)
        return false;
    auto& Group = Scene.Groups.Items()[0];
    const auto Start = Group.Child(4).Position;
    Fvector Moved = Group.Position;
    Moved.x += 5.f;
    if (!Group.SetTransform(Moved, Group.Rotation, Group.Scale))
        return false;
    Scene.Groups.Modified();
    Scene.UndoSave();
    if (!Scene.StepHistory(false) || Scene.IsModified() || !Scene.Groups.Items()[0].Child(4).Position.similar(Start) ||
        !Scene.StepHistory(true) || !fsimilar(Scene.Groups.Items()[0].Child(4).Position.x, Start.x + 5.f, EPS_L))
        return false;
    CInifile Renumbered(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Renumbered.set_override_names(TRUE);
    Scene.Groups.Items()[0].SaveLTX(Renumbered, "object_17");
    CGroupObjectData ReopenedGroup;
    if (!ReopenedGroup.LoadLTX(Renumbered, "object_17") || ReopenedGroup.Members.size() != 5 ||
        !std::holds_alternative<CSpawnPointData>(ReopenedGroup.Members[4]) ||
        !fsimilar(ReopenedGroup.Child(4).Position.x, Start.x + 5.f, EPS_L) ||
        !Scene.StepHistory(false) || Scene.IsModified())
        return false;
    printf("Group: nested spawn, transform, undo/redo and section remap PASS\n");
    if (!CheckScenePicking(Scene))
        return false;
    size_t Faces = 0;
    for (auto& Item : Scene.Placements())
        for (auto& Mesh : Item.Model->Meshes())
            Faces += Mesh.Faces().size();
    printf("Scene: %u placements, %zu models, %zu faces\n",
        Scene.Placements().size(), Scene.ModelCount(), Faces);
    const auto First = Scene.Placements().front();
    if (!First.Model->GetBox().is_valid() || First.Model->GetFaceCount() <= 0 ||
        First.Model->GetVertexCount() <= 0 || First.Model->Surfaces().empty())
        return false;
    if (First.Overrides.empty() || stricmp(*First.Overrides.front().Texture, "user\\user_smallballs"))
        return false;
    const auto OriginalTexture = First.Model->Surfaces().front().Texture;
    shared_str OtherTexture;
    for (const auto& Object : Scene.Placements())
        for (const auto& Surface : Object.Model->Surfaces())
            if (Surface.Texture.size() && Surface.Texture != OriginalTexture && Surface.Texture != First.Overrides.front().Texture)
                OtherTexture = Surface.Texture;
    if (!OtherTexture.size() || !Scene.SetSurfaceTexture(0, 0, *OtherTexture) ||
        Scene.Placements().front().Overrides.front().Texture != OtherTexture ||
        First.Model->Surfaces().front().Texture != OriginalTexture || !Scene.StepHistory(false) ||
        Scene.IsModified() || Scene.Placements().front().Overrides.size() != First.Overrides.size())
        return false;
    const Fvector NewPosition = Fvector().add(First.Position, Fvector().set(1.f, 0.f, 0.f));
    if (!Scene.SetTransform(0, NewPosition, First.Rotation, First.Scale) ||
        !Scene.StepHistory(false) || Scene.IsModified() ||
        !Scene.Placements().front().Transform().c.similar(First.Position) ||
        !Scene.StepHistory(true) || !Scene.IsModified())
        return false;
    if (!Scene.SetSurfaceTexture(0, 0, *OtherTexture) || !Scene.StepHistory(false) ||
        !Scene.StepHistory(true) || Scene.Placements().front().Overrides.empty() ||
        Scene.Placements().front().Overrides.front().Texture != OtherTexture)
        return false;
    string_path Layer;
    if (!GetTempFileNameA(Core.ApplicationPath, "ltx", 0, Layer))
        return false;
    EScene Reopened(Materials);
    const bool Loaded = Scene.SaveObjectLayer(*First.Source, Layer) && Reopened.LoadObjectLayer(Layer);
    if (!DeleteFileA(Layer) || !Loaded || Scene.IsModified() || Reopened.ModelCount() != 9 ||
        Reopened.Placements().size() != Scene.Placements().size())
        return false;
    if (Reopened.Placements().front().Overrides.empty() ||
        Reopened.Placements().front().Overrides.front().Texture != OtherTexture ||
        Reopened.Placements().front().Model->Surfaces().front().Texture != OriginalTexture)
        return false;
    printf("Scene Object: per-instance texture, shared model, undo/redo, LTX round trip PASS\n");
    return Reopened.Placements().front().Transform().c.similar(NewPosition) &&
        Reopened.Placements().front().Name == First.Name;
}

static bool CheckRigidExport(CEditableObject& Object)
{
    CMemoryWriter File;
    if (!Object.PrepareRigidOGF(File, true, nullptr))
        return false;
    IReader Data(File.pointer(), File.size());
    ogf_header Header;
    if (!Data.r_chunk_safe(OGF_HEADER, &Header, sizeof(Header)) || Header.format_version != xrOGF_FormatVersion ||
        (Header.type != MT_NORMAL && Header.type != MT_HIERRARHY && Header.type != MT_PROGRESSIVE))
        return false;
    const u32 Positions = Data.find_chunk(OGF_COLLISION_VERTICES);
    const u32 Indices = Data.find_chunk(OGF_COLLISION_INDICES);
    if (!Positions || Positions % sizeof(Fvector) || !Indices || Indices % (3 * sizeof(u32)))
        return false;
    for (u32 I = 0; I < Indices / sizeof(u32); ++I)
        if (Data.r_u32() >= Positions / sizeof(Fvector))
            return false;

    string_path Output;
    if (!GetTempFileNameA(Core.ApplicationPath, "obj", 0, Output))
        return false;
    const xr_string Mtl = EFS.ChangeFileExt(Output, ".mtl");
    if (GetFileAttributesA(Mtl.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        DeleteFileA(Output);
        return false;
    }
    bool Saved = Object.ExportOBJ(Output);
    auto Contains = [](LPCSTR Name, LPCSTR Token)
    {
        IReader* Reader = FS.r_open(Name);
        if (!Reader)
            return false;
        const xr_string Text(static_cast<const char*>(Reader->pointer()), Reader->length());
        FS.r_close(Reader);
        return Text.find(Token) != xr_string::npos;
    };
    Saved = Saved && Contains(Output, "\nf ") && Contains(Output, "\nvn ") && Contains(Output, "\nvt ") &&
        Contains(Mtl.c_str(), "map_Kd ");
    const bool Removed = DeleteFileA(Output) != FALSE;
    if (!DeleteFileA(Mtl.c_str()) || !Removed || !Saved)
        return false;
    printf("Rigid OGF: %u bytes, collision, OBJ faces, normals, UVs and MTL PASS\n", File.size());
    return true;
}

static bool CheckObjectLibrary()
{
    FS_FileSet Files;
    FS.file_list(Files, "$objects$", FS_ListFiles, "*.object");
    xrGameMaterialLibraryEditors Materials;
    u32 Meshes = 0, Vertices = 0, Faces = 0, Surfaces = 0, Failed = 0;
    for (auto& File : Files)
    {
        CEditableObject Object(Materials);
        string_path Path;
        FS.update_path(Path, "$objects$", File.name.c_str());
        if (!Object.Load(Path))
        {
            printf("Unable to read %s\n", File.name.c_str());
            ++Failed;
            continue;
        }
        if (strstr(File.name.c_str(), "shadertest_box.object") && !CheckRigidExport(Object))
            return false;
        Meshes += u32(Object.Meshes().size());
        Surfaces += u32(Object.Surfaces().size());
        for (const auto& Mesh : Object.Meshes())
        {
            Vertices += u32(Mesh.Vertices().size());
            Faces += u32(Mesh.Faces().size());
        }
        const auto First = Object.Meshes().front().Vertices().front();
        const auto Texture = Object.Surfaces().front().Texture;
        Fvector Delta;
        Delta.set(0.5f, -0.25f, 1.5f);
        if (!Object.TranslateMesh(0, Delta) || !Object.SetTexture(0, "sdk_texture") ||
            !Object.StepHistory(false) || Object.Surfaces().front().Texture != Texture ||
            !Object.StepHistory(false) || Object.IsModified() ||
            !Object.Meshes().front().Vertices().front().similar(First) ||
            !Object.StepHistory(true) || !Object.StepHistory(true))
            return false;
        string_path Output;
        if (!GetTempFileNameA(Core.ApplicationPath, "obj", 0, Output))
            return false;
        CEditableObject Reopened(Materials);
        const bool Saved = Object.Save(Output) && Reopened.Load(Output);
        if (!DeleteFileA(Output) || !Saved || Object.IsModified() ||
            Reopened.Meshes().size() != Object.Meshes().size() ||
            Reopened.Surfaces().size() != Object.Surfaces().size() ||
            xr_strcmp(*Reopened.Surfaces().front().Texture, "sdk_texture") ||
            !Reopened.Meshes().front().Vertices().front().similar(Fvector().add(First, Delta)))
            return false;
    }
    printf("Objects: %u, meshes: %u, surfaces: %u, vertices: %u, faces: %u, failed: %u\n",
        Files.size(), Meshes, Surfaces, Vertices, Faces, Failed);
    return !Files.empty() && Failed == 0;
}

extern BOOL g_force16BitTransformQuant;
extern BOOL g_forceFloatTransformQuant;

static bool CheckBoneEditing(CEditableObject& Actor)
{
    auto Root = Actor.Bones().front();
    auto Child = Actor.Bones().back();
    auto Motion = Actor.FindSMotionByName("bind");
    if (!Motion || !Actor.VerifyBoneParts() || !Actor.GenerateBoneShape(false))
        return false;
    const auto Mass = Child->mass;
    CMemoryWriter Bones;
    Actor.SaveBoneData(Bones);
    Child->mass += 5.f;
    IReader Input(Bones.pointer(), Bones.size());
    if (!Actor.LoadBoneData(Input) || Child->mass != Mass || !Actor.VerifyBoneParts())
        return false;
    Actor.AddBone(Child);
    if (Actor.BoneCount() != 3 || !Actor.VerifyBoneParts() || !Actor.Evaluate(*Motion, 0.f))
        return false;
    auto Extra = Actor.Bones().back();
    Actor.RenameBone(Extra, "attachment");
    Extra->Select(TRUE);
    BoneVec Selection;
    if (Actor.FindBoneByName("attachment") != Extra || Actor.GetSelectedBones(Selection) != 1 ||
        Selection.front() != Extra || !Actor.VerifyBoneParts() || !Actor.Evaluate(*Motion, 0.f))
        return false;
    Actor.SelectBones(false);
    if (!Actor.DeleteBone(Extra) || Actor.BoneCount() != 2 || Child->Parent() != Root ||
        !Actor.VerifyBoneParts() || !Actor.Evaluate(*Motion, 0.f))
        return false;
    printf("Actor skeleton: generate shapes, .bones restore, add, select, rename and delete with animation PASS\n");
    return true;
}

static bool CheckActorOMF(CEditableObject& Actor)
{
    CMemoryWriter References;
    if (!Actor.PrepareSVDefs(References))
        return false;
    IReader Refs(References.pointer(), References.size());
    shared_str Name;
    if (!Refs.find_chunk(OGF_S_MOTION_REFS2) || Refs.r_u32() != 1)
        return false;
    Refs.r_stringZ(Name);
    if (Name != Actor.m_SMotionRefs.front())
        return false;

    Actor.m_SMotionRefs.clear();
    auto Clip = Actor.FindSMotionByName("bind");
    Actor.SetActiveSMotion(Clip);
    Actor.m_SMParam.t_current = 0.5f;
    for (unsigned Mode = 0; Mode < 4; ++Mode)
    {
        // Default partition, then automatic promotion for a long translation.
        if (Mode == 2)
            Actor.BoneParts().clear();
        if (Mode == 3)
            Clip->BoneMotions().front().envs[ctPositionX]->InsertKey(1.f, Actor.Bones().front()->_RestOffset().x + 8.f);
        const auto Was16 = g_force16BitTransformQuant;
        const auto WasFloat = g_forceFloatTransformQuant;
        g_force16BitTransformQuant = Mode == 1;
        g_forceFloatTransformQuant = Mode == 2;
        CMemoryWriter File;
        bool Saved = Actor.PrepareOMF(File);
        g_force16BitTransformQuant = Was16;
        g_forceFloatTransformQuant = WasFloat;
        if (!Saved || Actor.GetActiveSMotion() != Clip || Actor.m_SMParam.t_current != 0.5f)
            return false;
        IReader Data(File.pointer(), File.size());
        if (!Data.find_chunk(OGF_S_SMPARAMS) || Data.r_u16() != xrOGF_SMParamsVersion || Data.r_u16() != 1)
            return false;
        Data.r_stringZ(Name);
        if (Name != (Mode < 2 ? "body" : "default") || Data.r_u16() != Actor.BoneCount())
            return false;
        for (u32 Id = 0; Id < Actor.Bones().size(); ++Id)
        {
            Data.r_stringZ(Name);
            if (Name != Actor.Bones()[Id]->Name() || Data.r_u32() != Id)
                return false;
        }
        if (Data.r_u16() != 1)
            return false;
        Data.r_stringZ(Name);
        if (Name != "bind")
            return false;
        const u32 Bytes = Data.find_chunk(OGF_S_MOTIONS);
        if (!Bytes)
            return false;
        IReader Keys(Data.pointer(), Bytes);
        if (!Keys.find_chunk(0) || Keys.r_u32() != 1 || !Keys.find_chunk(1))
            return false;
        Keys.r_stringZ(Name);
        if (Name != "bind" || Keys.r_u32() != 31)
            return false;
        const u8 Flags = Keys.r_u8();
        if (!(Flags & flTKeyPresent) || !(Flags & flRKeyAbsent) ||
            bool(Flags & flTKeyFFT_Bit) != (Mode >= 2) || (Mode < 2 && bool(Flags & flTKey16IsBit) != (Mode == 1)))
            return false;
        if (Mode >= 2)
        {
            CKeyQR_FFT Q;
            Keys.r(&Q, sizeof(Q));
            if (!fsimilar(Q.x * Q.x + Q.y * Q.y + Q.z * Q.z + Q.w * Q.w, 1.f, EPS_L))
                return false;
        }
        else
            Keys.advance(sizeof(CKeyQR));
        const auto Checksum = Keys.r_u32();
        const u32 Size = 31 * (Mode >= 2 ? sizeof(CKeyQT_FFT) : Mode == 1 ? sizeof(CKeyQT16) : sizeof(CKeyQT8));
        if (Keys.elapsed() < Size || crc32(Keys.pointer(), Size) != Checksum)
            return false;
    }
    printf("Actor OMF: references, named/default partitions, 31 frames, 8/16/float and long translation PASS\n");
    return true;
}

static bool CheckActorOGF(CEditableObject& Actor)
{
    auto Active = Actor.GetActiveSMotion();
    const float Time = Actor.m_SMParam.t_current;
    for (u8 Influence : {2, 4})
    {
        CMemoryWriter File;
        if (!Actor.PrepareSkeletonOGF(File, Influence) || Actor.GetActiveSMotion() != Active ||
            Actor.m_SMParam.t_current != Time)
            return false;
        IReader Data(File.pointer(), File.size());
        ogf_header Header;
        if (!Data.r_chunk_safe(OGF_HEADER, &Header, sizeof(Header)) || Header.type != MT_SKELETON_ANIM ||
            Header.format_version != xrOGF_FormatVersion || !Data.find_chunk(OGF_S_BONE_NAMES) ||
            Data.r_u32() != Actor.BoneCount() || !Data.find_chunk(OGF_S_IKDATA) ||
            !Data.find_chunk(OGF_S_MOTIONS) || !Data.find_chunk(OGF_S_SMPARAMS))
            return false;
        const u32 Size = Data.find_chunk(OGF_CHILDREN);
        if (!Size)
            return false;
        IReader Children(Data.pointer(), Size);
        u32 Count = 0;
        while (const u32 Bytes = Children.find_chunk(Count))
        {
            IReader Part(Children.pointer(), Bytes);
            if (!Part.find_chunk(OGF_TEXTURE) || !Part.find_chunk(OGF_VERTICES))
                return false;
            const u32 Format = Part.r_u32();
            if (Influence == 2 ? (Format != OGF_VERTEXFORMAT_FVF_1L && Format != OGF_VERTEXFORMAT_FVF_2L) :
                (Format < 1 || Format > 4))
                return false;
            const u32 Vertices = Part.r_u32();
            if (!Vertices || !Part.find_chunk(OGF_INDICES))
                return false;
            const u32 Indices = Part.r_u32();
            if (!Indices || Indices % 3 || Indices > Part.elapsed() / 2)
                return false;
            for (u32 I = 0; I < Indices; ++I)
                if (Part.r_u16() >= Vertices)
                    return false;
            ++Count;
        }
        if (!Count)
            return false;
        printf("Actor OGF: %u influences, %u parts, %u bytes, IK, animation and indices PASS\n", Influence, Count, File.size());
    }
    return true;
}

static void CreateBindMotion(CEditableObject& Actor, CSMotion& Motion)
{
    Motion.SetParam(0, 30, 30.f);
    Motion.SetName("bind");
    for (auto Bone : Actor.Bones())
    {
        Motion.add_empty_motion(Bone->Name());
        auto& Track = Motion.BoneMotions().back();
        const auto& Offset = Bone->_RestOffset();
        const auto& Rotate = Bone->_RestRotate();
        const float Values[] = {Offset.x, Offset.y, Offset.z, Rotate.y, Rotate.x, Rotate.z};
        for (int I = 0; I < ctMaxChannel; ++I)
            Track.envs[I]->InsertKey(0.f, Values[I]);
    }
}

bool PoseEditorActor(CEditableObject& Actor, float Time)
{
    if (Actor.BoneCount() != 2)
        return false;
    CSMotion Motion;
    CreateBindMotion(Actor, Motion);
    Fvector Center;
    float Radius;
    Actor.GetBox().getsphere(Center, Radius);
    Motion.BoneMotions().back().envs[ctPositionX]->InsertKey(1.f, Actor.Bones().back()->_RestOffset().x + Radius * .4f);
    return Actor.Evaluate(Motion, Time);
}

static bool CheckActorObject()
{
    xrGameMaterialLibraryEditors Materials;
    string_path Filename;
    if (!FS.exist(Filename, "$shader_test$", "gamemtl.xr"))
        return false;
    IReader* Stream = FS.r_open(Filename);
    if (!Stream)
        return false;
    const bool Valid = Materials.ReadLibrary(*Stream);
    FS.r_close(Stream);
    CEditableObject Actor(Materials);
    if (!Valid || !FS.exist(Filename, "$objects$", "dynamics\\user\\user_shaderball_dinamic__normals.object") ||
        !Actor.Load(Filename) || Actor.Bones().size() != 2)
        return false;

    auto Root = Actor.Bones().front();
    auto Child = Actor.Bones().back();
    if (Root->Parent() || Child->Parent() != Root || Root->children.size() != 1 ||
        Root->children.front() != Child || Root->SelfID != 0 || Child->SelfID != 1)
        return false;
    printf("Actor skeleton: %s -> %s, mass %.3f\n", *Root->Name(), *Child->Name(), Child->mass);
    CSMotion Motion;
    CreateBindMotion(Actor, Motion);
    const Fvector Original = Child->_LTransform().c;
    Motion.BoneMotions().front().envs[ctPositionX]->InsertKey(1.f, Root->_RestOffset().x + 1.f);
    if (!Actor.Evaluate(Motion, 1.f) || !fsimilar(Child->_LTransform().c.x, Original.x + 1.f))
        return false;

    Actor.SMotions().push_back(xr_new<CSMotion>(&Motion));
    Actor.BoneParts().clear();
    Actor.BoneParts().emplace_back();
    auto& Part = Actor.BoneParts().back();
    Part.alias = "body";
    Part.bones.push_back(Root->Name());
    Part.bones.push_back(Child->Name());
    Actor.m_SMotionRefs.clear();
    Actor.m_SMotionRefs.push_back("actors\\test");
    Actor.a_vScale = 1.25f;
    Actor.a_vAdjustMass = TRUE;
    const float Mass = Child->mass;
    Child->mass += 2.f;
    Child->IK_data.friction = 0.25f;
    Actor.Modified();
    if (!Actor.StepHistory(false) || Actor.IsModified() || Actor.Bones().back()->mass != Mass ||
        !Actor.StepHistory(true) || !Actor.IsModified())
        return false;
    string_path Path;
    if (!GetTempFileNameA(Core.ApplicationPath, "obj", 0, Path))
        return false;
    CEditableObject Reopened(Materials);
    const bool Saved = Actor.Save(Path) && !Actor.IsModified() && Reopened.Load(Path);
    if (!DeleteFileA(Path) || !Saved || Reopened.SMotions().empty() ||
        Reopened.BoneParts().size() != 1 || Reopened.BoneParts()[0].bones.size() != 2 ||
        Reopened.BoneParts()[0].alias != "body" || Reopened.m_SMotionRefs.size() != 1 ||
        Reopened.m_SMotionRefs.front() != "actors\\test" ||
        Reopened.a_vScale != 1.25f || !Reopened.a_vAdjustMass)
        return false;
    auto Clip = Reopened.FindSMotionByName("bind");
    if (!Clip || !Reopened.Evaluate(*Clip, 1.f) || Reopened.Bones().size() != 2 ||
        !fsimilar(Reopened.Bones().back()->_LTransform().c.x, Original.x + 1.f))
        return false;
    printf("Actor .object: motion keys, bone partition, OMF reference, scale and undo/redo PASS\n");
    return CheckBoneEditing(Reopened) && CheckActorOMF(Reopened) && CheckActorOGF(Reopened) && Reopened.Bones().size() == 2 &&
        Reopened.Bones().back()->Parent() == Reopened.Bones().front() &&
        Reopened.Bones().back()->mass == Mass + 2.f &&
        Reopened.Bones().back()->IK_data.friction == 0.25f;
}

bool CheckEditorMotions(LPCSTR RelativePath, bool CheckObject)
{
    const DWORD Attributes = GetFileAttributesA(FS.get_path("$objects$")->m_Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD Error = GetLastError();
        if (!strstr(FS.get_path("$objects$")->m_Path, "rawdata_cs\\objects\\") ||
            (Error != ERROR_FILE_NOT_FOUND && Error != ERROR_PATH_NOT_FOUND))
            return false;
        printf("Clear Sky .object checks skipped: source library absent\n");
    }
    else if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY) || !CheckObjectLibrary())
        return false;
    if (CheckObject && (!CheckActorObject() || !CheckScene()))
        return false;
    string_path Filename;
    COMotion Source;
    string_path Resolved;
    if (!FS.exist(Filename, "$sdk_anims$", RelativePath) ||
        !FindObjectMotionFile(Resolved, RelativePath) || stricmp(Filename, Resolved) || !Source.LoadMotion(Resolved) ||
        Source.FPS() <= 0.f || Source.KeyCount() <= 0)
        return false;
    printf("Motion %s: %d position keys, %.2f fps\n", RelativePath, Source.KeyCount(), Source.FPS());

    COMotion Edited(&Source);
    const int Last = Edited.FrameEnd() + 1;
    const float Time = Last / Edited.FPS();
    Fvector Position, Rotation;
    Edited._Evaluate(Time, Position, Rotation);
    Position.x += 1.f;
    Edited.CreateKey(Time, Position, Rotation);
    if (Edited.KeyCount() != Source.KeyCount() + 1)
        return false;
    Edited.SetParam(Edited.FrameStart(), Last, Edited.FPS());

    // Build a root motion track from the six curves of this actual asset.
    CSMotion Clip;
    Clip.SetParam(Edited.FrameStart(), Last, Edited.FPS());
    Clip.SetName("camera");
    Clip.add_empty_motion("root");
    auto& Root = Clip.BoneMotions().front();
    for (int Channel = 0; Channel < ctMaxChannel; ++Channel)
    {
        xr_delete(Root.envs[Channel]);
        Root.envs[Channel] = xr_new<CEnvelope>(Edited.Envelope(EChannelType(Channel)));
    }
    Clip.marks.resize(1);
    Clip.marks.front().name = "end";
    Clip.marks.front().intervals.emplace_back(Time - 1.f / Edited.FPS(), Time);
    CSMotion Copy(&Clip);
    auto Bone = Copy.FindBoneMotion("root");
    if (!Bone || Copy.marks.size() != 1 || Bone->m_Flags.get() != Root.m_Flags.get())
        return false;
    Root.envs[ctPositionX]->DeleteKey(Time);
    if (Bone->envs[ctPositionX]->keys.size() != Edited.KeyCount())
        return false;

    string_path Path;
    if (!GetTempFileNameA(Core.ApplicationPath, "skl", 0, Path))
        return false;
    Copy.SaveMotion(Path);
    CSMotion Restored;
    const bool Read = Restored.LoadMotion(Path);
    if (!DeleteFileA(Path) || !Read || !Restored.FindBoneMotion("root") ||
        Restored.marks.size() != 1 || Restored.marks[0].intervals.size() != 1 ||
        Restored.marks[0].intervals.front().second != Time)
        return false;
    Fvector Output, Angles;
    Restored._Evaluate(0, Time, Output, Angles);
    if (!Output.similar(Position) || !Angles.similar(Rotation))
        return false;
    Edited.DeleteKey(Time);
    return Edited.KeyCount() == Source.KeyCount();
}
