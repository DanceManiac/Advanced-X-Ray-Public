// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Group/ESceneGroupTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Group/GroupObject.h"
#include "../../Tools/Group/ESceneGroupTools.h"
#include "../../Tools/Group/ESceneGroupControls.h"
#include "../../../UI/Tools/UIGroupTool.h"
#include "../../../../xrECore/Editor/EThumbnail.h"

void ESceneGroupTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    AddControl(xr_new<TUI_ControlGroupAdd>(estDefault, etaAdd, this));
    // frame
    pForm                              = xr_new<UIGroupTool>();
    ((UIGroupTool*)pForm)->ParentTools = this;
}

void ESceneGroupTool::RemoveControls()
{
    inherited::RemoveControls();
}

void ESceneGroupTool::UngroupObjects(bool bUndo)
{
    ObjectList lst     = m_Objects;
    int        sel_cnt = 0;
    if (!lst.empty())
    {
        bool bModif = false;
        for (ObjectIt it = lst.begin(); it != lst.end(); ++it)
        {
            if ((*it)->Selected())
            {
                sel_cnt++;
                CGroupObject* obj = dynamic_cast<CGroupObject*>(*it);
                VERIFY(obj);
                if (obj->CanUngroup(true))
                {
                    obj->UngroupObjects();
                    LUI->Scene.RemoveObject(obj, false, true);
                    xr_delete(obj);
                    bModif = true;
                }
                else
                    Msg("! Can't ungroup object: '%s'.", obj->GetName());
            }
        }
        if (bUndo && bModif)
            LUI->Scene.UndoSave();
    }
    if (0 == sel_cnt)
        Msg("& Nothing selected.");
}

BOOL ESceneGroupTool::_RemoveObject(CCustomObject* object)
{
    inherited::_RemoveObject(object);

    CGroupObject* go = dynamic_cast<CGroupObject*>(object);
    go->Clear1();
    return TRUE;
}

void ESceneGroupTool::GroupObjects(bool bUndo)
{
    string256 namebuffer;
    LUI->Scene.GenObjectName(OBJCLASS_GROUP, namebuffer);
    CGroupObject* group = xr_new<CGroupObject>((LPVOID)0, namebuffer);

    // validate objects
    ObjectList    lst;
    if (LUI->Scene.GetQueryObjects(lst, OBJCLASS_DUMMY, 1, 1, 0))
        group->GroupObjects(lst);

    if (group->ObjectInGroupCount())
    {
        Msg("Group '%s' successfully created.\nContain %d object(s)", group->GetName(), group->ObjectInGroupCount());
        LUI->Scene.AppendObject(group, bUndo);
    }
    else
    {
        Msg("! Group can't be created.");
        xr_delete(group);
    }
}

void ESceneGroupTool::CenterToGroup()
{
    ObjectList& lst = m_Objects;
    if (!lst.empty())
    {
        for (ObjectIt it = lst.begin(); it != lst.end(); ++it)
            ((CGroupObject*)(*it))->UpdatePivot(0, true);

        LUI->Scene.UndoSave();
    }
}

void FillGroupItems(ChooseItemVec& items, void* param)
{
    CGroupObject* group = (CGroupObject*)param;
    ObjectList    grp_lst;
    group->GetObjects(grp_lst);

    for (ObjectIt it = grp_lst.begin(); it != grp_lst.end(); ++it)
        items.push_back(SChooseItem((*it)->GetName(), ""));
}
void ESceneGroupTool::OnDrawUI()
{
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it) && (*m_ChooseIt)->Selected())
        {
            if (UIChooseForm::IsActive())
            {
                bool      ok;
                xr_string name;
                if (UIChooseForm::GetResult(ok, name))
                {
                    m_ChooseCnt++;
                    if (ok)
                    {
                        ((CGroupObject*)(*m_ChooseIt))->UpdatePivot(name.c_str(), false);
                    }
                    m_ChooseIt++;
                }
                UIChooseForm::Update();
            }
            else
            {
                UIChooseForm::SelectItem(smCustom, 1, "", FillGroupItems, *m_ChooseIt);
            }
        }
        else
        {
            m_ChooseIt++;
        }
    }
    if (m_ChooseIt == m_Objects.end())
    {
        if (0 == m_ChooseCnt)
            Msg("& Nothing selected.");
        else
            LUI->Scene.UndoSave();
        UI->seqDrawUI.Remove(this);
    }
}
void ESceneGroupTool::AlignToObject()
{
    m_ChooseIt  = m_Objects.begin();
    m_ChooseCnt = 0;
    UI->seqDrawUI.Add(this);
}

