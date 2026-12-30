// Roman-n/HybridXRay e9e52c53, ActorEditor/UIMainForm.cpp
#include "stdafx.h"


UIActorMainForm* ActorMainForm = nullptr;
bool UIActorMainForm::Initialize()
{
    EnableReceiveCommands();
    if (!ExecCommand(COMMAND_INITIALIZE, (u32)0, (u32)0))
    {
        return false;
    }
    ExecCommand(COMMAND_UPDATE_GRID);
    ExecCommand(COMMAND_RENDER_FOCUS);
    m_TopBar   = xr_new<UIActorTopBarForm>();
    m_Render   = xr_new<UIRenderForm>();
    m_MainMenu = xr_new<UIActorMainMenuForm>();
    m_LeftBar  = xr_new<UIActorLeftBarForm>();
    m_KeyForm  = xr_new<UIKeyForm>();
    return true;
}

UIActorMainForm::~UIActorMainForm()
{
    if (!m_Render)
        return;
    xr_delete(m_KeyForm);
    xr_delete(m_LeftBar);
    xr_delete(m_MainMenu);
    xr_delete(m_Render);
    xr_delete(m_TopBar);
    ExecCommand(COMMAND_DESTROY, (u32)0, (u32)0);
}

void UIActorMainForm::Draw()
{
    m_MainMenu->Draw();
    m_TopBar->Draw();
    m_LeftBar->Draw();
    m_KeyForm->Draw();
    if (bDemoImGui)
        ImGui::ShowDemoWindow(&bDemoImGui);
    m_Render->Draw();
}

bool UIActorMainForm::Frame()
{
    if (UI)
        return UI->Idle();
    return false;
}
