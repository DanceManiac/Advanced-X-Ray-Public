// Roman-n/HybridXRay e9e52c53: CustomObject.cpp, SceneObjectIO.cpp, SceneIO.cpp.
#include "../../xrECore/Editor/EditObject.h"
#include "Scene.h"
#include "../../xrECore/Editor/pick_defs.h"

bool EScene::Render(CEditorRenderDevice& Renderer) const
{
    bool Complete = true;
    for (const auto& Object : Instances)
        if (!Object.Model || !Object.Model->Render(Renderer, Object.Transform(),
            Object.Overrides.empty() ? nullptr : &Object.Overrides))
            Complete = false;
    return Complete;
}

bool EScene::RayPick(float& Distance, const Fvector& Start, const Fvector& Direction, SRayPickInfo* Info) const
{
    if (PickSceneObject)
        return PickSceneObject(Distance, Start, Direction, Info);
    bool Hit = false;
    for (const auto& Object : Instances)
    {
        Fmatrix Inverse;
        if (Object.Model && Inverse.invert_b(Object.Transform()) &&
            Object.Model->RayPick(Distance, Start, Direction, Inverse, Info))
        {
            if (Info)
                Info->s_obj = &Object;
            Hit = true;
        }
    }
    return Hit;
}

static constexpr u32 CUSTOMOBJECT_CHUNK_TRANSFORM = 0xF903;
static constexpr u32 CUSTOMOBJECT_CHUNK_NAME = 0xF907;

Fmatrix CSceneObjectData::Transform() const
{
    Fmatrix R, S, P, RP, Result;
    R.setXYZi(-Rotation.x, -Rotation.y, -Rotation.z);
    S.scale(Scale);
    P.translate(Position);
    RP.mul(P, R);
    Result.mul(RP, S);
    return Result;
}

bool CSceneObjectData::LoadLTX(CInifile& Ini, LPCSTR Id)
{
    for (LPCSTR Field : {"name", "position", "rotation", "scale"})
        if (!Ini.line_exist(Id, Field))
            return false;
    CommonFlags = Ini.line_exist(Id, "co_flags") ? Ini.r_u32(Id, "co_flags") : 0;
    Section = Id;
    Name = Ini.r_string(Id, "name");
    Position = Ini.r_fvector3(Id, "position");
    Rotation = Ini.r_fvector3(Id, "rotation");
    Scale = Ini.r_fvector3(Id, "scale");
    return Name.size() && _valid(Position) && _valid(Rotation) && _valid(Scale);
}

bool CSceneObjectData::LoadStream(IReader& Body)
{
    if (!Body.find_chunk(CUSTOMOBJECT_CHUNK_NAME))
        return false;
    Body.r_stringZ(Name);
    Position.set(0, 0, 0);
    Rotation.set(0, 0, 0);
    Scale.set(1, 1, 1);
    if (const auto Size = Body.find_chunk(CUSTOMOBJECT_CHUNK_TRANSFORM))
    {
        if (Size != 3 * sizeof(Fvector))
            return false;
        Body.r_fvector3(Position);
        Body.r_fvector3(Rotation);
        Body.r_fvector3(Scale);
    }
    return Name.size() && _valid(Position) && _valid(Rotation) && _valid(Scale);
}

EScene::~EScene()
{
    for (auto& Entry : Objects)
        xr_delete(Entry.second);
}

// The scene owns the shared library in AXR. Preserve the address referenced by
// placements and rebind the live tools after replacing the document's mesh storage.
bool EScene::ReloadModel(CEditableObject* Object, LPCSTR Filename)
{
    if (Object->IsModified())
        return false;
    CEditableObject Candidate(Materials);
    if (!Candidate.Load(Filename))
        return false;
    for (const auto& Instance : Instances)
    {
        if (Instance.Model != Object)
            continue;
        auto Test = Instance;
        Test.Model = &Candidate;
        if (!Test.ResolveSurfaces())
            return false;
    }
    if (!Object->Load(Filename))
        return false;
    for (auto& Instance : Instances)
        if (Instance.Model == Object)
            Instance.ResolveSurfaces();
    return true;
}

