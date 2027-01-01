// Roman-n/HybridXRay e9e52c53, ParticleEditor/ParticleEditor.cpp
#include "UI_ParticleMain.h"
#include "UI_ParticleTools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"
#include "UITopBarForm.h"
#include "UILeftBarForm.h"
#include "UIRightBarForm.h"
#include "UIMainMenuForm.h"
#include "UIMainForm.h"


// The Level Editor owns the process, device and resource libraries.
bool OpenParticleWorkspace(TUI* Previous, xrGameMaterialLibraryInterface& Materials)
{
    Tools = PTools = xr_new<CParticleTool>(std::ref(Materials));
    UI = PUI = xr_new<CParticleMain>();
    UI->RegisterCommands();
    Previous->HandOverTo(UI);
    ParticleMainForm = xr_new<UIParticleMainForm>();
    if (!ParticleMainForm->Initialize())
    {
        xr_delete(ParticleMainForm);
        xr_delete(PTools);
        PUI->HandOverTo(Previous);
        xr_delete(PUI);
        Tools = nullptr;
        return false;
    }
    UI->Push(ParticleMainForm, false);
    return true;
}

void CloseParticleWorkspace(TUI* Host)
{
    xr_delete(ParticleMainForm);
    xr_delete(PTools);
    TUI* Current = UI;
    Current->HandOverTo(Host);
    xr_delete(Current);
    Tools = nullptr;
    PUI = nullptr;
}
