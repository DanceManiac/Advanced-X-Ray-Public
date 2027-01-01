// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/FogVolume/ESceneFogVolumeTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "ESceneFogVolumeTools.h"
#include "../../../UI/Tools/UIFogVolTool.h"

static const u16 FOG_VOL_TOOLS_VERSION = 0x0000;
static const u16 FOG_VOL_VERSION       = 0x0002;
enum
{
    TOOL_CHUNK_VERSION = 0x1001ul,
    OBJ_CHUNK_VERSION  = 0x1002ul,
    OBJ_CHUNK_DATA     = 0x1003ul
};
xr_token fog_vol_type[] = {
    {"Emitter", fvEmitter},
    {"Occlusion", fvOcclusion},
    {NULL, 0},
};

void ESceneFogVolumeTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    pForm                               = xr_new<UIFogVolTool>();
    ((UIFogVolTool*)pForm)->ParentTools = this;
}

void ESceneFogVolumeTool::RemoveControls()
{
    inherited::RemoveControls();
}

void ESceneFogVolumeTool::Clear(bool bSpecific)
{
    inherited::Clear(bSpecific);
    m_group_counter = 0;
}

CCustomObject* ESceneFogVolumeTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<EFogVolume>(data, name);
    O->FParentTools  = this;

    return O;
}

bool ESceneFogVolumeTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(TOOL_CHUNK_VERSION, &version))
        if (version != FOG_VOL_TOOLS_VERSION)
        {
            Msg("%s tools: Unsupported version.", ClassDesc());
            return false;
        }

    if (!inherited::LoadStream(F))
        return false;
    return true;
}

void ESceneFogVolumeTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);
    F.w_chunk(TOOL_CHUNK_VERSION, (u16*)&FOG_VOL_TOOLS_VERSION, sizeof(FOG_VOL_TOOLS_VERSION));
}

bool ESceneFogVolumeTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(TOOL_CHUNK_VERSION, &version))
        return false;
    if (version != FOG_VOL_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void ESceneFogVolumeTool::SaveSelection(IWriter& F)
{
    F.w_chunk(TOOL_CHUNK_VERSION, (u16*)&FOG_VOL_TOOLS_VERSION, sizeof(FOG_VOL_TOOLS_VERSION));

    inherited::SaveSelection(F);
}

bool ESceneFogVolumeTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != FOG_VOL_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadLTX(ini);
}

void ESceneFogVolumeTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);
    ini.w_u32("main", "version", FOG_VOL_TOOLS_VERSION);
}

void ESceneFogVolumeTool::GroupSelected()
{
    if (m_group_counter >= u32(-2))
        return;
    ++m_group_counter;

    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it)->Selected())
        {
            EFogVolume* fv = (EFogVolume*)(*it);
            fv->m_group_id = m_group_counter;
        }
    }
    LUI->Scene.UndoSave();
}

void ESceneFogVolumeTool::UnGroupCurrent()
{
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it)->Selected())
        {
            EFogVolume* fv = (EFogVolume*)(*it);
            fv->m_group_id = u32(-1);
        }
    }
    LUI->Scene.UndoSave();
}

void ESceneFogVolumeTool::RegisterGroup(u32 group)
{
    if (group != u32(-1))
        m_group_counter = _max(m_group_counter, group);
}

void ESceneFogVolumeTool::Selected(EFogVolume* fv)
{
    u32  grp   = fv->m_group_id;
    bool b_sel = !!fv->Selected();

    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        EFogVolume* fv_it = (EFogVolume*)(*it);

        if (b_sel && (fv_it->m_group_id == grp) && (grp != u32(-1)))
        {
            fv_it->m_DrawEdgeColor = 0xFFFF2020;
        }
        else
        {
            fv_it->m_DrawEdgeColor = 0xFF202020;
        }
    }
}

//---------------------------------------
EFogVolume::EFogVolume(LPVOID data, LPCSTR name): CEditShape(data, name)
{
    Construct(data);
}

void EFogVolume::Bind(const EFogVolumeData& Data, int Part)
{
    save_id = Part;
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    SourceFields = Data.Fields;
    m_volumeType = Data.m_volumeType;
    m_group_id = Data.m_group_id;
    m_volume_profile = Data.m_volume_profile;
    OnChangeEnvs(nullptr);
    UpdateTransform(true);
}

