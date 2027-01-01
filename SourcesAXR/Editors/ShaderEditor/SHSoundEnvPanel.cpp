// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHSoundEnvTools.cpp
//---------------------------------------------------------------------------

#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"


#include "ui_shadermain.h"
#include "../../xrSound/stdafx.h"
#include <eax/eax.h>
#include <openal/efx.h>
#include "../../xrSound/SoundRender_Core.h"
#include "../../xrSound/SoundRender_Source.h"
#include "../../Include/xrRender/DrawUtils.h"
#include "../../Include/xrRender/DebugRender.h"

#include "SHSoundEnvPanel.h"
//------------------------------------------------------------------------------
static xr_token eax_environment[] = {
    {"Alley", EAX_ENVIRONMENT_ALLEY},
    {"Arena", EAX_ENVIRONMENT_ARENA},
    {"Auditorium", EAX_ENVIRONMENT_AUDITORIUM},
    {"Bathroom", EAX_ENVIRONMENT_BATHROOM},
    {"Carpeted Hallway", EAX_ENVIRONMENT_CARPETEDHALLWAY},
    {"Cave", EAX_ENVIRONMENT_CAVE},
    {"City", EAX_ENVIRONMENT_CITY},
    {"Concert Hall", EAX_ENVIRONMENT_CONCERTHALL},
    {"Dizzy", EAX_ENVIRONMENT_DIZZY},
    {"Drugged", EAX_ENVIRONMENT_DRUGGED},
    {"Forest", EAX_ENVIRONMENT_FOREST},
    {"Generic", EAX_ENVIRONMENT_GENERIC},
    {"Hallway", EAX_ENVIRONMENT_HALLWAY},
    {"Hangar", EAX_ENVIRONMENT_HANGAR},
    {"Livingroom", EAX_ENVIRONMENT_LIVINGROOM},
    {"Mountains", EAX_ENVIRONMENT_MOUNTAINS},
    {"Padded Cell", EAX_ENVIRONMENT_PADDEDCELL},
    {"Parkinglot", EAX_ENVIRONMENT_PARKINGLOT},
    {"Plain", EAX_ENVIRONMENT_PLAIN},
    {"Psychotic", EAX_ENVIRONMENT_PSYCHOTIC},
    {"Quarry", EAX_ENVIRONMENT_QUARRY},
    {"Room", EAX_ENVIRONMENT_ROOM},
    {"Sewer Pipe", EAX_ENVIRONMENT_SEWERPIPE},
    {"Stone Corridor", EAX_ENVIRONMENT_STONECORRIDOR},
    {"Stone Room", EAX_ENVIRONMENT_STONEROOM},
    {"Under Water", EAX_ENVIRONMENT_UNDERWATER},
    {0, 0}};
//------------------------------------------------------------------------------
CSHSoundEnvPanel::CSHSoundEnvPanel(const ISHInit& init): ISHPanel(init)
{
    Document.DeferSnapshots = true;
    m_Env       = 0;
    if (FS.exist("$sdk_sounds$", "alexmx\\beep.ogg") || FS.exist("$game_sounds$", "alexmx\\beep.ogg"))
    {
        m_SoundName = "alexmx\\beep";
        OnChangeWAV(nullptr);
    }
}

CSHSoundEnvPanel::~CSHSoundEnvPanel() {}
//---------------------------------------------------------------------------

void CSHSoundEnvPanel::OnChangeWAV(PropValue* prop)
{
    BOOL bPlay = !!m_PreviewSnd._feedback();
    m_PreviewSnd.destroy();
    if (SoundRender && SoundRender->bReady && m_SoundName.size())
    {
        m_PreviewSnd.create(*m_SoundName, st_Effect, sg_Undefined);
        if (!m_PreviewSnd._handle())
            return;
        CSoundRender_Source* src = (CSoundRender_Source*)m_PreviewSnd._handle();
        m_Params.min_distance    = src->m_fMinDist;
        m_Params.max_distance    = src->m_fMaxDist;
    }
    if (bPlay && m_PreviewSnd._handle())
        m_PreviewSnd.play(0, sm_Looped);
}

