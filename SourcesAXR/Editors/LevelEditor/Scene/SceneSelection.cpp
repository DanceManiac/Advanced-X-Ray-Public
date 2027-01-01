// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene
#include "../../../xrCore/xrCore.h"
#include "Scene.h"
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Tools/Base/ESceneCustomMTools.h"
#include "../UI/UIMainForm.h"
#include "../UI/UILeftBarForm.h"

void EScene::RegisterSceneTools(ESceneToolBase* mt)
{
    m_SceneTools[mt->FClassID] = mt;
    mt->OnCreate();
}
void EScene::DestroySceneTools()
{
    SceneToolsMapPairIt _I = m_SceneTools.begin();
    SceneToolsMapPairIt _E = m_SceneTools.end();
    for (; _I != _E; _I++)
    {
        if (_I->second)
        {
            _I->second->Clear(false);
            _I->second->OnDestroy();
        }

        xr_delete(_I->second);
    }
    m_SceneTools.clear();
    m_ESO_SnapObjects.clear();
}
void EScene::OnFrame(float dT)
{
    if (m_SceneTools.empty())
        return;
    if (locked())
        return;

    SceneToolsMapPairIt t_it  = m_SceneTools.begin();
    SceneToolsMapPairIt t_end = m_SceneTools.end();
    for (; t_it != t_end; t_it++)
        if (t_it->second && t_it->second->IsEnabled() && t_it->second->IsVisible())
            t_it->second->OnFrame();

    if (m_RTFlags.test(flUpdateSnapList))
        UpdateSnapListReal();
}

void EScene::OnObjectsUpdate()
{
    SceneToolsMapPairIt t_it  = m_SceneTools.begin();
    SceneToolsMapPairIt t_end = m_SceneTools.end();
    for (; t_it != t_end; t_it++)
        if (t_it->second)
            t_it->second->OnSceneUpdate();
}
ObjectList* EScene::GetSnapList(bool bIgnoreUse)
{
    ObjClassID      cls = LTools->CurrentClassID();
    ESceneToolBase* mt  = GetTool(cls);
    if (0 == mt)
        return nullptr;
    ObjectList* snap_list = mt->GetSnapList();
    if (!snap_list)
        snap_list = &m_ESO_SnapObjects;

    return bIgnoreUse ? snap_list : (MainForm->GetLeftBarForm()->IsUseSnapList() ? snap_list : NULL);
}
bool EScene::FindObjectInSnapList(CCustomObject* O)
{
    ObjectList* snap_objects = GetSnapList(true);
    return snap_objects ? std::find(snap_objects->begin(), snap_objects->end(), O) != snap_objects->end() : false;
}
int EScene::RaySelect(int flag, ObjClassID classfilter)
{
    if (m_SceneTools.empty())
        return 0;

    float           dist = UI->ZFar();
    ESceneToolBase* mt   = 0;
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
        {
            float range = UI->ZFar();
            _I->second->RaySelect(flag, range, UI->m_CurrentRStart, UI->m_CurrentRDir, TRUE);
            if (range < dist)
            {
                dist = range;
                mt   = _I->second;
            }
        }
    }
    else
    {
        mt = GetTool(classfilter);
    }
    int count = 0;
    dist      = UI->ZFar();
    if (mt)
        count = mt->RaySelect(flag, dist, UI->m_CurrentRStart, UI->m_CurrentRDir, FALSE);
    return count;

}
void EScene::SelectObjects(bool flag, ObjClassID classfilter)
{
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
            if (_I->second)
                _I->second->SelectObjects(flag);
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt)
            mt->SelectObjects(flag);
    }

    UI->RedrawScene();
}

int EScene::FrustumSelect(int flag, ObjClassID classfilter)
{
    CFrustum frustum;
    int      count = 0;
    if (!LUI->SelectionFrustum(frustum))
        return 0;

    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; ++_I)
            if (_I->second)
                count += _I->second->FrustumSelect(flag, frustum);
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt)
            count += mt->FrustumSelect(flag, frustum);
    }

    UI->RedrawScene();
    return count;
}

void EScene::InvertSelection(ObjClassID classfilter)
{
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; ++_I)
            if (_I->second)
                _I->second->InvertSelection();
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt)
            mt->InvertSelection();
    }
    UI->RedrawScene();
}

void EScene::RemoveSelection(ObjClassID classfilter)
{
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
            if (_I->second && _I->second->IsEditable())
                _I->second->RemoveSelection();
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt && mt->IsEditable())
            mt->RemoveSelection();
    }
    UI->UpdateScene(true);
}

int EScene::SelectionCount(bool testflag, ObjClassID classfilter)
{
    int count = 0;

    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
            if (_I->second)
                count += _I->second->SelectionCount(testflag);
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt)
            count += mt->SelectionCount(testflag);
    }

    return count;
}

void EScene::ShowObjects(bool flag, ObjClassID classfilter, bool bAllowSelectionFlag, bool bSelFlag)
{
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
            if (_I->second)
                _I->second->ShowObjects(flag, bAllowSelectionFlag, bSelFlag);
    }
    else
    {
        ESceneToolBase* mt = GetTool(classfilter);
        if (mt)
            mt->ShowObjects(flag, bAllowSelectionFlag, bSelFlag);
    }
    UI->RedrawScene();
}

void EScene::SynchronizeObjects()
{
    SceneToolsMapPairIt _I = m_SceneTools.begin();
    SceneToolsMapPairIt _E = m_SceneTools.end();
    for (; _I != _E; _I++)
        if (_I->second)
            _I->second->OnSynchronize();
}

void EScene::ZoomExtents(ObjClassID cls, BOOL bSel)
{
    Fbox BB;
    BB.invalidate();
    if (cls == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; _I++)
            if (_I->second)
            {
                Fbox bb;
                bb.invalidate();
                _I->second->GetBBox(bb, bSel);
                if (bb.is_valid())
                    BB.merge(bb);
            }
    }
    else
    {
        ESceneToolBase* mt = GetTool(cls);
        if (mt)
            mt->GetBBox(BB, bSel);
    }
    if (BB.is_valid())
        UI->Camera.ZoomExtents(BB);
    else
        ELog.Msg(mtError, "& Can't calculate bounding box. Nothing selected or some object unsupported this function.");
}
