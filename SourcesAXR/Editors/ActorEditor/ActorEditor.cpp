// Roman-n/HybridXRay e9e52c53, ActorEditor/ActorEditor.cpp
#include "stdafx.h"

// The Level Editor owns the process, device and resource libraries.
bool OpenActorWorkspace(TUI* Previous, xrGameMaterialLibraryInterface& Materials)
{
    Tools = ATools = xr_new<CActorTools>(std::ref(Materials));
    UI = AUI = xr_new<CActorMain>();
    UI->RegisterCommands();
    Previous->HandOverTo(UI);
    ActorMainForm = xr_new<UIActorMainForm>();
    if (!ActorMainForm->Initialize())
    {
        xr_delete(ActorMainForm);
        xr_delete(ATools);
        AUI->HandOverTo(Previous);
        xr_delete(AUI);
        Tools = nullptr;
        return false;
    }
    UI->Push(ActorMainForm, false);
    return true;
}

void CloseActorWorkspace(TUI* Host)
{
    xr_delete(ActorMainForm);
    xr_delete(ATools);
    TUI* Current = UI;
    Current->HandOverTo(Host);
    xr_delete(Current);
    Tools = nullptr;
    AUI = nullptr;
}