void CSHSoundEnvPanel::OnControlClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    switch (V->btn_num)
    {
        case 0:
            if (m_PreviewSnd._handle())
                m_PreviewSnd.play(0, sm_Looped);
            break;
        case 1:
            m_PreviewSnd.stop();
            break;
    }

    bModif = false;
}

void CSHSoundEnvPanel::OnActivate()
{
    PreviewFocused = true;
    if (!SoundRender || !SoundRender->bReady || !SoundRender->bEFX)
    {
        Log("#!HARDWARE or FX flags are not set. Preview is disabled.");
    }
    else
    {
        if (m_PreviewSnd._handle())
            m_PreviewSnd.play(0, sm_Looped);
        PropItemVec items;

        PropValue*  V;
        V = PHelper().CreateChoose(items, "Source\\WAVE name", &m_SoundName, smSoundSource);
        V->OnChangeEvent.bind(this, &CSHSoundEnvPanel::OnChangeWAV);
        ButtonValue* B = PHelper().CreateButton(items, "Source\\Controls", "Play,Stop", 0);
        B->OnBtnClickEvent.bind(this, &CSHSoundEnvPanel::OnControlClick);

        Ext.m_PreviewProps->AssignItems(items);
        // Ext.m_PreviewProps->ShowProperties();
    }
    // fill items
    FillItemList();
    // Ext.m_Items->SetOnModifiedEvent		(fastdelegate::bind<TOnModifiedEvent>(this,&CSHSoundEnvPanel::Modified));
    Ext.m_Items->SetOnItemCloneEvent(TOnItemClone(this, &CSHSoundEnvPanel::OnCloneItem));
    Ext.m_Items->SetOnItemCreaetEvent(TOnItemCreate(this, &CSHSoundEnvPanel::OnCreateItem));

    Ext.m_Items->SetOnItemRenameEvent(TOnItemRename(this, &CSHSoundEnvPanel::OnRenameItem));
    Ext.m_Items->SetOnItemRemoveEvent(TOnItemRemove(this, &CSHSoundEnvPanel::OnRemoveItem));
    inherited::OnActivate();
}
//---------------------------------------------------------------------------

void CSHSoundEnvPanel::UseEnvironment()
{
    if (!SoundRender || !SoundRender->bReady || !SoundRender->bEFX)
        return;
    SoundRender->bUserEnvironment = PreviewFocused && m_Env;
    if (SoundRender->bUserEnvironment)
        *SoundRender->get_environment(Fvector().set(0, 0, 0)) = *m_Env;
    SoundRender->env_apply();
}

void CSHSoundEnvPanel::OnPreviewFocus(bool Focused)
{
    if (Focused == PreviewFocused)
        return;
    PreviewFocused = Focused;
    if (Focused)
    {
        UseEnvironment();
        if (ResumePlayback && m_PreviewSnd._handle())
            m_PreviewSnd.play(0, sm_Looped);
        ResumePlayback = false;
    }
    else
    {
        ResumePlayback = !!m_PreviewSnd._feedback();
        m_PreviewSnd.stop();
        UseEnvironment();
    }
}

void CSHSoundEnvPanel::OnDeactivate()
{
    OnPreviewFocus(false);
    ResumePlayback = false;
    inherited::OnDeactivate();
}
//---------------------------------------------------------------------------

void CSHSoundEnvPanel::OnFrame()
{
    inherited::OnFrame();
}
//---------------------------------------------------------------------------

#define SOUND_SEL0_COLOR 0x00A0A0F0
#define SOUND_SEL1_COLOR 0x00FFFFFF

void CSHSoundEnvPanel::OnRender()
{
    if (m_PreviewSnd._handle())
    {
        DRender->CacheSetXformWorld(Fidentity);
        u32 clr0 = SOUND_SEL0_COLOR;
        u32 clr1 = SOUND_SEL1_COLOR;
        DU->DrawLineSphere(Fvector().set(0, 0, 0), m_Params.max_distance, clr1, true);
        DU->DrawLineSphere(Fvector().set(0, 0, 0), m_Params.min_distance, clr0, false);
    }
}
//---------------------------------------------------------------------------

