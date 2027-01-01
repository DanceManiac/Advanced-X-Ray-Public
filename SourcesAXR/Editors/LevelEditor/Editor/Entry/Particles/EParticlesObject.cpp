// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Particles/EParticlesObject.cpp
#include "../../UI_LevelMain.h"
#include "../../../../xrECore/Editor/EditorChooseEvents.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Particles/EParticlesObject.h"
#include "../../Tools/Particles/EScenePSTools.h"
#include "../../Tools/Particles/EScenePSControls.h"
#include "../../../UI/Tools/UIParticlesTool.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"
#include "../../../../../Include/xrRender/ParticleCustom.h"
#include "../../../../../Include/xrRender/RenderVisual.h"
#include "../../../../../xrEngine/Render.h"

#define CPSOBJECT_VERSION         0x0013

#define CPSOBJECT_CHUNK_VERSION   0x0001
#define CPSOBJECT_CHUNK_REFERENCE 0x0002
#define CPSOBJECT_CHUNK_PARAMS    0x0003
#define CPSOBJECT_CHUNK_GAMETYPE  0x0004

#define PSOBJECT_SIZE             0.5f

// Includes particles owned by groups and attached objects, outside LUI->Scene.ListObj(OBJCLASS_PS).
static xr_set<EParticlesObject*> SceneParticles;

bool EParticlesObject::BindLibrary(bool Bind)
{
    bool Success = true;
    for (auto Object : SceneParticles)
    {
        if (!Bind)
        {
            Object->ReleaseModel();
        }
        else if (Object->m_RefName.size() && !Object->Compile(*Object->m_RefName))
        {
            Msg("! Unresolved level particle: %s", *Object->m_RefName);
            Success = false;
        }
    }
    return Success;
}



EParticlesObject::EParticlesObject(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
    SceneParticles.insert(this);
}

void EParticlesObject::Bind(const EParticlesObjectData& Data, int Part)
{
    save_id = Part;
    m_GameType.m_GameType.assign(Data.m_GameType);
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    SourceFields = Data.Fields;
    m_RefName = Data.m_RefName;
    Version = Data.Version;
    UpdateTransform(true);
}

void EParticlesObject::Capture(EParticlesObjectData& Data) const
{
    Data.m_GameType = m_GameType.m_GameType.get();
    Data.Name = FName;
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = FScale;
    Data.Fields = SourceFields;
    Data.m_RefName = m_RefName;
    Data.Version = Version;
}

void EParticlesObject::Construct(LPVOID data)
{
    FClassID    = OBJCLASS_PS;
    m_Particles = 0;
    m_GameType.SetDefaults();
    Version = xrGameManager::GetGame() == EGame::SHOC ? 0x11 : CPSOBJECT_VERSION;
}

EParticlesObject::~EParticlesObject()
{
    SceneParticles.erase(this);
    ReleaseModel();
}

bool EParticlesObject::GetBox(Fbox& box)
{
    box.set(GetPosition(), GetPosition());
    box.min.x -= PSOBJECT_SIZE;
    box.min.y -= PSOBJECT_SIZE;
    box.min.z -= PSOBJECT_SIZE;
    box.max.x += PSOBJECT_SIZE;
    box.max.y += PSOBJECT_SIZE;
    box.max.z += PSOBJECT_SIZE;
    return true;
}

void EParticlesObject::OnUpdateTransform()
{
    inherited::OnUpdateTransform();
    Fvector v = {0.f, 0.f, 0.f};
    if (m_Particles)
        m_Particles->UpdateParent(_Transform(), v, FALSE);
}

void EParticlesObject::OnFrame()
{
    inherited::OnFrame();
    if (m_Particles)
        m_Particles->OnFrame(Device.dwTimeDelta);
}

