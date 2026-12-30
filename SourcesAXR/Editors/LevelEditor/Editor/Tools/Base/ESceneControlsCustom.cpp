// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Base
#include "ESceneCustomOTools.h"
#include "ESceneControlsCustom.h"
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../Entry/CustomObject.h"
#include "../../../UI/UIMainForm.h"
#include "../../../UI/UILeftBarForm.h"
#include "../../../Scene/Scene.h"
#include "../../../../xrECore/Editor/pick_defs.h"
TUI_CustomControl::TUI_CustomControl(int st, int act, ESceneToolBase* parent)
{
    parent_tool = parent;
    VERIFY(parent);
    sub_target    = st;
    action        = act;
    bBoxSelection = false;
}

bool TUI_CustomControl::Start(TShiftState _Shift)
{
    switch (action)
    {
        case etaSelect:
            return SelectStart(_Shift);
        case etaAdd:
            return AddStart(_Shift);
        case etaMove:
            return MovingStart(_Shift);
        case etaRotate:
            return RotateStart(_Shift);
        case etaScale:
            return ScaleStart(_Shift);
    }
    return false;
}
bool TUI_CustomControl::End(TShiftState _Shift)
{
    switch (action)
    {
        case etaSelect:
            return SelectEnd(_Shift);
        case etaAdd:
            return AddEnd(_Shift);
        case etaMove:
            return MovingEnd(_Shift);
        case etaRotate:
            return RotateEnd(_Shift);
        case etaScale:
            return ScaleEnd(_Shift);
    }
    return false;
}
void TUI_CustomControl::Move(TShiftState _Shift)
{
    switch (action)
    {
        case etaSelect:
            SelectProcess(_Shift);
            break;
        case etaAdd:
            AddProcess(_Shift);
            break;
        case etaMove:
            MovingProcess(_Shift);
            break;
        case etaRotate:
            RotateProcess(_Shift);
            break;
        case etaScale:
            ScaleProcess(_Shift);
            break;
    }
}
bool TUI_CustomControl::HiddenMode()
{
    switch (action)
    {
        case etaSelect:
            return false;
        case etaAdd:
            return false;
        case etaMove:
            return true;
        case etaRotate:
            return true;
        case etaScale:
            return true;
    }
    return false;
}