bool CSHSoundEnvPanel::OnCreate()
{
    return Load();
}

void CSHSoundEnvPanel::OnDestroy()
{
    OnPreviewFocus(false);
    m_Library.Unload();
    m_bModified = FALSE;
}
//---------------------------------------------------------------------------

void CSHSoundEnvPanel::ApplyChanges(bool bForced)
{
    UseEnvironment();
}



void CSHSoundEnvPanel::FillItemList()
{
    // store folders
    // fill items
    ListItemsVec                  items;
    SoundEnvironment_LIB::SE_VEC& lst = m_Library.Library();
    for (SoundEnvironment_LIB::SE_IT it = lst.begin(); it != lst.end(); it++)
        LHelper().CreateItem(items, *(*it)->name, 0);
    // assign items
    Ext.m_Items->AssignItems(items, 0, false);
}

bool CSHSoundEnvPanel::Load()
{
    return ReadDocument(SNDENV_FILENAME);
}

void CSHSoundEnvPanel::WriteHistory(CMemoryWriter& Data)
{
    Document.WriteHistory(Data);
}

bool CSHSoundEnvPanel::ReadHistory(IReader& Data)
{
    return Document.ReadHistory(Data);
}

bool CSHSoundEnvPanel::Save()
{
    ApplyChanges();
    m_bLockUpdate = TRUE;

    // save
    string_path fn;
    FS.update_path(fn, "$sdk_library$", SNDENV_FILENAME);

    // save new file

    bool bRes     = Document.SaveLibrary(fn);
    m_bLockUpdate = FALSE;

    if (bRes)
        m_bModified = FALSE;
    return bRes;
}

CSoundRender_Environment* CSHSoundEnvPanel::FindItem(LPCSTR name)
{
    if (name && name[0])
    {
        return m_Library.Get(name);
    }
    else
        return 0;
}

void CSHSoundEnvPanel::AppendItem(LPCSTR path, LPCSTR parent_name)
{
    ResetCurrentItem();
    Ext.m_ItemProps->ClearProperties();
    if (Document.AppendItem(path, parent_name))
    {
        m_LastSelection = path;
        Modified();
    }
    ExecCommand(COMMAND_UPDATE_LIST);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CSHSoundEnvPanel::OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type)
{
    if (type != TYPE_OBJECT)
        return;
    ApplyChanges();
    if (Document.OnRenameItem(old_full_name, new_full_name))
    {
        m_LastSelection = new_full_name;
        Modified();
    }
    ResetCurrentItem();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_LIST);
}

void CSHSoundEnvPanel::OnRemoveItem(LPCSTR name, EItemType type)
{
    if (type != TYPE_OBJECT)
        return;
    ResetCurrentItem();
    Ext.m_ItemProps->ClearProperties();
    if (Document.OnRemoveItem(name))
        Modified();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_LIST);
}

void CSHSoundEnvPanel::SetCurrentItem(LPCSTR name, bool bView)
{
    if (m_bLockUpdate)
        return;
    CSoundRender_Environment* S = FindItem(name);
    if (m_Env != S)
    {
        m_Env = S;
        if (m_Env)
            m_EnvSrc = *m_Env;
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        if (bView)
            ViewSetCurrentItem(name);
    }
    UseEnvironment();
}

void CSHSoundEnvPanel::ResetCurrentItem()
{
    m_Env = 0;
    UseEnvironment();
}

void CSHSoundEnvPanel::OnRevResetClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    switch (V->btn_num)
    {
        case 0:
            m_Env->set_identity();
            m_EnvSrc = *m_Env;
            break;
        case 1:
            OnEnvChange(V);
            break;
    }
    Modified();
}

