// Source: Roman-n/HybridXRay e9e52c53 LevelEditor SceneIO.cpp and
// SceneObjectIO.cpp, including the unified editor's source checks.
// Keep the serialized identifiers used by the original Level Editor.
#include "../../../xrCore/xrCore.h"
#include "Scene.h"

static constexpr u32 CURRENT_FILE_VERSION = 5;
static constexpr u32 CHUNK_VERSION = 0x9df3;
static constexpr u32 CHUNK_LEVELOP = 0x7711;
static constexpr u32 CHUNK_OBJECT_CLASS = 0x7703;
static constexpr u32 CHUNK_OBJECT_LIST = 0x7708;
static constexpr u32 CHUNK_TOOLS_DATA = 0x8000;
static constexpr u32 CHUNK_OBJECT_BODY = 0x7777;
static_assert(OBJCLASS_SCENEOBJECT == 2);
static constexpr u32 CHUNK_OBJECTS = 3;
static constexpr u32 SCENEOBJ_CHUNK_VERSION = 0x0900;
static constexpr u32 SCENEOBJ_CHUNK_REFERENCE = 0x0902;

static constexpr u32 CHUNK_CAMERA = 0x7709;
static constexpr u32 CHUNK_SNAPOBJECTS = 0x7710;
static constexpr u32 CHUNK_LEVEL_TAG = 0x7777;
static constexpr u32 CHUNK_TOOLS_GUID = 0x7000;

bool SLevelDocument::Read(CInifile& Ini)
{
    *this = SLevelDocument();
    if (Ini.line_exist("guid", "guid_g0") != Ini.line_exist("guid", "guid_g1"))
        return false;
    if (Ini.line_exist("guid", "guid_g0"))
    {
        Guid[0] = Ini.r_u64("guid", "guid_g0");
        Guid[1] = Ini.r_u64("guid", "guid_g1");
    }
    if (Ini.line_exist("level_tag", "owner"))
        Owner = Ini.r_string("level_tag", "owner");
    if (Ini.line_exist("level_tag", "create_time"))
        Created = Ini.r_u32("level_tag", "create_time");
    if (Ini.line_exist("camera", "hpb") && Ini.line_exist("camera", "pos"))
    {
        HPB = Ini.r_fvector3("camera", "hpb");
        Position = Ini.r_fvector3("camera", "pos");
        if (!_valid(HPB) || !_valid(Position))
            return false;
        HasCamera = true;
    }
    if (Ini.section_exist("snap_objects"))
        for (const auto& Entry : Ini.r_section("snap_objects").Data)
            SnapObjects.emplace_back(*Entry.first);
    return true;
}

bool SLevelDocument::Read(IReader& File)
{
    *this = SLevelDocument();
    File.seek(0);
    while (File.elapsed())
    {
        if (File.elapsed() < 8)
            return false;
        const u32 ID = File.r_u32();
        const u32 Size = File.r_u32();
        if (Size > u32(File.elapsed()))
            return false;
        IReader Body(File.pointer(), Size);
        File.advance(Size);
        switch (ID)
        {
        case CHUNK_TOOLS_GUID:
            if (Size != sizeof(Guid))
                return false;
            Body.r(Guid, sizeof(Guid));
            break;
        case CHUNK_LEVEL_TAG:
            if (!memchr(Body.pointer(), 0, Size))
                return false;
            Body.r_stringZ(Owner);
            LegacyTime = Body.elapsed() == sizeof(u32);
            if (!LegacyTime && Body.elapsed() != sizeof(u64))
                return false;
            Created = LegacyTime ? Body.r_u32() : Body.r_u64();
            break;
        case CHUNK_CAMERA:
            if (Size != 2 * sizeof(Fvector))
                return false;
            Body.r_fvector3(HPB);
            Body.r_fvector3(Position);
            if (!_valid(HPB) || !_valid(Position))
                return false;
            HasCamera = true;
            break;
        case CHUNK_SNAPOBJECTS:
        {
            if (Size < sizeof(u32))
                return false;
            const u32 Count = Body.r_u32();
            for (u32 Index = 0; Index < Count; ++Index)
            {
                if (!Body.elapsed() || !memchr(Body.pointer(), 0, Body.elapsed()))
                    return false;
                Body.r_stringZ(SnapObjects.emplace_back());
            }
            if (Body.elapsed())
                return false;
            break;
        }
        }
    }
    File.seek(0);
    return true;
}

void SLevelDocument::SaveGuid(CInifile& Ini) const
{
    Ini.w_u64("guid", "guid_g0", Guid[0]);
    Ini.w_u64("guid", "guid_g1", Guid[1]);
}

