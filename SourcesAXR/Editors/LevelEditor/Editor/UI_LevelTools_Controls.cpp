// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/UI_LevelTools.cpp and UI_LevelMain.cpp
#include "UI_LevelTools.h"
#include "../../../xrEngine/device.h"
#include "UI_LevelMain.h"
#include "Tools/Base/ESceneCustomMTools.h"
#include "Tools/Base/ESceneControlsCustom.h"
#include "../Scene/Scene.h"
#include "../UI/UIMainForm.h"
#include "../UI/UILPropertiesFrom.h"
#include "../UI/ObjectList/UIObjectList.h"

#define DETACH_FRAME(a) \
    if (a)              \
    {                   \
        a = 0;          \
    }
#define ATTACH_FRAME(a, b) \
    if (a)                 \
    {                      \
        b = a;             \
    }


void CLevelTool::OnFrame()
{
    PollCompiler();
    FinishPlayBuild();
    Scene.OnFrame(Device.fTimeDelta);
    SoundManager.OnFrame();
    EEditorState est = UI->GetEState();
    if ((est == esEditScene) || (est == esEditLibrary) || (est == esEditLightAnim))
    {
        // if (true /*!UI->IsMouseCaptured()*/)
        if (!UI->IsMouseCaptured() && !UI->IsMouseInUse())
        {
            // если нужно изменить target выполняем после того как мышь освободится
            if (m_Flags.is(flChangeTarget))
                RealSetTarget(iNeedTarget, iNeedSubTarget, false);
            // если нужно изменить action выполняем после того как мышь освободится
            if (m_Flags.is(flChangeAction))
                RealSetAction(ETAction(iNeedAction));
        }
        if (m_Flags.is(flUpdateProperties))
            RealUpdateProperties();
        if (m_Flags.is(flUpdateObjectList))
            RealUpdateObjectList();
        // TfrmEditLightAnim::OnIdle();
    }

    if (IsGameRunning() && WaitForSingleObject(m_GameProcess.hProcess, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(m_GameProcess.hProcess);
        if (m_GameProcess.hThread)
            CloseHandle(m_GameProcess.hThread);
        m_GameProcess = {};
    }
}

void CLevelTool::Reset()
{
    RealSetTarget(GetTarget(), estDefault, true);
}

bool CLevelTool::MouseStart(TShiftState Shift)
{
    inherited::MouseStart(Shift);
    if (pCurTool && pCurTool->pCurControl)
    {
        if ((pCurTool->pCurControl->Action() != etaSelect) && (!pCurTool->IsEditable() || !pCurTool->AllowMouseStart() || (pCurTool->FClassID == OBJCLASS_DUMMY)))
            return false;

        return pCurTool->pCurControl->Start(Shift);
    }
    return false;
}

void CLevelTool::MouseMove(TShiftState Shift)
{
    inherited::MouseMove(Shift);
    if (pCurTool && pCurTool->pCurControl)
    {
        if (HiddenMode())
            ExecCommand(COMMAND_UPDATE_PROPERTIES);

        pCurTool->pCurControl->Move(Shift);
    }
}

bool CLevelTool::MouseEnd(TShiftState Shift)
{
    inherited::MouseEnd(Shift);
    if (pCurTool && pCurTool->pCurControl)
    {
        if (HiddenMode())
            ExecCommand(COMMAND_UPDATE_PROPERTIES);

        return pCurTool->pCurControl->End(Shift);
    }
    return false;
}

void CLevelTool::OnObjectsUpdate()
{
    UpdateProperties(false);
    if (pCurTool && pCurTool->pCurControl)
        return pCurTool->OnObjectsUpdate();
}

bool CLevelTool::HiddenMode()
{
    if (pCurTool && pCurTool->pCurControl)
        return pCurTool->pCurControl->HiddenMode();
    return false;
}

bool CLevelTool::KeyDown(WORD Key, TShiftState Shift)
{
    if (pCurTool && pCurTool->pCurControl)
        return pCurTool->pCurControl->KeyDown(Key, Shift);

    return false;
}

bool CLevelTool::KeyUp(WORD Key, TShiftState Shift)
{
    if (pCurTool && pCurTool->pCurControl)
        return pCurTool->pCurControl->KeyUp(Key, Shift);

    return false;
}

bool CLevelTool::KeyPress(WORD Key, TShiftState Shift)
{
    if (pCurTool && pCurTool->pCurControl)
        return pCurTool->pCurControl->KeyPress(Key, Shift);

    return false;
}

void CLevelTool::RealSetAction(ETAction act)
{
    inherited::SetAction(act);
    if (pCurTool)
        pCurTool->SetAction(act);

    ExecCommand(COMMAND_UPDATE_TOOLBAR);
    m_Flags.set(flChangeAction, FALSE);
}

void CLevelTool::SetAction(ETAction act)
{
    // если мышь захвачена - изменим action после того как она освободится
    if (UI->IsMouseCaptured() || UI->IsMouseInUse())
    {
        m_Flags.set(flChangeAction, TRUE);
        iNeedAction = act;
    }
    else
        RealSetAction(act);
}

void CLevelTool::RealSetTarget(ObjClassID tgt, int sub_tgt, bool bForced)
{
    if (bForced || (target != tgt) || (sub_target != sub_tgt))
    {
        ESceneToolBase* Next = Scene.GetTool(tgt);
        if (!Next || !Next->IsEnabled())
        {
            m_Flags.set(flChangeTarget, FALSE);
            return;
        }
        target     = tgt;
        sub_target = sub_tgt;
        if (pCurTool)
        {
            DETACH_FRAME(m_ToolForm);
            pCurTool->OnDeactivate();
        }
        pCurTool = Next;
        VERIFY(pCurTool);
        pCurTool->SetSubTarget(sub_target);

        pCurTool->OnActivate();

        pCurTool->SetAction(GetAction());

        if (pCurTool->IsEditable())
            ATTACH_FRAME(pCurTool->pForm, m_ToolForm);
    }
    UI->RedrawScene();
    // fraLeftBar->ChangeTarget(tgt);
    // fraLeftBar->UpdateSnapList();
    ExecCommand(COMMAND_UPDATE_TOOLBAR);
    m_Flags.set(flChangeTarget, FALSE);
}

void CLevelTool::ResetSubTarget()
{
    VERIFY(pCurTool);
    pCurTool->ResetSubTarget();
}

void CLevelTool::SetTarget(ObjClassID tgt, int sub_tgt)
{
    // если мышь захвачена - изменим target после того как она освободится
    if (UI->IsMouseCaptured() || UI->IsMouseInUse())
    {
        m_Flags.set(flChangeTarget, TRUE);
        if (tgt == OBJCLASS_WAY && sub_tgt == 2 && target == tgt)
        {
            iNeedTarget    = tgt;
            iNeedSubTarget = (sub_target) ? 0 : 1;
        }
        else
        {
            iNeedTarget    = tgt;
            iNeedSubTarget = sub_tgt;
        }
    }
    else
        RealSetTarget(tgt, sub_tgt, false);
}

ObjClassID CLevelTool::CurrentClassID()
{
    return GetTarget();
}

void CLevelTool::ShowProperties(LPCSTR focus_to_item)
{
    RealUpdateProperties();
    if (MainForm)
        MainForm->GetPropertiesFrom()->Open();

    /*
    if (focus_to_item)
        m_Props->FindItem(focus_to_item);
    else
    {
        if (pCurTool && pCurTool->FClassID != OBJCLASS_DUMMY)
        {
            LPCSTR cn = pCurTool->ClassDesc();
            m_Props->FindItem(cn);
        }
    }
    */
    UI->RedrawScene();
}

void CLevelTool::ShowObjectList()
{
    UIObjectList::Show();
}

void CLevelTool::RealUpdateObjectList()
{
    UIObjectList::Refresh();
    m_Flags.set(flUpdateObjectList, FALSE);
}

bool CLevelTool::IsGameRunning()
{
    return m_GameProcess.hProcess;
}
CCommandVar CLevelTool::CommandChangeTarget(CCommandVar p1, CCommandVar p2)
{
    ESceneToolBase* Tool = Scene.GetTool(p1);
    if (Tool && Tool->IsEnabled())
    {
        SetTarget(p1, p2);
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}
CCommandVar CLevelTool::CommandShowObjectList(CCommandVar p1, CCommandVar p2)
{
    if (LUI->GetEState() == esEditScene)
        ShowObjectList();
    return TRUE;
}
void CLevelMain::RealUpdateScene()
{
    inherited::RealUpdateScene();
    if (GetEState() == esEditScene)
    {
        Scene.OnObjectsUpdate();
        LTools->OnObjectsUpdate();
        RedrawScene();
    }
}
