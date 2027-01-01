// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Particles/EScenePSTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Particles/EParticlesObject.h"
#include "../../Tools/Particles/EScenePSTools.h"
#include "../../Tools/Particles/EScenePSControls.h"
#include "../../../UI/Tools/UIParticlesTool.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"

void EScenePSTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);

    AddControl(xr_new<TUI_ControlPSAdd>(estDefault, etaAdd, this));
    // frame
    pForm = xr_new<UIParticlesTool>();
}

void EScenePSTool::RemoveControls()
{
    inherited::RemoveControls();
}

CCustomObject* EScenePSTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<EParticlesObject>(data, name);
    O->FParentTools  = this;
    return O;
}

bool EScenePSTool::ExportGame(SExportStreams* F)
{
    return inherited::ExportGame(F);
}
