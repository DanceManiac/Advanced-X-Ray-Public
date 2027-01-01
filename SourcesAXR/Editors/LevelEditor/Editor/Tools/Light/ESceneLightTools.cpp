// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Light/ESceneLightTools.cpp
#include "../../UI_LevelMain.h"
#include "../../../../xrECore/Editor/EditorChooseEvents.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Light/ELight.h"
#include "../../Tools/Light/ESceneLightTools.h"
#include "../../../UI/Tools/UILightTool.h"
#pragma push_macro("DLL_API")
#undef DLL_API
#define DLL_API
#include "../../../../../xrEngine/EngineAPI.h"
#pragma pop_macro("DLL_API")
#include "../../../../../xrSound/Sound.h"
#include "../../../../../xrEngine/IGame_Persistent.h"
#include "../../../../../xrEngine/Environment.h"
#include "../../../../xrEProps/UITextForm.h"


ESceneLightTool::ESceneLightTool(): ESceneCustomOTool(OBJCLASS_LIGHT)
{
    Clear();
    m_Flags.zero();
}

ESceneLightTool::~ESceneLightTool()
{
    if (Renaming.size())
        UI->seqDrawUI.Remove(this);
}

void ESceneLightTool::Clear(bool bSpecific)
{
    inherited::Clear(bSpecific);

    m_SunShadowDir.set(deg2rad(-25.f), deg2rad(292.f));

    lcontrol_last_idx = 0;
    lcontrols.clear();
    AppendLightControl(LCONTROL_STATIC);
    AppendLightControl(LCONTROL_HEMI);
    AppendLightControl(LCONTROL_SUN);
    m_HemiControl = FindLightControl(LCONTROL_HEMI)->id;
    m_Flags.zero();
}

void ESceneLightTool::BindSettings(ESceneObjectLayer<CLightData>& Part)
{
    if (!Part.Available() || Part.Controls.empty())
        return;
    m_Flags.assign(Part.Flags());
    m_SunShadowDir = Part.SunDirection;
    lcontrols = Part.Controls;
    lcontrol_last_idx = Part.NextControl;
    if (auto Hemi = FindLightControl(LCONTROL_HEMI))
        m_HemiControl = Hemi->id;
}

void ESceneLightTool::CaptureSettings(ESceneObjectLayer<CLightData>& Part)
{
    Part.Flags() = m_Flags.get();
    Part.SunDirection = m_SunShadowDir;
    Part.Controls = lcontrols;
    Part.NextControl = lcontrol_last_idx;
}

void ESceneLightTool::BeforeRender()
{
    Lighting.Local.clear();
    Lighting.SunDirection.set(0, 0, 0, 0);
    Lighting.SunColor.set(0, 0, 0, 0);
    Lighting.Ambient.set(0, 0, 0, 0);
    for (auto Object : m_Objects)
    {
        auto Light = static_cast<CLight*>(Object);
        if (!Light->Visible() || Light->IsDeleted() || !Light->m_UseInD3D ||
            !Light->m_Flags.is_any(ELight::flAffectDynamic | ELight::flAffectStatic))
            continue;
        Fcolor Color = Light->m_Color;
        u32 Sample;
        if (Light->m_Flags.is(ELight::flProcedural) && Light->m_AnimRef.size() &&
            SampleLightAnimation(*Light->m_AnimRef, Device.fTimeGlobal, Sample))
        {
            Color.set(Sample);
            UI->RedrawScene();
        }
        auto& Slot = Lighting.Local.emplace_back();
        Fvector Direction;
        Direction.setHP(Light->GetRotation().y, Light->GetRotation().x);
        Slot.Set(Light->GetPosition(), Light->m_Range, Direction,
            Light->m_Type == ELight::ltSpot ? Light->m_Cone : 0.f, Color, Light->m_Brightness,
            Light->m_Attenuation0, Light->m_Attenuation1, Light->m_Attenuation2);
    }
    const auto Env = g_pGamePersistent ? g_pGamePersistent->Environment().CurrentEnv : nullptr;
    Fvector Direction;
    Direction.setHP(m_SunShadowDir.y, m_SunShadowDir.x);
    if (Env && m_Flags.is(flWthrSunDir))
        Direction = Env->sun_dir;
    Lighting.SunDirection.set(Direction.x, Direction.y, Direction.z, 0);
    if (m_Flags.is(flShowSun))
        Lighting.SunColor.set(1, 1, 1, 0);
    if (Env && UI->ViewFlags.is(rsEnvironment))
    {
        const auto& Color = Env->sun_color;
        if (m_Flags.is(flShowSun))
            Lighting.SunColor.set(Color.x, Color.y, Color.z, 0);
        if (m_Flags.is(flWthrHemi))
            Lighting.Ambient = Env->hemi_color;
        else
            Lighting.Ambient.set(Env->ambient.x, Env->ambient.y, Env->ambient.z, 0);
    }
}