bool EScene::ReloadObjects()
{
    if (locked())
        return false;
    if (CommitSceneObjects)
        CommitSceneObjects();
    bool Complete = true;
    for (auto& Entry : Objects)
    {
        if (!Entry.second)
            continue;
        const xr_string Filename = Entry.second->GetName();
        if (!ReloadModel(Entry.second, Filename.c_str()))
        {
            Msg("! SDK cannot reload '%s'", Filename.c_str());
            Complete = false;
        }
    }
    if (RestoreSceneObjects)
        RestoreSceneObjects();
    return Complete;
}

bool EScene::ReloadObject(LPCSTR Filename)
{
    string_path Full, Current;
    const DWORD Size = GetFullPathNameA(Filename, sizeof(Full), Full, nullptr);
    if (!Size || Size >= sizeof(Full) || locked())
        return false;
    for (const auto& Entry : Objects)
    {
        auto* Object = Entry.second;
        if (!Object)
            continue;
        const DWORD Length = GetFullPathNameA(Object->GetName(), sizeof(Current), Current, nullptr);
        if (!Length || Length >= sizeof(Current) || stricmp(Full, Current))
            continue;
        if (CommitSceneObjects)
            CommitSceneObjects();
        if (!ReloadModel(Object, Full))
            return false;
        if (RestoreSceneObjects)
            RestoreSceneObjects();
        return true;
    }
    return true; // An actor may also be saved outside the current level.
}

bool EScene::ResolveModels()
{
    for (auto& Item : Instances)
    {
        if (!ResolveModel(Item))
        {
            Msg("! SDK: cannot load model '%s' for scene object '%s'", *Item.Reference, *Item.Name);
            return false;
        }
        if (!Item.Source.size())
        {
            Item.Template = u32(Templates.size());
            Templates.push_back({ Item, {} });
        }
        Templates[Item.Template].Object = Item;
    }
    return true;
}

bool EScene::ResolveModel(CSceneObjectData& Item)
{
    xr_string Name(*Item.Reference);
    if (Name.empty() || Name.find(':') != xr_string::npos || Name.front() == '/' ||
        Name.front() == '\\' || Name.find("..") != xr_string::npos || Name.size() > 1023)
        return false;
    std::replace(Name.begin(), Name.end(), '/', '\\');
    xr_strlwr(Name);
    if (Name.size() < 7 || Name.substr(Name.size() - 7) != ".object")
        Name += ".object";
    auto& Model = Objects[Name];
    if (!Model)
    {
        string_path Path;
        if (xr_strlen(FS.get_path("$objects$")->m_Path) + Name.size() >= sizeof(Path) ||
            !FS.exist(Path, "$objects$", Name.c_str()))
            return false;
        Model = xr_new<CEditableObject>(std::ref(Materials));
        if (!Model->Load(Path))
        {
            xr_delete(Model);
            return false;
        }
    }
    Item.Model = Model;
    return Item.ResolveSurfaces();
}

template<typename List>
static bool UniqueLayerName(LPCSTR Name, const List& Items)
{
    if (!Name || !*Name || xr_strlen(Name) >= 128 || strpbrk(Name, " \t\r\n;=[]\"/"))
        return false;
    for (const auto& Item : Items)
        if (!stricmp(Name, *Item.Name))
            return false;
    return true;
}

bool EScene::ValidatePortals() const
{
    auto Exists = [this](const shared_str& Name)
    {
        for (const auto& Sector : Sectors.Items())
            if (!stricmp(*Sector.Name, *Name))
                return true;
        return false;
    };
    for (const auto& Portal : Portals.Items())
        if (!Exists(Portal.m_SectorFront) || !Exists(Portal.m_SectorBack) ||
            !stricmp(*Portal.m_SectorFront, *Portal.m_SectorBack))
            return false;
    return true;
}

