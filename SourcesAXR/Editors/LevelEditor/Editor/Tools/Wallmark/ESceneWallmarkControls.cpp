// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Wallmark/ESceneWallmarkControls.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "ESceneWallmarkTools.h"
#include "ESceneWallmarkControls.h"

// Node Add
TUI_ControlWallmarkAdd::TUI_ControlWallmarkAdd(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlWallmarkAdd::Start(TShiftState Shift)
{
    ESceneWallmarkTool* S = (ESceneWallmarkTool*)parent_tool;

    S->SelectObjects(false);
    wm_cnt = 0;
    if (S->AddWallmark(UI->m_CurrentRStart, UI->m_CurrentRDir))
    {
        wm_cnt++;
        if (!(Shift & ssAlt))
        {
            LUI->Scene.UndoSave();
            ResetActionToSelect();
            return false;
        }
        else
            return true;
    }
    return false;
}
void TUI_ControlWallmarkAdd::Move(TShiftState _Shift) {}
bool TUI_ControlWallmarkAdd::End(TShiftState _Shift)
{
    if (!(_Shift & ssAlt))
        ResetActionToSelect();
    if (wm_cnt)
        LUI->Scene.UndoSave();
    return true;
}

// WM Move
TUI_ControlWallmarkMove::TUI_ControlWallmarkMove(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlWallmarkMove::Start(TShiftState Shift)
{
    if ((Shift & ssCtrl))
    {
        ESceneWallmarkTool* S = (ESceneWallmarkTool*)parent_tool;
        if (S->MoveSelectedWallmarkTo(UI->m_CurrentRStart, UI->m_CurrentRDir))
            LUI->Scene.UndoSave();
    }
    return false;
}

void TUI_ControlWallmarkMove::Move(TShiftState _Shift) {}

bool TUI_ControlWallmarkMove::End(TShiftState _Shift)
{
    return false;
}