void SLevelDocument::SaveLTX(CInifile& Ini, st_LevelOptions& Options) const
{
    Ini.w_u32("version", "value", CURRENT_FILE_VERSION);
    Options.SaveLTX(Ini);
    SaveGuid(Ini);
    Ini.w_string("level_tag", "owner", Owner.c_str());
    Ini.w_u32("level_tag", "create_time", u32(Created));
    if (HasCamera)
    {
        Ini.w_fvector3("camera", "hpb", HPB);
        Ini.w_fvector3("camera", "pos", Position);
    }
    for (const auto& Name : SnapObjects)
        Ini.w_string("snap_objects", Name.c_str(), nullptr);
}

void SLevelDocument::Save(IWriter& File, st_LevelOptions& Options) const
{
    File.open_chunk(CHUNK_VERSION);
    File.w_u32(CURRENT_FILE_VERSION);
    File.close_chunk();
    File.open_chunk(CHUNK_LEVELOP);
    Options.Save(File);
    File.close_chunk();
    File.open_chunk(CHUNK_TOOLS_GUID);
    File.w(Guid, sizeof(Guid));
    File.close_chunk();
    File.open_chunk(CHUNK_LEVEL_TAG);
    File.w_stringZ(Owner.c_str());
    if (LegacyTime)
        File.w_u32(u32(Created));
    else
        File.w_u64(Created);
    File.close_chunk();
    if (HasCamera)
    {
        File.open_chunk(CHUNK_CAMERA);
        File.w_fvector3(HPB);
        File.w_fvector3(Position);
        File.close_chunk();
    }
    File.open_chunk(CHUNK_SNAPOBJECTS);
    File.w_u32(u32(SnapObjects.size()));
    for (const auto& Name : SnapObjects)
        File.w_stringZ(Name.c_str());
    File.close_chunk();
}

bool CSceneObjectData::ReadReference(IReader& F, u16& Version, string1024& Name)
{
    if (F.find_chunk(SCENEOBJ_CHUNK_VERSION) != sizeof(Version))
        return false;
    Version = F.r_u16();
    const u32 Size = F.find_chunk(SCENEOBJ_CHUNK_REFERENCE);
    const u32 Prefix = Version <= 0x0011 ? 2 * sizeof(u32) : 0;
    if (Size <= Prefix || Size > u32(F.elapsed()) || Size - Prefix > sizeof(Name))
        return false;
    F.advance(Prefix);
    if (!memchr(F.pointer(), 0, Size - Prefix))
        return false;
    F.r_stringZ(Name, sizeof(Name));
    return Name[0] != 0;
}

static xr_string ObjectFile(const xr_string& Name)
{
    const auto Dot = Name.find_last_of('.');
    const auto Slash = Name.find_last_of("\\/");
    if (Dot != xr_string::npos && (Slash == xr_string::npos || Dot > Slash))
        return Name.substr(0, Dot) + ".object";
    return Name + ".object";
}

static bool ReadObjectLayer(LPCSTR Part, EScene* Scene, xr_set<xr_string>& Names, u32& Instances)
{
    CInifile Ini(Part);
    if (!Ini.line_exist("main", "objects_count"))
        return false;
    const u32 Count = Ini.r_u32("main", "objects_count");
    for (u32 I = 0; I < Count; ++I)
    {
        string64 Section;
        xr_sprintf(Section, "object_%u", I);
        if (!Ini.line_exist(Section, "reference_name"))
            return false;
        LPCSTR Name = Ini.r_string(Section, "reference_name");
        if (!Name || !*Name)
            return false;
        if (Scene)
        {
            if (!Scene->AppendPlacement(Ini, Section, Part, Name))
                return false;
        }
        Names.insert(Name);
        ++Instances;
    }
    return true;
}

bool EScene::AppendPlacement(CInifile& Ini, LPCSTR Section, LPCSTR Source, LPCSTR Name)
{
    CSceneObjectData Object;
    Object.Reference = Name;
    Object.Source = Source;
    if (!Object.LoadLTX(Ini, Section) || !Object.LoadSurfaces(Ini, Section))
        return false;
    Object.Template = u32(Templates.size());
    Templates.push_back({ Object, Ini.r_section(Section).Data });
    Instances.push_back(Object);
    return true;
}

bool EScene::ReadLayer(LPCSTR Path)
{
    xr_set<xr_string> Names;
    u32 Count = 0;
    SavedParts[Path];
    return ReadObjectLayer(Path, this, Names, Count);
}

bool SDKProject::CheckLevelSources(LPCSTR MapName, SDKSourceReport& Report,
    bool External, const char* (*Substitute)(const char*))
{
    return ReadSources(MapName, Report, External, Substitute, nullptr);
}