bool EScene::StepSectors(bool Forward)
{
    if (!Sectors.StepHistory(Forward))
        return false;
    if (ValidatePortals())
        return true;
    Sectors.StepHistory(!Forward);
    Msg("! SDK: sector still referenced by a portal");
    return false;
}

bool EScene::SplitSector(size_t Sector, size_t Mesh, LPCSTR Name)
{
    auto& Items = Sectors.Items();
    if (!UniqueLayerName(Name, Items) || Sector >= Items.size() || Items[Sector].sector_items.size() < 2 ||
        Mesh >= Items[Sector].sector_items.size())
        return false;
    CSectorData Next;
    Next.Name = Name;
    Next.Position.set(0, 0, 0);
    Next.Rotation.set(0, 0, 0);
    Next.Scale.set(1, 1, 1);
    Next.Version = Items[Sector].Version;
    Next.sector_color = Items[Sector].sector_color;
    auto& Source = Items[Sector].sector_items;
    Next.sector_items.push_back(Source[Mesh]);
    Source.erase(Source.begin() + Mesh);
    Items.push_back(std::move(Next));
    Sectors.Modified();
    return true;
}

bool EScene::MoveMesh(size_t Sector, size_t Mesh, size_t Target)
{
    auto& Items = Sectors.Items();
    if (Sector >= Items.size() || Target >= Items.size() || Sector == Target)
        return false;
    auto& Source = Items[Sector].sector_items;
    auto& Dest = Items[Target].sector_items;
    if (Source.size() < 2 || Mesh >= Source.size())
        return false;
    for (const auto& Item : Dest)
        if (Item.Object == Source[Mesh].Object && Item.Mesh == Source[Mesh].Mesh)
            return false;
    Dest.push_back(Source[Mesh]);
    Source.erase(Source.begin() + Mesh);
    Sectors.Modified();
    return true;
}

bool CPortalData::ValidContour(const xr_vector<Fvector>& Vertices)
{
    if (Vertices.size() < 3)
        return false;
    for (const auto& V : Vertices)
        if (!_valid(V))
            return false;
    Fvector A, B, Normal;
    A.sub(Vertices[1], Vertices[0]);
    B.sub(Vertices[2], Vertices[0]);
    Normal.crossproduct(A, B);
    if (Normal.square_magnitude() < EPS_S)
        return false;
    Normal.normalize();
    for (u32 i = 0; i < Vertices.size(); ++i)
    {
        const auto& V = Vertices[i];
        Fvector Edge;
        Edge.sub(V, Vertices[0]);
        if (_abs(Edge.dotproduct(Normal)) > EPS_L)
            return false;
        A.sub(Vertices[(i + 1) % Vertices.size()], V);
        B.sub(Vertices[(i + 2) % Vertices.size()], V);
        Edge.crossproduct(A, B);
        if (Edge.dotproduct(Normal) <= EPS_S)
            return false;
    }
    return true;
}

bool EScene::AddPortal(size_t Front, size_t Back, LPCSTR Name, const xr_vector<Fvector>& Vertices)
{
    auto& Items = Sectors.Items();
    if (!Portals.Available() || Front >= Items.size() || Back >= Items.size() || Front == Back ||
        !UniqueLayerName(Name, Portals.Items()) || Vertices.size() < 3 || Items[Front].Name.size() > 255 ||
        Items[Back].Name.size() > 255)
        return false;
    if (!CPortalData::ValidContour(Vertices))
        return false;
    auto& Portal = Portals.Items().emplace_back();
    Portal.Name = Name;
    Portal.Position.set(0, 0, 0);
    Portal.Rotation.set(0, 0, 0);
    Portal.Scale.set(1, 1, 1);
    Portal.m_SectorFront = Items[Front].Name;
    Portal.m_SectorBack = Items[Back].Name;
    Portal.m_Vertices = Vertices;
    Portals.Modified();
    return true;
}

