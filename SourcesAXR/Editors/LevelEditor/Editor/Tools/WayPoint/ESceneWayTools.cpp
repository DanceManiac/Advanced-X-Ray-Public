// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/WayPoint/ESceneWayTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/WayPoint/WayPoint.h"
#include "../../Tools/WayPoint/ESceneWayTools.h"
#include "../../Tools/WayPoint/ESceneWayControls.h"
#include "../../../UI/Tools/UIWayTool.h"
CCustomObject* ESceneWayTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CWayObject>(data, name);
    O->FParentTools  = this;
    return O;
}