bool SDKProject::ReadSources(LPCSTR MapName, SDKSourceReport& Report,
    bool External, const char* (*Substitute)(const char*), EScene* Scene)
{
    Report = {};
    if (!xr_FS || !MapName || !*MapName || !FS.path_exist("$objects$"))
        return false;
    IReader* File = FS.r_open(MapName);
    if (!File)
        return false;

    xr_set<xr_string> Names;
    u32 Instances = 0;
    auto ReadObjects = [&](IReader& Layer, u32 Chunk)
    {
        IReader* List = Layer.open_chunk(Chunk);
        if (!List)
            return true;
        bool Valid = true;
        u32 Id;
        for (IReader* Item = List->open_chunk_iterator(Id); Item; Item = List->open_chunk_iterator(Id, Item))
        {
            if (Item->find_chunk(CHUNK_OBJECT_CLASS) != sizeof(u32))
            {
                Valid = false;
                continue;
            }
            if (Item->r_u32() != OBJCLASS_SCENEOBJECT)
                continue;
            IReader* Body = Item->open_chunk(CHUNK_OBJECT_BODY);
            u16 Version;
            string1024 Name;
            if (Body && CSceneObjectData::ReadReference(*Body, Version, Name))
            {
                if (Scene)
                {
                    auto& Object = Scene->Instances.emplace_back();
                    Object.Reference = Name;
                    if (!Object.LoadStream(*Body) || !Object.LoadSurfaces(*Body))
                        Valid = false;
                }
                Names.insert(Name);
                ++Instances;
            }
            else
                Valid = false;
            if (Body)
                Body->close();
        }
        List->close();
        return Valid;
    };

    Report.IsLtx = File->length() && File->r_u8() == '[';
    bool Valid = true;
    if (Report.IsLtx)
    {
        CInifile Ini(MapName);
        Valid = Ini.line_exist("version", "value") && Ini.r_u32("version", "value") == CURRENT_FILE_VERSION;
        if (Valid && Scene)
            Valid = Scene->Document.Read(Ini);
        if (Valid && Scene && Ini.section_exist("level_options"))
            Valid = Scene->m_LevelOp.ReadLTX(Ini);
    }
    else
    {
        File->seek(0);
        Valid = File->length() >= 8 && File->find_chunk(CHUNK_VERSION) == sizeof(u32) &&
            File->r_u32() == CURRENT_FILE_VERSION && ReadObjects(*File, CHUNK_OBJECT_LIST);
        if (Valid && Scene)
        {
            Valid = Scene->Document.Read(*File);
            if (Valid)
            {
                if (IReader* Options = File->open_chunk(CHUNK_LEVELOP))
                {
                    Valid = Scene->m_LevelOp.Read(*Options);
                    Options->close();
                }
            }
        }
        if (Valid)
        {
            if (IReader* Layer = File->open_chunk(CHUNK_TOOLS_DATA + OBJCLASS_SCENEOBJECT))
            {
                Valid = ReadObjects(*Layer, CHUNK_OBJECTS);
                Layer->close();
                External = false;
            }
        }
    }
    FS.r_close(File);
    if (!Valid)
        return false;

    const xr_string PathName(MapName);
    const xr_string Base = PathName.substr(0, PathName.find_last_of('.')) + "\\scene_object.part";
    xr_string Part = Base;
    for (u32 Index = 1; External && FS.exist(Part.c_str()); ++Index)
    {
        IReader* Source = FS.r_open(Part.c_str());
        if (!Source)
            return false;
        const bool Text = Source->length() && Source->r_u8() == '[';
        if (!Text)
        {
            Source->seek(0);
            IReader* Layer = Source->open_chunk(CHUNK_TOOLS_DATA + OBJCLASS_SCENEOBJECT);
            Valid = Layer && ReadObjects(*Layer, CHUNK_OBJECTS);
            if (Layer)
                Layer->close();
            FS.r_close(Source);
            if (!Valid)
                return false;
            break;
        }
        FS.r_close(Source);
        if (Scene)
            Scene->SavedParts[Part];
        if (!ReadObjectLayer(Part.c_str(), Scene, Names, Instances))
            return false;
        string32 Suffix;
        xr_sprintf(Suffix, "%u", Index);
        Part = Base + Suffix;
    }

    auto Available = [](const xr_string& Name)
    {
        string_path Path;
        if (Name.empty() || Name.find(':') != xr_string::npos || Name[0] == '\\' ||
            Name[0] == '/' || Name.find("..") != xr_string::npos ||
            xr_strlen(FS.get_path("$objects$")->m_Path) + Name.size() + 8 >= sizeof(Path))
            return false;
        FS.update_path(Path, "$objects$", ObjectFile(Name).c_str());
        return FS.exist(Path) != nullptr;
    };
    u32 Missing = 0;
    for (const auto& Name : Names)
    {
        if (Available(Name))
            continue;
        LPCSTR Replacement = Substitute ? Substitute(Name.c_str()) : nullptr;
        if (Replacement && Available(Replacement))
            continue;
        Msg("! Missing scene object: %s", ObjectFile(Name).c_str());
        ++Missing;
    }
    Msg("* SDK scene sources: %u instances, %u references, %u missing (%s)", Instances, u32(Names.size()), Missing, MapName);
    Report.Instances = Instances;
    Report.References = u32(Names.size());
    Report.Missing = Missing;
    return Missing == 0;
}