CCustomObject* TUI_CustomControl::DefaultAddObject(TShiftState Shift, TBeforeAppendCallback before, TAfterAppendCallback after)
{
    if (Shift == ssRBOnly)
    {
        ExecCommand(COMMAND_SHOWCONTEXTMENU, parent_tool->FClassID);
        return 0;
    }
    Fvector        p, n;
    CCustomObject* obj = 0;
    if (LUI->PickGround(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
    {
        // before callback
        SBeforeAppendCallbackParams P;
        if (before && !before(&P))
            return 0;

        string256 namebuffer;
        LUI->Scene.GenObjectName(parent_tool->FClassID, namebuffer, P.name_prefix.c_str());
        obj = LUI->Scene.GetOTool(parent_tool->FClassID)->CreateObject(P.data, namebuffer);
        if (!obj || !obj->Valid())
        {
            xr_delete(obj);
            return 0;
        }
        // after callback
        if (after && !after(Shift, obj))
        {
            xr_delete(obj);
            return 0;
        }
        obj->MoveTo(p, n);
        LUI->Scene.SelectObjects(false, parent_tool->FClassID);
        LUI->Scene.AppendObject(obj);
        if (Shift & ssCtrl)
            ExecCommand(COMMAND_SHOW_PROPERTIES);
        if (!(Shift & ssAlt))
            ResetActionToSelect();
    }
    return obj;
}

bool TUI_CustomControl::AddStart(TShiftState Shift)
{
    DefaultAddObject(Shift, 0);
    return false;
}
void TUI_CustomControl::AddProcess(TShiftState _Shift) {}

bool TUI_CustomControl::AddEnd(TShiftState _Shift)
{
    return true;
}

bool TUI_CustomControl::CheckSnapList(TShiftState Shift)
{
    if (MainForm->GetLeftBarForm()->IsSnapListMode())
    {
        CCustomObject* O = LUI->Scene.RayPickObject(UI->ZFar(), UI->m_CurrentRStart, UI->m_CurrentRDir, OBJCLASS_SCENEOBJECT, 0, 0);
        if (O)
        {
            if (LUI->Scene.FindObjectInSnapList(O))
            {
                if (Shift & ssAlt)
                {
                    LUI->Scene.DelFromSnapList(O);
                }
                else if (Shift & ssCtrl)
                {
                    LUI->Scene.DelFromSnapList(O);
                }
            }
            else
            {
                if (!(Shift & (ssCtrl | ssAlt)))
                {
                    LUI->Scene.AddToSnapList(O);
                }
                else if (Shift & ssCtrl)
                {
                    LUI->Scene.AddToSnapList(O);
                }
            }
            return true;
        }
        else
        {
            return false;
        }
    }
    return false;
}

//------------------------------------------------------------------------------
// total select
//------------------------------------------------------------------------------
bool TUI_CustomControl::SelectStart(TShiftState Shift)
{
    ObjClassID cls = LTools->CurrentClassID();

    if (CheckSnapList(Shift))
        return false;
    if (Shift == ssRBOnly)
    {
        ExecCommand(COMMAND_SHOWCONTEXTMENU, parent_tool->FClassID);
        return false;
    }
    if (!((Shift & ssCtrl) || (Shift & ssAlt)))
        LUI->Scene.SelectObjects(false, cls);

    int cnt       = LUI->Scene.RaySelect((Shift & ssCtrl) ? -1 : (Shift & ssAlt) ? 0 : 1, parent_tool->FClassID);
    bBoxSelection = ((0 != cnt) && ((Shift & ssCtrl) || (Shift & ssAlt))) || (0 == cnt);
    if (bBoxSelection)
    {
        UI->EnableSelectionRect(true);
        UI->UpdateSelectionRect(UI->m_StartCp, UI->m_CurrentCp);
        return true;
    }
    return false;
}

void TUI_CustomControl::SelectProcess(TShiftState _Shift)
{
    if (bBoxSelection)
        UI->UpdateSelectionRect(UI->m_StartCp, UI->m_CurrentCp);
}

bool TUI_CustomControl::SelectEnd(TShiftState _Shift)
{
    if (bBoxSelection)
    {
        UI->EnableSelectionRect(false);
        bBoxSelection = false;
        LUI->Scene.FrustumSelect(_Shift & ssAlt ? 0 : 1, LTools->CurrentClassID());
    }
    return true;
}

//------------------------------------------------------------------------------------
// moving
//------------------------------------------------------------------------------------
bool TUI_CustomControl::MovingStart(TShiftState Shift)
{
    ObjClassID cls = LTools->CurrentClassID();

    if (Shift == ssRBOnly)
    {
        ExecCommand(COMMAND_SHOWCONTEXTMENU, parent_tool->FClassID);
        return false;
    }
    if (LUI->Scene.SelectionCount(true, cls) == 0)
        return false;

    if (Shift & ssCtrl)
    {
        ObjectList lst;
        if (LUI->Scene.GetQueryObjects(lst, LTools->CurrentClassID(), 1, 1, 0))
        {
            if (lst.size() == 1)
            {
                Fvector p, n;
                // UI->IR_GetMousePosReal(EDevice->m_hWnd, UI->m_CurrentCp);
                UI->m_CurrentCp = UI->GetRenderMousePosition();
                UI->Camera.MouseRayFromPoint(UI->m_CurrentRStart, UI->m_CurrentRDir, UI->m_CurrentCp);
                if (LUI->PickGround(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                {
                    for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                        (*_F)->MoveTo(p, n);
                    LUI->Scene.UndoSave();
                }
            }
            else
            {
                Fvector p, n;
                Fvector D = {0, -1, 0};
                for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                {
                    if (LUI->PickGround(p, (*_F)->GetPosition(), D, 1, &n))
                    {
                        (*_F)->MoveTo(p, n);
                    }
                }
            }
        }
        return false;
    }
    else
    {
        if (etAxisY == Tools->GetAxis())
        {
            m_MovingXVector.set(0, 0, 0);
            m_MovingYVector.set(0, 1, 0);
        }
        else
        {
            m_MovingXVector.set(UI->Camera.GetRight());
            m_MovingXVector.y = 0;
            m_MovingYVector.set(UI->Camera.GetDirection());
            m_MovingYVector.y = 0;
            m_MovingXVector.normalize_safe();
            m_MovingYVector.normalize_safe();
        }
        m_MovingReminder.set(0, 0, 0);
    }
    return true;
}

bool TUI_CustomControl::DefaultMovingProcess(TShiftState Shift, Fvector& amount)
{
    if ((Shift & ssLeft) || (Shift & ssRight))
    {
        amount.mul(m_MovingXVector, UI->m_MouseSM * UI->m_DeltaCpH.x);
        amount.mad(amount, m_MovingYVector, -UI->m_MouseSM * UI->m_DeltaCpH.y);

        if (Tools->GetSettings(etfMSnap))
        {
            CHECK_SNAP(m_MovingReminder.x, amount.x, Tools->m_MoveSnap);
            CHECK_SNAP(m_MovingReminder.y, amount.y, Tools->m_MoveSnap);
            CHECK_SNAP(m_MovingReminder.z, amount.z, Tools->m_MoveSnap);
        }

        if (!(etAxisX == Tools->GetAxis()) && !(etAxisZX == Tools->GetAxis()))
            amount.x = 0.f;
        if (!(etAxisZ == Tools->GetAxis()) && !(etAxisZX == Tools->GetAxis()))
            amount.z = 0.f;
        if (!(etAxisY == Tools->GetAxis()))
            amount.y = 0.f;

        return (amount.square_magnitude() > EPS_S);
    }
    return false;
}

void TUI_CustomControl::MovingProcess(TShiftState _Shift)
{
    Fvector amount;
    if (DefaultMovingProcess(_Shift, amount))
    {
        ObjectList lst;
        if (LUI->Scene.GetQueryObjects(lst, LTools->CurrentClassID(), 1, 1, 0))
            for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                (*_F)->Move(amount);
    }
}

bool TUI_CustomControl::MovingEnd(TShiftState _Shift)
{
    LUI->Scene.UndoSave();
    return true;
}

//------------------------------------------------------------------------------------
// rotate
//------------------------------------------------------------------------------------
bool TUI_CustomControl::RotateStart(TShiftState Shift)
{
    ObjClassID cls = LTools->CurrentClassID();

    if (Shift == ssRBOnly)
    {
        ExecCommand(COMMAND_SHOWCONTEXTMENU, parent_tool->FClassID);
        return false;
    }
    if (LUI->Scene.SelectionCount(true, cls) == 0)
        return false;

    m_RotateVector.set(0, 0, 0);
    if (etAxisX == Tools->GetAxis())
        m_RotateVector.set(1, 0, 0);
    else if (etAxisY == Tools->GetAxis())
        m_RotateVector.set(0, 1, 0);
    else if (etAxisZ == Tools->GetAxis())
        m_RotateVector.set(0, 0, 1);
    m_fRotateSnapAngle = 0;
    return true;
}

void TUI_CustomControl::RotateProcess(TShiftState _Shift)
{
    if (_Shift & ssLeft)
    {
        float amount = -UI->m_DeltaCpH.x * UI->m_MouseSR;

        if (Tools->GetSettings(etfASnap))
            CHECK_SNAP(m_fRotateSnapAngle, amount, Tools->m_RotateSnapAngle);

        ObjectList lst;
        if (LUI->Scene.GetQueryObjects(lst, LTools->CurrentClassID(), 1, 1, 0))
            for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                if (Tools->GetSettings(etfCSParent))
                {
                    (*_F)->RotateParent(m_RotateVector, amount);
                }
                else
                {
                    (*_F)->RotateLocal(m_RotateVector, amount);
                }
    }
}
bool TUI_CustomControl::RotateEnd(TShiftState _Shift)
{
    LUI->Scene.UndoSave();
    return true;
}

//------------------------------------------------------------------------------
// scale
//------------------------------------------------------------------------------
bool TUI_CustomControl::ScaleStart(TShiftState Shift)
{
    ObjClassID cls = LTools->CurrentClassID();
    if (Shift == ssRBOnly)
    {
        ExecCommand(COMMAND_SHOWCONTEXTMENU, parent_tool->FClassID);
        return false;
    }
    if (LUI->Scene.SelectionCount(true, cls) == 0)
        return false;
    return true;
}

void TUI_CustomControl::ScaleProcess(TShiftState _Shift)
{
    float dy = UI->m_DeltaCpH.x * UI->m_MouseSS;
    if (dy > 1.f)
        dy = 1.f;
    else if (dy < -1.f)
        dy = -1.f;

    Fvector amount;
    amount.set(dy, dy, dy);

    if (Tools->GetSettings(etfScaleFixed))
    {
        CHECK_SNAP(Tools->m_fScaleFixedValue.x, amount.x, Tools->m_ScaleFixed);
        CHECK_SNAP(Tools->m_fScaleFixedValue.y, amount.y, Tools->m_ScaleFixed);
        CHECK_SNAP(Tools->m_fScaleFixedValue.z, amount.z, Tools->m_ScaleFixed);
    }

    if (Tools->GetSettings(etfNUScale))
    {
        if (!(etAxisX == Tools->GetAxis()) && !(etAxisZX == Tools->GetAxis()))
            amount.x = 0.f;
        if (!(etAxisZ == Tools->GetAxis()) && !(etAxisZX == Tools->GetAxis()))
            amount.z = 0.f;
        if (!(etAxisY == Tools->GetAxis()))
            amount.y = 0.f;
    }

    ObjectList lst;
    if (LUI->Scene.GetQueryObjects(lst, LTools->CurrentClassID(), 1, 1, 0))
        for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
            (*_F)->Scale(amount);
}

bool TUI_CustomControl::ScaleEnd(TShiftState _Shift)
{
    LUI->Scene.UndoSave();
    return true;
}
