// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Portal/EScenePortalControls.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Entry/Sector/sector.h"
#include "../../Entry/Portal/portal.h"
#include "../../Tools/Sector/ESceneSectorTools.h"
#include "../../Tools/Portal/EScenePortalTools.h"
#include "../../Tools/Sector/ESceneSectorControls.h"
#include "../../Tools/Portal/EScenePortalControls.h"
#include "../../Utils/portalutils.h"
#include "../../../UI/Tools/UISectorTool.h"
#include "../../../UI/Tools/UIPortalTool.h"
#include "../../../../FreeMagic/MgcConvexHull2D.h"
#include "../../../../FreeMagic/MgcAppr3DPlaneFit.h"
#include "../../../../ShaderEditor/SHCompilerTools.h"

TUI_ControlPortalSelect::TUI_ControlPortalSelect(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}
bool TUI_ControlPortalSelect::Start(TShiftState Shift)
{
    return SelectStart(Shift);
}
void TUI_ControlPortalSelect::Move(TShiftState Shift)
{
    SelectProcess(Shift);
}

bool TUI_ControlPortalSelect::End(TShiftState Shift)
{
    return SelectEnd(Shift);
}