void EScene::SwapDocument(EScene& Next)
{
    std::swap(Shapes, Next.Shapes);
    std::swap(Effects, Next.Effects);
    std::swap(Sources, Next.Sources);
    std::swap(Zones, Next.Zones);
    std::swap(Groups, Next.Groups);
    std::swap(Fog, Next.Fog);
    std::swap(Wallmarks, Next.Wallmarks);
    std::swap(Details, Next.Details);
    std::swap(Sectors, Next.Sectors);
    std::swap(Portals, Next.Portals);
    std::swap(Lights, Next.Lights);
    std::swap(AIMap, Next.AIMap);
    std::swap(Glows, Next.Glows);
    std::swap(Spawns, Next.Spawns);
    std::swap(Routes, Next.Routes);
    Objects.swap(Next.Objects);
    std::swap(Document, Next.Document);
    FileName.swap(Next.FileName);
    std::swap(m_LevelOp, Next.m_LevelOp);
    Instances.swap(Next.Instances);
    Templates.swap(Next.Templates);
    SavedParts.swap(Next.SavedParts);
}

void EScene::MarkLoaded()
{
    m_RTFlags.zero();
    SavedOptions = m_LevelOp;
    for (const auto& Part : SavedParts)
        MarkPartSaved(Part.first.c_str());
    History.Clear();
    Modified();
    History.MarkSaved();
}

void EScene::Install(EScene& Next)
{
    m_ESO_SnapObjects.clear();
    SwapDocument(Next);
    MarkLoaded();
    if (RestoreSceneObjects)
        RestoreSceneObjects();
}

bool EScene::Load(LPCSTR Map, SDKSourceReport& Report)
{
    EScene Next(Materials);
    if (!SDKProject::ReadSources(Map, Report, true, nullptr, &Next) || !Next.ResolveModels())
        return false;
    Next.FileName = Map;
    if (Report.IsLtx)
    {
        CInifile Project(Map);
        const xr_string Name(Map);
        const xr_string Base = Name.substr(0, Name.find_last_of('.')) + "\\";
        auto ReadPart = [&](LPCSTR File, auto& Layer)
        {
            auto Path = Base + File;
            if (!FS.exist(Path.c_str()) || Layer.Load(Path.c_str(), &Project))
                return true;
            Msg("! SDK: cannot load %s", Path.c_str());
            return false;
        };
        const auto DetailFile = Base + "detail_object.part";
        if (FS.exist(DetailFile.c_str()) &&
            !Next.Details.Load(DetailFile.c_str(), &Project, OBJCLASS_DO, ValidateDetailPart))
            return false;
        const auto WallmarkFile = Base + "wallmark.part";
        if (FS.exist(WallmarkFile.c_str()) &&
            !Next.Wallmarks.Load(WallmarkFile.c_str(), &Project, OBJCLASS_WM, ValidateWallmarkPart))
            return false;
        if (!ReadPart("light.part", Next.Lights) || !ReadPart("glow.part", Next.Glows) ||
            !ReadPart("way.part", Next.Routes) || !ReadPart("spawn.part", Next.Spawns) ||
            !ReadPart("sector.part", Next.Sectors) || !ReadPart("portal.part", Next.Portals) ||
            !ReadPart("shape.part", Next.Shapes) ||
            !ReadPart("ps.part", Next.Effects) ||
            !ReadPart("sound_src.part", Next.Sources) ||
            !ReadPart("sound_env.part", Next.Zones) ||
            !ReadPart("group.part", Next.Groups) || !ReadPart("fog_volume.part", Next.Fog) ||
            !Next.ValidatePortals() || !ReadPart("ai_map.part", Next.AIMap))
            return false;
    }
    else
    {
        const xr_string Name(Map);
        const xr_string Base = Name.substr(0, Name.find_last_of('.')) + "\\";
        IReader* Project = FS.r_open(Map);
        if (!Project)
            return false;
        const auto LoadBinary = [&](LPCSTR File, CBinaryScenePart& Layer, u32 ClassID, bool (*Validate)(IReader&))
        {
            const xr_string Path = Base + File;
            const bool Embedded = Project->find_chunk(0x8000 + ClassID) != 0;
            if ((!Embedded && !FS.exist(Path.c_str())) || Layer.Load(Embedded ? Map : Path.c_str(), *Project, ClassID, Validate))
                return true;
            Msg("! SDK: cannot read layer '%s' in '%s'", File, Map);
            return false;
        };
        const xr_string AIFile = Project->find_chunk(0x8000 + OBJCLASS_AIMAP) ? xr_string(Map) : Base + "ai_map.part";
        const bool HasNavigation = !FS.exist(AIFile.c_str()) || Next.AIMap.Load(AIFile.c_str(), nullptr, Next.Document.Guid);
        if (!HasNavigation)
            Msg("! SDK: cannot read navigation in '%s'", AIFile.c_str());
        const bool Complete = HasNavigation &&
            LoadBinary("detail_object.part", Next.Details, OBJCLASS_DO, ValidateDetailPart) &&
            LoadBinary("wallmark.part", Next.Wallmarks, OBJCLASS_WM, ValidateWallmarkPart);
        FS.r_close(Project);
        if (!Complete)
            return false;
    }
    Install(Next);
    return true;
}