void ESceneLightTool::OnRender(int priority, bool strictB2F)
{
    inherited::OnRender(priority, strictB2F);

    if (m_Flags.is(flShowSun))
    {
        if ((true == strictB2F) && (1 == priority))
        {
            DRender->CacheSetXformWorld(Fidentity);
            Fvector dir;
            if (m_Flags.is(flWthrSunDir) && g_pGamePersistent && g_pGamePersistent->Environment().CurrentEnv)
                dir = g_pGamePersistent->Environment().CurrentEnv->sun_dir;
            else
                dir.setHP(m_SunShadowDir.y, m_SunShadowDir.x);
            Fvector p;
            float   fd = UI->ZFar() * 0.95f;
            p.mad(Device.vCameraPosition, dir, -fd);
            DU->DrawPointLight(p, 0.025f * fd, 0xFFFFE020);
            DU->DrawLineSphere(p, 0.025f * fd * 0.3f, 0xFFFF3000, false);
        }
    }
}

void ESceneLightTool::OnControlAppendClick(ButtonValue* sender, bool& bDataModified, bool& bSafe)
{
    AppendLightControl(GenLightControlName().c_str());
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    bDataModified = true;
    bSafe = false;
}

void ESceneLightTool::OnControlRenameRemoveClick(ButtonValue* V, bool& bDataModified, bool& bSafe)
{
    bDataModified = false;
    auto Control = FindLightControl(int(V->tag));
    if (!Control)
        return;
    if (V->btn_num == 0 && !Renaming.size())
    {
        Renaming = Control->name;
        UITextForm::RunEditor(*Renaming);
        UI->seqDrawUI.Add(this);
    }
    else if (V->btn_num == 1)
    {
        if (m_HemiControl == u32(Control->id))
            return;
        for (auto Object : m_Objects)
            if (static_cast<CLight*>(Object)->m_LControl == u32(Control->id))
            {
                Msg("! Light control in use by %s", Object->GetName());
                return;
            }
        RemoveLightControl(*Control->name);
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        bDataModified = true;
        bSafe = false;
    }
}
void ESceneLightTool::FillProp(LPCSTR pref, PropItemVec& items)
{
    ButtonValue* B = 0;
    PropValue* V = 0;

    PHelper().CreateRToken32(items, PrepareKey(pref,"Common\\Hemisphere\\Light Control"), &m_HemiControl, &*lcontrols.begin(), lcontrols.size());


    V = PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Sun Shadow\\Visible"), &m_Flags, flShowSun);
    V->OnChangeEvent.bind(this, &ESceneLightTool::OnLightSunChanged);

    PHelper().CreateAngle(items, PrepareKey(pref, "Common\\Sun Shadow\\Altitude"), &m_SunShadowDir.x, -PI_DIV_2, 0);
    PHelper().CreateAngle(items, PrepareKey(pref, "Common\\Sun Shadow\\Longitude"), &m_SunShadowDir.y, 0, PI_MUL_2);

    V = PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Sun Shadow\\Weather Simulation\\Use Sun Dir"), &m_Flags, flWthrSunDir);
    V->OnChangeEvent.bind(this, &ESceneLightTool::OnLightSunChanged);
    V = PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Sun Shadow\\Weather Simulation\\Use Hemi"), &m_Flags, flWthrHemi);
    V->OnChangeEvent.bind(this, &ESceneLightTool::OnLightSunChanged);

    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Controls\\Draw Name"), &m_Flags, flShowControlName);
    PHelper().CreateCaption(items, PrepareKey(pref, "Common\\Controls\\Count"), shared_str().printf("%d", lcontrols.size()));


    B = PHelper().CreateButton(items, PrepareKey(pref, "Common\\Controls\\Append"), "Append", ButtonValue::flFirstOnly);
    B->OnBtnClickEvent.bind(this, &ESceneLightTool::OnControlAppendClick);
    RTokenVecIt _I = lcontrols.begin();
    RTokenVecIt _E = lcontrols.end();
    for (; _I != _E; _I++)
    {
        if (_I->equal(LCONTROL_HEMI) || _I->equal(LCONTROL_STATIC) || _I->equal(LCONTROL_SUN))
        {
            PHelper().CreateCaption(items, PrepareKey(pref, "Common\\Controls\\System", *_I->name), "");
        }
        else
        {
            B = PHelper().CreateButton(items, PrepareKey(pref, "Common\\Controls\\User", *_I->name), "Rename,Remove", ButtonValue::flFirstOnly);
            B->tag = _I->id;
            B->OnBtnClickEvent.bind(this, &ESceneLightTool::OnControlRenameRemoveClick);
        }
    }
    inherited::FillProp(pref, items);
}

