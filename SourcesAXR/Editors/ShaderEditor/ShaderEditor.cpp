// Roman-n/HybridXRay e9e52c53, ShaderEditor/ShaderEditor.cpp
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"
#include "UITopBarForm.h"
#include "UILeftBarForm.h"
#include "UIRightBarForm.h"
#include "UIMainMenuForm.h"
#include "UIMainForm.h"
#include <shellapi.h>

// The Level Editor owns the process, device and resource libraries.
bool OpenShaderWorkspace(TUI* Previous, xrGameMaterialLibraryEditors& Materials)
{
    Tools = STools = xr_new<CShaderTool>(std::ref(Materials));
    UI = xr_new<CShaderMain>();
    UI->RegisterCommands();
    Previous->HandOverTo(UI);
    ShaderMainForm = xr_new<UIShaderMainForm>();
    if (!ShaderMainForm->Initialize())
    {
        xr_delete(ShaderMainForm);
        xr_delete(STools);
        TUI* Current = UI;
        Current->HandOverTo(Previous);
        xr_delete(Current);
        Tools = nullptr;
        return false;
    }
    UI->Push(ShaderMainForm, false);
    return true;
}

void CloseShaderWorkspace(TUI* Host)
{
    xr_delete(ShaderMainForm);
    xr_delete(STools);
    TUI* Current = UI;
    Current->HandOverTo(Host);
    xr_delete(Current);
    Tools = nullptr;
}