bool EScene::LoadObjectLayer(LPCSTR Path)
{
    if (!Path || !*Path || !FS.path_exist("$objects$"))
        return false;
    EScene Next(Materials);
    if (!Next.ReadLayer(Path) || !Next.ResolveModels())
        return false;
    Install(Next);
    return true;
}

// LevelEditor/Editor/Scene/SceneUtil.cpp and Entry/StaticObject/SceneObjectIO.cpp.
void EScene::GenObjectName(CSceneObjectData& Item)
{
    const shared_str Prefix = Item.Name;
    for (u32 i = 0; !UniqueLayerName(*Item.Name, Instances); ++i)
    {
        string256 Name;
        xr_sprintf(Name, "%s_%02u", *Prefix, i);
        Item.Name = Name;
    }
}

bool EScene::AppendObject(LPCSTR Source, LPCSTR Reference, const Fvector& Position)
{
    if (!Source || SavedParts.find(Source) == SavedParts.end() || !Reference || !*Reference ||
        xr_strlen(Reference) > 110 || strpbrk(Reference, " \t\r\n;=[]\"/") || !_valid(Position))
        return false;
    CSceneObjectData Item;
    Item.Source = Source;
    Item.Reference = Item.Name = Reference;
    Item.Position = Position;
    Item.Rotation.set(0, 0, 0);
    Item.Scale.set(1, 1, 1);
    if (!ResolveModel(Item))
        return false;
    GenObjectName(Item);
    Item.Template = u32(Templates.size());
    Templates.push_back({ Item, {} });
    Instances.push_back(Item);
    Modified();
    return true;
}

bool EScene::DuplicateObject(size_t Index)
{
    if (Index >= Instances.size())
        return false;
    auto Copy = Instances[Index];
    if (!Copy.Source.size() || !Copy.Name.size() || Copy.Name.size() > 110 ||
        strpbrk(*Copy.Name, " \t\r\n;=[]\"/"))
        return false;
    GenObjectName(Copy);
    Instances.push_back(Copy);
    Modified();
    return true;
}

bool EScene::CanRemove(const CSceneObjectData& Item) const
{
    for (const auto& Sector : Sectors.Items())
        for (const auto& Mesh : Sector.sector_items)
            if (!stricmp(*Mesh.Object, *Item.Name))
                return false;
    return true;
}

bool EScene::RemoveObject(size_t Index)
{
    if (Index >= Instances.size() || !Instances[Index].Source.size() || !CanRemove(Instances[Index]) ||
        Instances[Index].Model->IsModified())
        return false;
    Instances.erase(Instances.begin() + Index);
    Modified();
    return true;
}

