// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/Scene_Tools.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "Scene.h"
#include "SceneSummaryInfo.h"
#include "../../../xrEngine/device.h"
#include "../../../xrCore/xrPool.h"
#include "../Editor/Entry/StaticObject/SceneObject.h"
#include "../Editor/Tools/Base/ESceneDummyTools.h"
#include "../Editor/Tools/StaticObject/ESceneObjectTools.h"
#include "../Editor/Tools/Light/ESceneLightTools.h"
#include "../Editor/Tools/Sound/ESceneSoundSrcTools.h"
#include "../Editor/Tools/Sound/ESceneSoundEnvTools.h"
#include "../Editor/Tools/Group/ESceneGroupTools.h"
#include "../Editor/Tools/Shape/ESceneShapeTools.h"
#include "../Editor/Tools/Glow/ESceneGlowTools.h"
#include "../Editor/Tools/Spawn/ESceneSpawnTools.h"
#include "../Editor/Tools/WayPoint/ESceneWayTools.h"
#include "../Editor/Tools/Sector/ESceneSectorTools.h"
#include "../Editor/Tools/Portal/EScenePortalTools.h"
#include "../Editor/Tools/Particles/EScenePSTools.h"
#include "../Editor/Tools/Details/ESceneDOTools.h"
#include "../Editor/Tools/AIMap/ESceneAIMapTools.h"
#include "../Editor/Tools/Wallmark/ESceneWallmarkTools.h"
#include "../Editor/Tools/FogVolume/ESceneFogVolumeTools.h"

void EScene::CreateSceneTools()
{
    RegisterSceneTools(xr_new<ESceneDummyTool>());    //+
    RegisterSceneTools(xr_new<ESceneObjectTool>());   //+

    RegisterSceneTools(xr_new<ESceneLightTool>());       //+
    RegisterSceneTools(xr_new<ESceneSoundSrcTool>());    //+
    RegisterSceneTools(xr_new<ESceneSoundEnvTool>());    //+
    RegisterSceneTools(xr_new<ESceneGroupTool>());       //+
    RegisterSceneTools(xr_new<ESceneShapeTool>());       //+
    RegisterSceneTools(xr_new<ESceneGlowTool>());        //+
    RegisterSceneTools(xr_new<ESceneSpawnTool>());       //+
    RegisterSceneTools(xr_new<ESceneWayTool>());         //+
    RegisterSceneTools(xr_new<ESceneSectorTool>());      //+
    RegisterSceneTools(xr_new<EScenePortalTool>());      //+
    RegisterSceneTools(xr_new<EScenePSTool>());          //+
    RegisterSceneTools(xr_new<EDetailManager>());        //+
    RegisterSceneTools(xr_new<ESceneAIMapTool>());       //+
    RegisterSceneTools(xr_new<ESceneWallmarkTool>());    //+
    RegisterSceneTools(xr_new<ESceneFogVolumeTool>());   //+
}