void EParticlesObject::Render(int priority, bool strictB2F)
{
    inherited::Render(priority, strictB2F);
    Fbox bb;
    GetBox(bb);
    if (auto Commands = UI->GetViewportCommands())
    {
        DRender->CacheSetXformWorld(Fidentity);
        if (2 == priority)
        {
            if (false == strictB2F)
            {
                // draw emitter
                if (!Selected())
                    DU->DrawCross(GetPosition(), 0.30f, 0.1f, 0.3f, 0.3f, 0.3f, 0.3f, 0xFFFFEBAA, false);

                Fvector p = GetPosition();
                DU->DrawRomboid(p, 0.1f, 0x0AFFEBAA);
                if (Selected())
                {
                    Fbox bb;
                    GetBox(bb);
                    u32 clr = 0xFFFFFFFF;
                    DU->DrawSelectionBoxB(bb, &clr);
                }
            }
        }
        if (PendingPlay)
        {
            PendingPlay = false;
            if (!Visual && m_RefName.size())
            {
                Visual = CreateEditorParticles(*Commands, *m_RefName);
                m_Particles = Visual ? Visual->dcast_ParticleCustom() : nullptr;
            }
            if (m_Particles)
            {
                Fvector Velocity = {};
                m_Particles->UpdateParent(_Transform(), Velocity, FALSE);
                m_Particles->Play();
            }
            else
                Msg("! Unresolved level particle: %s", GetReferenceName());
        }
        if (m_Particles && !UI->GamePreviewActive())
            Commands->DrawVisual(Visual, &_Transform()._11, priority, strictB2F);
    }
}

void EParticlesObject::RenderSingle()
{
    for (int Pass = 0; Pass < 4; ++Pass)
    {
        Render(Pass, false);
        Render(Pass, true);
    }
}

bool EParticlesObject::FrustumPick(const CFrustum& frustum)
{
    Fvector Center = GetPosition();
    return (frustum.testSphere_dirty(Center, PSOBJECT_SIZE)) ? true : false;
}

bool EParticlesObject::RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf)
{
    Fvector pos, ray2;
    pos.set(GetPosition());
    ray2.sub(pos, start);

    float d = ray2.dotproduct(direction);
    if (d > 0)
    {
        float d2 = ray2.magnitude();
        if (((d2 * d2 - d * d) < (PSOBJECT_SIZE * PSOBJECT_SIZE)) && (d > PSOBJECT_SIZE))
        {
            if (d < distance)
            {
                distance = d;
                return true;
            }
        }
    }
    return false;
}

void EParticlesObject::Play()
{
    PendingPlay = true;
    UI->RedrawScene();
}

void EParticlesObject::Stop()
{
    PendingPlay = false;
    if (m_Particles)
        m_Particles->Stop();
}

bool EParticlesObject::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");

    if (!inherited::LoadLTX(ini, sect_name))
        return false;

    if (version >= 0x0012)
        m_GameType.m_GameType.assign(ini.r_u16(sect_name, "game_type"));

    m_RefName = ini.r_string(sect_name, "ref_name");
    if (!Compile(*m_RefName))
    {
        Msg("& EParticlesObject: '%s' not found in library", *m_RefName);
        return false;
    }
    return true;
}

void EParticlesObject::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    CCustomObject::SaveLTX(ini, sect_name);

    ini.w_u32(sect_name, "version", CPSOBJECT_VERSION);

    ini.w_string(sect_name, "ref_name", m_RefName.c_str());
    ini.w_u16(sect_name, "game_type", m_GameType.m_GameType.get());
}

bool EParticlesObject::LoadStream(IReader& F)
{
    u16 version = 0;

    if (!F.r_chunk(CPSOBJECT_CHUNK_VERSION, &version))
        return false;
    if (version < 0x0011)
    {
        Msg("& PSObject: Unsupported version.");
        return false;
    }

    if (!inherited::LoadStream(F))
        return false;

    if (!F.find_chunk(CPSOBJECT_CHUNK_REFERENCE))
        return false;

    F.r_stringZ(m_RefName);

    if (version >= 0x0013)
    {
        if (!F.find_chunk(CPSOBJECT_CHUNK_GAMETYPE))
        return false;
        m_GameType.m_GameType.assign(F.r_u16());
    }

    if (!Compile(*m_RefName))
    {
        Msg("! EParticlesObject: '%s' not found in library", *m_RefName);
        return false;
    }

    return true;
}

