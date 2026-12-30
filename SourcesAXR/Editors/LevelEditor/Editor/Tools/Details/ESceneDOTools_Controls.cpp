// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Details/ESceneDOTools_Controls.cpp
#include "../../UI_LevelMain.h"
#include "../Base/ESceneControlsCustom.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../../xrEngine/Render.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "../../../../xrECore/Editor/EditObject.h"
#include "../../../../xrECore/Editor/ImageManager.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Tools/Details/ESceneDOTools.h"
#include "../../../UI/Tools/UIDOTool.h"

void EDetailManager::CreateControls()
{
    AddControl(xr_new<TUI_CustomControl>(estDefault, etaSelect, this));
    // frame
    pForm                  = xr_new<UIDOTool>();
    ((UIDOTool*)pForm)->DM = this;
    // pFrame 			= xr_new<TfraDetailObject>((TComponent*)0,this);
}

void EDetailManager::RemoveControls()
{
    inherited::RemoveControls();
}
