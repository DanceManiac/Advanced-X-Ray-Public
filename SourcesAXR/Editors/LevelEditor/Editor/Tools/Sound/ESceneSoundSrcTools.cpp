// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Sound/ESceneSoundSrcTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Sound/ESound_Source.h"
#include "../../Entry/Sound/ESound_Environment.h"
#include "../../Tools/Sound/ESceneSoundSrcTools.h"
#include "../../Tools/Sound/ESceneSoundEnvTools.h"

void ESceneSoundSrcTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
}

void ESceneSoundSrcTool::RemoveControls()
{
    inherited::RemoveControls();
}

CCustomObject* ESceneSoundSrcTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<ESoundSource>(data, name);
    O->FParentTools  = this;
    return O;
}