void EFogVolume::Capture(EFogVolumeData& Data) const
{
    Data.Name = FName;
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = FScale;
    Data.Fields = SourceFields;
    Data.m_volumeType = m_volumeType;
    Data.m_group_id = m_group_id;
    Data.m_volume_profile = m_volume_profile;
}

void EFogVolume::Construct(LPVOID data)
{
    FClassID         = OBJCLASS_FOG_VOL;
    m_volumeType     = fvEmitter;
    m_group_id       = u32(-1);
    m_volume_profile = "environment\\fog\\default.ltx";
    add_box(Fidentity);
    SetDrawColor(0x205050FF, 0xFF202020);
}

EFogVolume::~EFogVolume() {}

void EFogVolume::OnUpdateTransform()
{
    inherited::OnUpdateTransform();
}

bool EFogVolume::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");

    if (!inherited::LoadLTX(ini, sect_name))
        return false;

    if (version > 0)
    {
        m_volumeType = ini.r_u8(sect_name, "folume_type");
        m_group_id   = ini.r_u32(sect_name, "group_id");
    }
    if (version > 1 && m_volumeType == fvEmitter)
        m_volume_profile = ini.r_string(sect_name, "profile");

    OnChangeEnvs(NULL);

    return true;
}

void EFogVolume::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    inherited::SaveLTX(ini, sect_name);

    ini.w_u32(sect_name, "version", FOG_VOL_VERSION);
    ini.w_u8(sect_name, "folume_type", m_volumeType);
    ini.w_u32(sect_name, "group_id", m_group_id);

    if (m_volumeType == fvEmitter)
        ini.w_string(sect_name, "profile", m_volume_profile.c_str());
}

bool EFogVolume::LoadStream(IReader& F)
{
    u16 version = 0;

    if (!F.r_chunk(OBJ_CHUNK_VERSION, &version))
        return false;

    if (!inherited::LoadStream(F))
        return false;

    if (F.find_chunk(OBJ_CHUNK_DATA))
    {
        m_volumeType = F.r_u8();
        m_group_id   = F.r_u32();
    }
    if (version > 1 && m_volumeType == fvEmitter)
        F.r_stringZ(m_volume_profile);

    OnChangeEnvs(NULL);
    return true;
}

void EFogVolume::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.open_chunk(OBJ_CHUNK_VERSION);
    F.w_u16(FOG_VOL_VERSION);
    F.close_chunk();

    F.open_chunk(OBJ_CHUNK_DATA);
    F.w_u8(m_volumeType);
    F.w_u32(m_group_id);
    if (m_volumeType == fvEmitter)
        F.w_stringZ(m_volume_profile.c_str());

    F.close_chunk();
}

void EFogVolume::OnChangeEnvs(PropValue* prop)
{
    if (m_volumeType == fvEmitter)
        SetDrawColor(0x205050FF, 0xFF202020);
    else if (m_volumeType == fvOcclusion)
        SetDrawColor(0x2050A050, 0xFF202020);

    ((ESceneFogVolumeTool*)FParentTools)->RegisterGroup(m_group_id);

    LTools->UpdateProperties(FALSE);
}

void EFogVolume::FillProp(LPCSTR pref, PropItemVec& values)
{
    inherited::FillProp(pref, values);

    PropValue* P;
    P = PHelper().CreateToken8(values, PrepareKey(pref, "VolumeType"), &m_volumeType, fog_vol_type);
    P->OnChangeEvent.bind(this, &EFogVolume::OnChangeEnvs);

    if (m_volumeType == fvEmitter)
    {
        string_path path;
        FS.update_path(path, "$game_config$", "environment\\fog\\");

        FS_FileSet files;
        FS.file_list(files, path, FS_ListFiles, "*.ltx");

        Profiles.clear();
        for (FS_FileSetIt it = files.begin(), end = files.end(); it != end; it++)
        {
            xr_string fn = xr_string("environment\\fog\\") + (*it).name;
            Profiles.push_back(fn.c_str());
        }

        if (!Profiles.empty())
            PHelper().CreateRList(values, PrepareKey(pref, "profile (ltx)"), &m_volume_profile, Profiles.data(), u32(Profiles.size()));
    }
}

bool EFogVolume::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    return true;
}

void EFogVolume::OnSceneUpdate()
{
    inherited::OnSceneUpdate();
}

void EFogVolume::Select(int flag)
{
    inherited::Select(flag);

    if (Selected())
        ((ESceneFogVolumeTool*)FParentTools)->Selected(this);
}
