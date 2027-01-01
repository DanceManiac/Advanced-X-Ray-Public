// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/LevelPreferences.cpp
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../../../xrECore/Editor/EditorPreferences.h"
#include "LevelPreferences.h"
#include "../Tools/Base/ESceneCustomMTools.h"

void CLevelPreferences::Load(CInifile* I)
{
    inherited::Load(I);
    {
        OpenObjectList = R_BOOL_SAFE("windows", "object_list", false);
    }
    {
        OpenProperties = R_BOOL_SAFE("windows", "properties", true);
    }
    {
        OpenWorldProperties = R_BOOL_SAFE("windows", "world_properties", true);
    }
    auto _I = LUI->Scene.FirstTool();
    auto _E = LUI->Scene.LastTool();
    for (; _I != _E; _I++)
        if (_I->second && (_I->first != OBJCLASS_DUMMY))
            _I->second->m_EditFlags.flags = R_U32_SAFE("targets", _I->second->ClassName(), _I->second->m_EditFlags.flags);
}

void CLevelPreferences::Save(CInifile* I)
{
    inherited::Save(I);
    I->w_bool("windows", "object_list", OpenObjectList);
    I->w_bool("windows", "properties", OpenProperties);
    I->w_bool("windows", "world_properties", OpenWorldProperties);
    auto _I = LUI->Scene.FirstTool();
    auto _E = LUI->Scene.LastTool();
    for (; _I != _E; _I++)
        if (_I->second && (_I->first != OBJCLASS_DUMMY))
            I->w_u32("targets", _I->second->ClassName(), _I->second->m_EditFlags.get());
}

void CLevelPreferences::OnEnabledChange(PropValue* prop)
{
    ESceneToolBase* M = LUI->Scene.GetTool(prop->tag);
    VERIFY(M);
    const BOOL Enable = M->IsEnabled();
    M->m_EditFlags.set(ESceneToolBase::flEnable, !Enable);
    ExecCommand(COMMAND_ENABLE_TARGET, prop->tag, Enable);
}

void CLevelPreferences::OnReadonlyChange(PropValue* prop)
{
    ESceneToolBase* M = LUI->Scene.GetTool(prop->tag);
    VERIFY(M);
    const BOOL ReadOnly = M->IsForceReadonly();
    M->m_EditFlags.set(ESceneToolBase::flForceReadonly, !ReadOnly);
    ExecCommand(COMMAND_READONLY_TARGET, prop->tag, ReadOnly);
}

void CLevelPreferences::FillProp(PropItemVec& items)
{
    inherited::FillProp(items);
    auto _I = LUI->Scene.FirstTool();
    auto _E = LUI->Scene.LastTool();
    for (; _I != _E; _I++)
        if (_I->second && (_I->first != OBJCLASS_DUMMY))
        {
            if (_I->second->AllowEnabling())
            {
                PropValue* V = PHelper().CreateFlag32(items, PrepareKey("Scene\\Targets\\Enable", _I->second->ClassDesc()), &_I->second->m_EditFlags, ESceneToolBase::flEnable);
                V->tag       = _I->second->FClassID;
                V->OnChangeEvent.bind(this, &CLevelPreferences::OnEnabledChange);
            }
            PropValue* V = PHelper().CreateFlag32(items, PrepareKey("Scene\\Targets\\Read Only", _I->second->ClassDesc()), &_I->second->m_EditFlags, ESceneToolBase::flForceReadonly);
            V->tag       = _I->second->FClassID;
            V->OnChangeEvent.bind(this, &CLevelPreferences::OnReadonlyChange);
        }
}