bool EScene::SaveObjectLayer(LPCSTR Source, LPCSTR Output)
{
    if (!Source || !*Source || !Output || !*Output || SavedParts.find(Source) == SavedParts.end())
        return false;
    CommitTransform();
    CInifile Ini(Source, FALSE, TRUE, FALSE);
    Ini.set_override_names(TRUE);
    if (!Ini.line_exist("main", "objects_count"))
        return false;
    auto& Sections = Ini.sections();
    auto End = std::remove_if(Sections.begin(), Sections.end(), [](CInifile::Sect* Entry)
    {
        u32 Index;
        char Tail;
        if (sscanf(*Entry->Name, "object_%u%c", &Index, &Tail) != 1)
            return false;
        xr_delete(Entry);
        return true;
    });
    Sections.erase(End, Sections.end());
    u32 Count = 0;
    for (const auto& Item : Instances)
    {
        if (!Item.Source.size() || stricmp(*Item.Source, Source))
            continue;
        string64 Id;
        xr_sprintf(Id, "object_%u", Count++);
        const auto& Fields = Templates[Item.Template].Fields;
        Ini.w_u32(Id, "clsid", 2);
        if (!Fields.empty())
        {
            auto& Target = Ini.r_section(Id);
            Target.Data = Fields;
            Target.Ordered_Data = Fields;
        }
        else
        {
            Ini.w_u32(Id, "co_flags", 0);
            Ini.w_u32(Id, "flags", 0);
            Ini.w_u32(Id, "version", 0x12);
            Ini.w_string(Id, "reference_name", *Item.Reference);
        }
        Ini.w_string(Id, "reference_name", *Item.Reference);
        Ini.w_u32(Id, "co_flags", Item.CommonFlags);
        Item.SaveSurfaces(Ini, Id);
        Ini.w_string(Id, "name", *Item.Name);
        Ini.w_fvector3(Id, "position", Item.Position);
        Ini.w_fvector3(Id, "rotation", Item.Rotation);
        Ini.w_fvector3(Id, "scale", Item.Scale);
    }
    Ini.w_u32("main", "objects_count", Count);
    CMemoryWriter Data;
    Ini.save_as(Data);
    if (!Data.save_to(Output))
        return false;
    MarkPartSaved(Source);
    UpdateDirty();
    return true;
}

bool EScene::SetTransform(size_t Index, const Fvector& Position, const Fvector& Rotation, const Fvector& Scale, bool Commit)
{
    if (Index >= Instances.size() || !_valid(Position) || !_valid(Rotation) || !_valid(Scale) ||
        fis_zero(Scale.x) || fis_zero(Scale.y) || fis_zero(Scale.z))
        return false;
    auto& Item = Instances[Index];
    Item.Position = Position;
    Item.Rotation = Rotation;
    Item.Scale = Scale;
    History.Pending = true;
    if (Commit)
        CommitTransform();
    return true;
}

bool EScene::SetSurfaceTexture(size_t Index, size_t Surface, LPCSTR Texture)
{
    if (Index >= Instances.size() || !Texture || !*Texture || xr_strlen(Texture) > 253 ||
        strpbrk(Texture, "\"\r\n;") || !Instances[Index].Source.size())
        return false;
    auto& Item = Instances[Index];
    if (!Item.Model || Surface >= Item.Model->Surfaces().size())
        return false;
    if (Item.Overrides.empty())
        Item.Overrides = Item.Model->Surfaces();
    Item.Overrides[Surface].Texture = Texture;
    Item.Flags |= CSceneObjectData::flUseSurface;
    Modified();
    return true;
}

void EScene::CommitTransform()
{
    if (History.Pending)
        Modified();
}

void EScene::Snapshot(CMemoryWriter& Data, LPCSTR Source) const
{
    for (const auto& Item : Instances)
    {
        if (Source && (!Item.Source.size() || stricmp(*Item.Source, Source)))
            continue;
        Data.w_u32(Item.Template);
        Data.w_stringZ(Item.Name);
        Data.w_stringZ(Item.Reference);
        Data.w_u32(Item.CommonFlags);
        Data.w_u32(Item.Flags);
        Item.WriteSurfaceList(Data);
        Data.w_fvector3(Item.Position);
        Data.w_fvector3(Item.Rotation);
        Data.w_fvector3(Item.Scale);
    }
}