void CSHSoundEnvPanel::OnEnvSizeChange(PropValue* sender)
{
    Document.ResizeEnvironment(*m_Env, m_EnvSrc);
    UseEnvironment();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CSHSoundEnvPanel::OnEnvChange(PropValue* sender)
{
    if (!Document.ApplyPreset(*m_Env, m_Env->Environment))
        return;
    UseEnvironment();
    m_EnvSrc = *m_Env;
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CSHSoundEnvPanel::RealUpdateList()
{
    FillItemList();
}
//------------------------------------------------------------------------------

void CSHSoundEnvPanel::RealUpdateProperties()
{
    PropItemVec items;
    if (m_Env)
    {
        // fill environment
        CSoundRender_Environment& S = *m_Env;
        ButtonValue*              B = 0;
        B                           = PHelper().CreateButton(items, "Environment\\Set", "Identity,Reset", ButtonValue::flFirstOnly);
        B->OnBtnClickEvent.bind(this, &CSHSoundEnvPanel::OnRevResetClick);
        PropValue* V = 0;
        V            = PHelper().CreateToken32(items, "Environment\\Preset", &S.Environment, eax_environment);
        V->OnChangeEvent.bind(this, &CSHSoundEnvPanel::OnEnvChange);
        V = PHelper().CreateFloat(items, "Environment\\Size", &S.EnvironmentSize, EAXLISTENER_MINENVIRONMENTSIZE, EAXLISTENER_MAXENVIRONMENTSIZE, 0.01f, 3);
        V->OnChangeEvent.bind(this, &CSHSoundEnvPanel::OnEnvSizeChange);
        PHelper().CreateFloat(items, "Environment\\Diffusion", &S.EnvironmentDiffusion, AL_REVERB_MIN_DIFFUSION, AL_REVERB_MAX_DIFFUSION, 0.001f, 4);
        PHelper().CreateFloat(items, "Room\\Room", &S.Room, AL_REVERB_MIN_GAIN, AL_REVERB_MAX_GAIN, 0.001f, 4);
        PHelper().CreateFloat(items, "Room\\RoomHF", &S.RoomHF, AL_REVERB_MIN_GAINHF, AL_REVERB_MAX_GAINHF, 0.001f, 4);
        PHelper().CreateFloat(items, "Distance Effects\\RoomRolloffFactor", &S.RoomRolloffFactor, AL_REVERB_MIN_ROOM_ROLLOFF_FACTOR, AL_REVERB_MAX_ROOM_ROLLOFF_FACTOR, 0.001f, 4);
        PHelper().CreateFloat(items, "Distance Effects\\AirAbsorptionHF", &S.AirAbsorptionHF, AL_REVERB_MIN_AIR_ABSORPTION_GAINHF, AL_REVERB_MAX_AIR_ABSORPTION_GAINHF, 0.001f, 4);
        PHelper().CreateFloat(items, "Reflections\\Reflections", &S.Reflections, AL_REVERB_MIN_REFLECTIONS_GAIN, AL_REVERB_MAX_REFLECTIONS_GAIN, 0.001f, 4);
        PHelper().CreateFloat(items, "Reflections\\ReflectionsDelay", &S.ReflectionsDelay, AL_REVERB_MIN_REFLECTIONS_DELAY, AL_REVERB_MAX_REFLECTIONS_DELAY, 0.001f, 4);
        PHelper().CreateFloat(items, "Reverb\\Reverb", &S.Reverb, AL_REVERB_MIN_LATE_REVERB_GAIN, AL_REVERB_MAX_LATE_REVERB_GAIN, 0.001f, 4);
        PHelper().CreateFloat(items, "Reverb\\ReverbDelay", &S.ReverbDelay, AL_REVERB_MIN_LATE_REVERB_DELAY, AL_REVERB_MAX_LATE_REVERB_DELAY, 0.001f, 4);
        PHelper().CreateFloat(items, "Decay\\DecayTime", &S.DecayTime, AL_REVERB_MIN_DECAY_TIME, AL_REVERB_MAX_DECAY_TIME, 0.001f, 4);
        PHelper().CreateFloat(items, "Decay\\DecayHFRatio", &S.DecayHFRatio, AL_REVERB_MIN_DECAY_HFRATIO, AL_REVERB_MAX_DECAY_HFRATIO, 0.001f, 4);
    }
    Ext.m_ItemProps->AssignItems(items);
    Ext.m_ItemProps->SetModifiedEvent(TOnModifiedEvent(this, &CSHSoundEnvPanel::Modified));
}
//---------------------------------------------------------------------------