void ESceneLightTool::OnLightSunChanged(PropValue*)
{
    UI->RedrawScene();
}

xr_string ESceneLightTool::GenLightControlName()
{
    xr_string name;
    int       idx = 0;
    do
    {
        name = *shared_str().printf("control_%02d", idx++);
    }
    while (FindLightControl(name.c_str()));
    return name;
}

xr_rtoken* ESceneLightTool::FindLightControl(int id)
{
    RTokenVecIt _I = lcontrols.begin();
    RTokenVecIt _E = lcontrols.end();
    for (; _I != _E; _I++)
        if (_I->id == id)
            return &*_I;
    return 0;
}

RTokenVecIt ESceneLightTool::FindLightControlIt(LPCSTR name)
{
    RTokenVecIt _I = lcontrols.begin();
    RTokenVecIt _E = lcontrols.end();
    for (; _I != _E; _I++)
        if (_I->equal(name))
            return _I;
    return lcontrols.end();
}

void ESceneLightTool::AppendLightControl(LPCSTR nm, u32* idx)
{
    xr_string name = nm;
    _Trim(name);
    if (name.empty())
        return;
    if (FindLightControl(name.c_str()))
        return;
    lcontrols.push_back(xr_rtoken(name.c_str(), idx ? *idx : lcontrol_last_idx++));
}

void ESceneLightTool::RemoveLightControl(LPCSTR name)
{
    RTokenVecIt it = FindLightControlIt(name);
    if (it != lcontrols.end())
        lcontrols.erase(it);
}

bool ESceneLightTool::Validate(bool full_test)
{
    if (!inherited::Validate(full_test))
        return false;
    bool bRes = !m_Objects.empty();
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); it++)
    {
        CLight* L = dynamic_cast<CLight*>(*it);
        if (!L->GetLControlName())
        {
            bRes = false;
            Msg("! %s: '%s' - Invalid light control.", ClassDesc(), L->GetName());
        }
    }
    return bRes;
}

void ESceneLightTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);

    pForm = xr_new<UILightTool>();

}

void ESceneLightTool::RemoveControls()
{
    inherited::RemoveControls();
}

CCustomObject* ESceneLightTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CLight>(data, name);
    O->FParentTools  = this;
    return O;
}
void ESceneLightTool::OnDrawUI()
{
    xr_string result;
    bool      ok = false;
    if (UITextForm::GetResult(ok, result))
    {
        if (ok)
        {
            if (FindLightControl(result.c_str()))
            {
                Msg("& Duplicate name found.");
            }
            else if (result.empty() || result.find("\\") != result.npos)
            {
                Msg("& Invalid control name.");
            }
            else
            {
                if (auto Entry = FindLightControl(*Renaming))
                {
                    Entry->rename(result.c_str());
                    LUI->Scene.UndoSave();
                    ExecCommand(COMMAND_UPDATE_PROPERTIES);
                }
            }
        }
        Renaming = nullptr;
        UI->seqDrawUI.Remove(this);
        return;
    }
    UITextForm::Update();
}
