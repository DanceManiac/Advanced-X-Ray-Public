// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/AIMap/ESceneAIMapControls.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../xrEngine/xrLevel.h"
#include "../../../../../xrCore/xrPool.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../../xrEngine/Render.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Tools/AIMap/ESceneAIMapTools.h"
#include "../../Tools/AIMap/ESceneAIMapControls.h"
#include "../../../UI/Tools/UIAIMapTool.h"

// Node Add
TUI_ControlAIMapNodeAdd::TUI_ControlAIMapNodeAdd(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlAIMapNodeAdd::Start(TShiftState Shift)
{
    append_nodes = 0;
    Fvector          p;
    ESceneAIMapTool* S = (ESceneAIMapTool*)parent_tool;
    if (S->PickObjects(p, UI->m_CurrentRStart, UI->m_CurrentRDir, UI->ZFar()))
    {
        S->SelectObjects(false);
        append_nodes = S->AddNode(p, ((UIAIMapTool*)S->pForm)->IsIgnoreConstraints(), ((UIAIMapTool*)S->pForm)->IsAutoLink(), S->m_BrushSize);
        if (Shift & ssAlt)
        {
            if (append_nodes)
                LUI->Scene.UndoSave();
            ResetActionToSelect();
            return false;
        }
        else
            return true;
    }
    return false;
}
void TUI_ControlAIMapNodeAdd::Move(TShiftState _Shift)
{
    Fvector          p;
    ESceneAIMapTool* S = (ESceneAIMapTool*)parent_tool;
    if (S->PickObjects(p, UI->m_CurrentRStart, UI->m_CurrentRDir, UI->ZFar()))
    {
        append_nodes += S->AddNode(p, ((UIAIMapTool*)S->pForm)->IsIgnoreConstraints(), ((UIAIMapTool*)S->pForm)->IsAutoLink(), S->m_BrushSize);
    }
}
bool TUI_ControlAIMapNodeAdd::End(TShiftState _Shift)
{
    if (!(_Shift & ssAlt))
        ResetActionToSelect();
    if (append_nodes)
        LUI->Scene.UndoSave();
    return true;
}

TUI_ControlAIMapNodeMove::TUI_ControlAIMapNodeMove(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlAIMapNodeMove::Start(TShiftState Shift)
{
    if (parent_tool->SelectionCount(true) == 0)
        return false;

    if (etAxisY == Tools->GetAxis())
    {
        m_MovingXVector.set(0, 0, 0);
        m_MovingYVector.set(0, 1, 0);
    }
    else
    {
        m_MovingXVector.set(0, 0, 0);
        m_MovingYVector.set(0, 0, 0);
    }
    m_MovingReminder.set(0, 0, 0);
    return true;
}

void TUI_ControlAIMapNodeMove::Move(TShiftState _Shift)
{
    Fvector amount;
    if (DefaultMovingProcess(_Shift, amount))
    {
        AINodeVec& lst = ((ESceneAIMapTool*)parent_tool)->Nodes();
        for (AINodeIt _F = lst.begin(); _F != lst.end(); _F++)
            if ((*_F)->flags.is(SAINode::flSelected))
            {
                (*_F)->Pos.add(amount);
                (*_F)->Plane.build((*_F)->Pos, (*_F)->Plane.n);
            }
    }
}

bool TUI_ControlAIMapNodeMove::End(TShiftState _Shift)
{
    return MovingEnd(_Shift);
}

TUI_ControlAIMapNodeRotate::TUI_ControlAIMapNodeRotate(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlAIMapNodeRotate::Start(TShiftState Shift)
{
    if (parent_tool->SelectionCount(true) == 0)
        return false;

    m_RotateVector.set(0, 0, 0);
    if (etAxisX == Tools->GetAxis())
        m_RotateVector.set(1, 0, 0);
    else if (etAxisY == Tools->GetAxis())
        m_RotateVector.set(0, 0, 0);
    else if (etAxisZ == Tools->GetAxis())
        m_RotateVector.set(0, 0, 1);
    m_fRotateSnapAngle = 0;
    return true;
}

void TUI_ControlAIMapNodeRotate::Move(TShiftState _Shift)
{
    if (_Shift & ssLeft)
    {
        float amount = -UI->m_DeltaCpH.x * UI->m_MouseSR;

        if (Tools->GetSettings(etfASnap))
            CHECK_SNAP(m_fRotateSnapAngle, amount, Tools->m_RotateSnapAngle);

        Fmatrix R;
        if (fis_zero(m_RotateVector.x))
            R.rotateZ(amount);
        else
            R.rotateX(amount);

        AINodeVec& lst = ((ESceneAIMapTool*)parent_tool)->Nodes();
        for (AINodeIt _F = lst.begin(); _F != lst.end(); _F++)
            if ((*_F)->flags.is(SAINode::flSelected))
            {
                Fvector new_n;
                R.transform_dir(new_n, (*_F)->Plane.n);
                if (Fvector().set(0, 1, 0).dotproduct(new_n) > 0.02f)
                {
                    (*_F)->Plane.build((*_F)->Pos, new_n);
                }
            }
    }
}
bool TUI_ControlAIMapNodeRotate::End(TShiftState _Shift)
{
    return RotateEnd(_Shift);
}
