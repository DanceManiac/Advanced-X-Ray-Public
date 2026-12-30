// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/AIMap/ESceneAIMapTools_Controls.cpp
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

void ESceneAIMapTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    // node tools
    // AddControl(xr_new<TUI_ControlAIMapNodeSelect>(estAIMapNode, etaSelect, this));
    AddControl(xr_new<TUI_ControlAIMapNodeAdd>(estAIMapNode, etaAdd, this));
    AddControl(xr_new<TUI_ControlAIMapNodeMove>(estAIMapNode, etaMove, this));
    AddControl(xr_new<TUI_ControlAIMapNodeRotate>(estAIMapNode, etaRotate, this));
    // frame
    pForm                       = xr_new<UIAIMapTool>();
    ((UIAIMapTool*)pForm)->tool = this;
    // pFrame 			= xr_new<TfraAIMap>((TComponent*)0,this);
}

void ESceneAIMapTool::RemoveControls()
{
    inherited::RemoveControls();
}
