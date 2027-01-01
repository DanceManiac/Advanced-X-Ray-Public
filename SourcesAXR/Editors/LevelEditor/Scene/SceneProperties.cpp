// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/scene.cpp
#include "../../../xrCore/xrCore.h"
#include "Scene.h"
#include "../Editor/Tools/Base/ESceneCustomMTools.h"

static xr_token js_token[] = {{"1 - Low", 1}, {"4 - Medium", 4}, {"9 - High", 9}, {0, 0}};

void     EScene::OnBuildControlClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    switch (V->btn_num)
    {
        case 0:
            m_LevelOp.SetDraftQuality();
            break;
        case 1:
            m_LevelOp.SetHighQuality();
            break;
        case 2:
            m_LevelOp.SetCustomQuality();
            break;
    }
    bModif = true;
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void EScene::OnNameChange(PropValue* sender)
{
    m_RTFlags.set(flIsBuildedGameGraph, false);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void EScene::FillProp(LPCSTR pref, PropItemVec& items, ObjClassID cls_id)
{
    PHelper().CreateCaption(items, PrepareKey(pref, "Scene\\Name"), FileName.c_str());

    PHelper().CreateRText(items, PrepareKey(pref, "Scene\\Name prefix"), &m_LevelOp.m_LevelPrefix);

    PropValue* V;
    auto       NaneProp = PHelper().CreateRText(items, PrepareKey(pref, "Scene\\Build options\\Level path"), &m_LevelOp.m_FNLevelPath);
    NaneProp->OnChangeEvent.bind(this, &EScene::OnNameChange);
    PHelper().CreateRText(items, PrepareKey(pref, "Scene\\Build options\\Custom data"), &m_LevelOp.m_BOPText);
    PHelper().CreateRText(items, PrepareKey(pref, "Scene\\Map version"), &m_LevelOp.m_map_version);

    CreatePropsForGameTypeChooser(&m_LevelOp.m_mapUsage, "Scene\\Usage", items);

    // common
    ButtonValue* B;
    B = PHelper().CreateButton(items, PrepareKey(pref, "Scene\\Build options\\Quality"), "Draft,High,Custom", 0);
    B->OnBtnClickEvent.bind(this, &EScene::OnBuildControlClick);

    BOOL enabled = (m_LevelOp.m_BuildParams.m_quality == ebqCustom);
    V = PHelper().CreateU8(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Hemisphere quality [0-4]"), &m_LevelOp.m_LightHemiQuality, 0, 4);
    V->Owner()->Enable(enabled);
    V = PHelper().CreateU8(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Sun shadow quality [0-5]"), &m_LevelOp.m_LightSunQuality, 0, 5);
    V->Owner()->Enable(enabled);
    PHelper().CreateFloat(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Sun dispersion"), &m_LevelOp.m_LightSunDispersion, 0.1f, 180.f);

    // Build Options
    // Normals & optimization
    V = PHelper().CreateFloat(items, PrepareKey(pref, "Scene\\Build options\\Optimizing\\Normal smooth angle"), &m_LevelOp.m_BuildParams.m_sm_angle, 0.f, 180.f);
    V->Owner()->Enable(enabled);
    V = PHelper().CreateFloat(items, PrepareKey(pref, "Scene\\Build options\\Optimizing\\Weld distance (m)"), &m_LevelOp.m_BuildParams.m_weld_distance, 0.f, 1.f, 0.001f, 4);
    V->Owner()->Enable(enabled);

    // Light maps
    V = PHelper().CreateFloat(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Pixel per meter"), &m_LevelOp.m_BuildParams.m_lm_pixels_per_meter, 0.f, 20.f);
    V->Owner()->Enable(enabled);
    V = PHelper().CreateU32(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Error (LM collapsing)"), &m_LevelOp.m_BuildParams.m_lm_rms, 0, 255);
    V->Owner()->Enable(enabled);
    V = PHelper().CreateU32(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Error (LM zero)"), &m_LevelOp.m_BuildParams.m_lm_rms_zero, 0, 255);
    V->Owner()->Enable(enabled);
    V = PHelper().CreateToken32(items, PrepareKey(pref, "Scene\\Build options\\Lighting\\Jitter samples"), &m_LevelOp.m_BuildParams.m_lm_jitter_samples, js_token);
    V->Owner()->Enable(enabled);

    // tools options
    {
        SceneToolsMapPairIt _I = FirstTool();
        SceneToolsMapPairIt _E = LastTool();
        for (; _I != _E; _I++)
        {
            ESceneToolBase* mt = _I->second;
            if ((_I->first != OBJCLASS_DUMMY) && mt)
            {
                mt->FillProp(mt->ClassDesc(), items);
            }
        }
    }
}

void EScene::FillPropObjects(LPCSTR pref, PropItemVec& items, ObjClassID cls_id)
{
    if (OBJCLASS_DUMMY == cls_id)
    {
        SceneToolsMapPairIt _I = FirstTool();
        SceneToolsMapPairIt _E = LastTool();
        for (; _I != _E; _I++)
        {
            ESceneToolBase* mt = _I->second;
            if ((_I->first != OBJCLASS_DUMMY) && mt)
            {
                mt->FillPropObjects(mt->ClassDesc(), items);
            }
        }
    }
    else
    {
        ESceneToolBase* mt = GetTool(cls_id);
        if (mt)
        {
            mt->FillPropObjects("", items);
        }
    }
}
