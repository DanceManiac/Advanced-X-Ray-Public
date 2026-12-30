// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/SceneUtil.cpp
#include "../../../xrCore/xrCore.h"
#include "Scene.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Entry/CustomObject.h"
#include "../Editor/Tools/Base/ESceneCustomOTools.h"

CCustomObject* EScene::FindObjectByName(LPCSTR name, ObjClassID classfilter)
{
    if (!name)
        return NULL;

    CCustomObject* object = 0;
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; ++_I)
        {
            ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);

            if (mt && (0 != (object = mt->FindObjectByName(name))))
                return object;
        }
    }
    else
    {
        ESceneCustomOTool* mt = GetOTool(classfilter);
        VERIFY(mt);
        if (mt && (0 != (object = mt->FindObjectByName(name))))
            return object;
    }
    return object;
}

CCustomObject* EScene::FindObjectByName(LPCSTR name, CCustomObject* pass_object)
{
    CCustomObject*      object = 0;
    SceneToolsMapPairIt _I     = m_SceneTools.begin();
    SceneToolsMapPairIt _E     = m_SceneTools.end();
    for (; _I != _E; _I++)
    {
        ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
        if (mt && (0 != (object = mt->FindObjectByName(name, pass_object))))
            return object;
    }
    return 0;
}


void EScene::GenObjectName(ObjClassID cls_id, char* buffer, const char* pref)
{
    for (int i = 0; true; i++)
    {
        bool      result;
        string256 temp;
        if (pref && pref[0])
        {
            if (i == 0)
            {
                xr_strcpy(temp, pref);
            }
            else
            {
                xr_sprintf(temp, "%s_%02d", pref, i - 1);
            }
        }
        else
        {
            ESceneCustomOTool* ot = GetOTool(cls_id);
            VERIFY(ot);
            xr_sprintf(temp, "%s_%02d", ot->ClassName(), i);
        }

        result = FindObjectByName(temp, nullptr) != nullptr;
        if (!result)
        {
            xr_strcpy(buffer, 256, temp);
            return;
        }
    }
}
void EScene::OnShowHint(SStringVec& dest)
{
    CCustomObject* obj = RayPickObject(UI->ZFar(), UI->m_CurrentRStart, UI->m_CurrentRDir, LTools->CurrentClassID(), 0, 0);
    if (obj)
        obj->OnShowHint(dest);
}
void CLevelTool::OnShowHint(SStringVec& ss)
{
    Scene.OnShowHint(ss);
}