void EScene::MarkPartSaved(LPCSTR Source)
{
    CMemoryWriter Data;
    Snapshot(Data, Source);
    auto& Bytes = SavedParts[Source];
    Bytes.resize(Data.size());
    if (!Bytes.empty())
        memcpy(Bytes.data(), Data.pointer(), Bytes.size());
}

void EScene::UpdateDirty()
{
    PlacementsChanged = false;
    for (const auto& Part : SavedParts)
    {
        CMemoryWriter Data;
        Snapshot(Data, Part.first.c_str());
        const auto& Bytes = Part.second;
        if (Bytes.size() != Data.size() || (Data.size() && memcmp(Bytes.data(), Data.pointer(), Data.size())))
        {
            PlacementsChanged = true;
            break;
        }
    }
}

void EScene::UndoSave()
{
    if (locked())
        return;
    if (CommitSceneObjects)
        CommitSceneObjects();
    Modified();
}

void EScene::WriteLayerHistory(IWriter& Data)
{
    VisitHistoryLayers([&](auto& Layer)
    {
        Layer.WriteRevisions(Data);
        return true;
    });
}

bool EScene::ReadLayerHistory(IReader& Data)
{
    return VisitHistoryLayers([&](auto& Layer) { return Layer.ReadRevisions(Data); });
}

void EScene::Modified()
{
    m_RTFlags.set(flIsBuildedCForm | flIsBuildedAIMap | flIsBuildedGameGraph, FALSE);
    m_cfrom_builder.clear();
    m_level_graph.reset();
    m_game_graph.reset();
    CMemoryWriter Data;
    m_LevelOp.SaveHistory(Data);
    WriteLayerHistory(Data);
    Snapshot(Data, nullptr);
    History.Push(Data, 64);
    UpdateDirty();
}

bool EScene::StepHistory(bool Forward)
{
    CommitTransform();
    return History.Step(Forward, [this](IReader& Data)
    {
        st_LevelOptions Options;
        Options.ReadHistory(Data);
        const auto PartOffset = Data.tell();
        const bool Valid = VisitHistoryLayers([&](auto& Layer)
        {
            const u32 Count = Layer.PartCount();
            if (Data.elapsed() < sizeof(u32) || Data.r_u32() != Count || Count > Data.elapsed() / sizeof(u64))
                return false;
            Data.advance(Count * sizeof(u64));
            return true;
        });
        if (!Valid)
            return false;
        xr_vector<CSceneObjectData> Next;
        while (!Data.eof())
        {
            u32 Index = Data.r_u32();
            if (Index >= Templates.size())
                return false;
            auto& Item = Next.emplace_back(Templates[Index].Object);
            Data.r_stringZ(Item.Name);
            Data.r_stringZ(Item.Reference);
            Item.CommonFlags = Data.r_u32();
            Item.Flags = Data.r_u32();
            if (!Item.ReadSurfaceList(Data) || !ResolveModel(Item))
                return false;
            Data.r_fvector3(Item.Position);
            Data.r_fvector3(Item.Rotation);
            Data.r_fvector3(Item.Scale);
        }
        for (const auto& Current : Instances)
            if ((!CanRemove(Current) || Current.Model->IsModified()) &&
                std::none_of(Next.begin(), Next.end(), [&](const CSceneObjectData& Item) { return Item.Name == Current.Name; }))
                return false;
        Data.seek(PartOffset);
        CMemoryWriter Previous;
        WriteLayerHistory(Previous);
        if (!ReadLayerHistory(Data))
        {
            IReader Rollback(Previous.pointer(), Previous.tell());
            if (!ReadLayerHistory(Rollback))
                Msg("! Cannot restore the previous level layer revisions");
            return false;
        }
        Instances.swap(Next);
        m_RTFlags.set(flIsBuildedCForm | flIsBuildedAIMap | flIsBuildedGameGraph, FALSE);
        m_cfrom_builder.clear();
        m_level_graph.reset();
        m_game_graph.reset();
        m_LevelOp = Options;
        UpdateDirty();
        if (RestoreSceneObjects)
            RestoreSceneObjects();
        return true;
    });
}