CCustomObject* ESceneGroupTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CGroupObject>(data, name);
    O->FParentTools  = this;
    return O;
}

void ESceneGroupTool::ReloadRefsSelectedObject()
{
    ObjectList lst     = m_Objects;
    int        sel_cnt = 0;
    if (!lst.empty())
    {
        LTools->CommitSceneObjects();
        bool bModif = false;
        for (ObjectIt it = lst.begin(); it != lst.end(); ++it)
        {
            if ((*it)->Selected())
            {
                sel_cnt++;
                CGroupObject* obj = dynamic_cast<CGroupObject*>(*it);
                VERIFY(obj);
                if (obj->UpdateReference(true))
                {
                    bModif = true;
                }
                else
                {
                    Msg("! Can't reload group: '%s'.", obj->GetName());
                }
            }
        }
        if (bModif)
        {
            LTools->RestoreSectors();
            LUI->Scene.UndoSave();
        }
    }
    if (0 == sel_cnt)
        Msg("& Nothing selected.");
}

void ESceneGroupTool::SaveSelectedObject()
{
    u32 scnt = SelectionCount(true);
    if (scnt == 0)
    {
        Msg("& No object(s) selected.");
        return;
    }
    else if (scnt > 1)
    {
        if (mrYes != ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Process multiple objects?"))
            return;
    }

    CGroupObject* obj = 0;
    // find single selected object
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it)->Selected())
        {
            obj = dynamic_cast<CGroupObject*>(*it);

            xr_string fn;
            if (scnt == 1)
            {
                fn = obj->RefName();
                if (!EFS.GetSaveName("$groups$", fn))
                    return;
            }
            else
            {
                string_path S;
                FS.update_path(S, "$groups$", obj->RefName());
                fn = S;
                fn += ".group";
            }

            IWriter* W = FS.w_open(fn.c_str());
            if (W)
            {
                obj->SaveStream(*W);
                FS.w_close(W);
            }
            else
                Msg("! Cant write file [%s]", fn.c_str());
        }
    }
}

void ESceneGroupTool::SetCurrentObject(LPCSTR nm)
{
    m_CurrentObject = nm;
    /*	TfraGroup* frame			=(TfraGroup*)pFrame;
        frame->lbCurrent->Caption 	= m_CurrentObject.c_str();*/
}

void ESceneGroupTool::OnActivate()
{
    inherited::OnActivate();
    /*TfraGroup* frame			= (TfraGroup*)pFrame;
    frame->lbCurrent->Caption 	= m_CurrentObject.c_str();*/
}

void ESceneGroupTool::MakeThumbnail()
{
    if (SelectionCount(true) == 1)
    {
        CGroupObject* object = 0;
        for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); it++)
        {
            if ((*it)->Selected())
            {
                object = dynamic_cast<CGroupObject*>(*it);
                break;
            }
        }
        VERIFY(object);
        object->Select(false);
        // save render params
        Flags32 old_flag = UI->ViewFlags;
        // set render params
        UI->ViewFlags.set(rsDrawGrid, FALSE);

        U32Vec pixels;
        u32    w = 512, h = 512;
        if (UI->MakeScreenshot(pixels, w, h))
        {
            xr_string  tex_name = EFS.ChangeFileExt(object->RefName(), ".thm");
            SStringVec lst;

            ObjectList grp_lst;
            object->GetObjects(grp_lst);

            for (ObjectIt it = grp_lst.begin(); it != grp_lst.end(); ++it)
                lst.push_back((*it)->GetName());

            EGroupThumbnail tex(tex_name.c_str(), false);
            tex.CreateFromData(pixels.data(), w, h, lst);
            string_path fn;
            FS.update_path(fn, "$groups$", object->RefName());
            strcat(fn, ".group");
            tex.Save(FS.get_file_age(fn));
        }
        else
        {
            Msg("! Can't make screenshot.");
        }
        object->Select(true);
        // restore render params
        UI->ViewFlags = old_flag;
        UI->RedrawScene();
    }
    else
    {
        Msg("& Select 1 GroupObject.");
    }
}