void EParticlesObject::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.open_chunk(CPSOBJECT_CHUNK_VERSION);
    if (xrGameManager::GetGame() == EGame::SHOC)
        F.w_u16(CPSOBJECT_VERSION - 2);
    else
        F.w_u16(CPSOBJECT_VERSION);
    F.close_chunk();

    F.open_chunk(CPSOBJECT_CHUNK_REFERENCE);
    F.w_stringZ(m_RefName);
    F.close_chunk();

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        F.open_chunk(CPSOBJECT_CHUNK_GAMETYPE);
        F.w_u16(m_GameType.m_GameType.get());
        F.close_chunk();
    }
}

void EParticlesObject::OnDeviceCreate() {}

void EParticlesObject::OnDeviceDestroy() { ReleaseModel(); }

bool EParticlesObject::ExportGame(SExportStreams* F)
{
    SExportStreamItem& I = F->pe_static;

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        if (I.chunk == 0)
        {
            I.stream.open_chunk(I.chunk++);
            I.stream.w_u32(1);   // version
            I.stream.close_chunk();
        }

        I.stream.open_chunk(I.chunk++);
        I.stream.w_u16(m_GameType.m_GameType.get());
        I.stream.w_stringZ(m_RefName);
        I.stream.w(&_Transform(), sizeof(Fmatrix));
        I.stream.close_chunk();
    }
    else
    {
        I.stream.open_chunk(I.chunk++);
        I.stream.w_stringZ(m_RefName);
        I.stream.w(&_Transform(), sizeof(Fmatrix));
        I.stream.close_chunk();
    }

    return true;
}
//----------------------------------------------------

void EParticlesObject::ReleaseModel()
{
    PendingPlay = false;
    m_Particles = nullptr;
    if (Visual)
    {
        ::Render->model_Delete(Visual, TRUE);
        Visual = nullptr;
    }
}

bool EParticlesObject::Compile(LPCSTR ref_name)
{
    ReleaseModel();
    if (!ref_name || !*ref_name || xr_strlen(ref_name) >= 256)
        return false;
    m_RefName = ref_name;
    UpdateTransform();
    return HasEditorParticles(*m_RefName);
}

void EParticlesObject::OnRefChange(PropValue* V)
{
    if (!Compile(*m_RefName))
    {
        Msg("! Can't compile particle system '%s'", *m_RefName);
    }
    else
    {
        ExecCommand(COMMAND_REFRESH_PROPERTIES);
    }
}

void EParticlesObject::OnControlClick(ButtonValue* sender, bool& bModif, bool& bSafe)
{
    ButtonValue* V = dynamic_cast<ButtonValue*>(sender);
    R_ASSERT(V);
    switch (V->btn_num)
    {
        case 0:
            Play();
            break;
        case 1:
            Stop();
            break;
    }
    UI->RedrawScene();
    bModif = false;
}

void EParticlesObject::FillProp(LPCSTR pref, PropItemVec& items)
{
    inherited::FillProp(pref, items);
    PropValue* V;
    V = PHelper().CreateChoose(items, PrepareKey(pref, "Reference"), &m_RefName, smParticles);
    V->OnChangeEvent.bind(this, &EParticlesObject::OnRefChange);
    ButtonValue* B;
    B = PHelper().CreateButton(items, PrepareKey(pref, "Controls"), "Play,Stop", 0);
    B->OnBtnClickEvent.bind(this, &EParticlesObject::OnControlClick);

    CreatePropsForGameTypeChooser(&m_GameType, pref, items);
}

bool EParticlesObject::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    /*
        if (!m_RefName.IsEmpty()&&m_PE.GetDefinition()){
            inf->pe_static.insert(m_PE.GetDefinition()->m_Name);
            if (m_PE.GetDefinition()->m_TextureName&&m_PE.GetDefinition()->m_TextureName[0])
                inf->textures.insert(ChangeFileExt(m_PE.GetDefinition()->m_TextureName,"").LowerCase());
        }
        inf->pe_static_cnt++;
    */
    return true;
}
//----------------------------------------------------
