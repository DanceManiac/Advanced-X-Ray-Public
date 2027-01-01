// Roman-n/HybridXRay e9e52c53, ParticleEditor/UIMainForm.cpp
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


UIParticleMainForm* ParticleMainForm = nullptr;
bool UIParticleMainForm::Initialize()
{
    EnableReceiveCommands();
    if (!ExecCommand(COMMAND_INITIALIZE, (u32)0, (u32)0))
    {
        return false;
    }
    ExecCommand(COMMAND_UPDATE_GRID);
    ExecCommand(COMMAND_RENDER_FOCUS);
    m_TopBar   = xr_new<UIParticleTopBarForm>();
    m_Render   = xr_new<UIRenderForm>();
    m_MainMenu = xr_new<UIParticleMainMenuForm>();
    m_LeftBar  = xr_new<UIParticleLeftBarForm>();
    m_RightBar = xr_new<UIParticleRightBarForm>();
    return true;
}

UIParticleMainForm::~UIParticleMainForm()
{
    if (!m_Render)
        return;
    xr_delete(m_RightBar);
    xr_delete(m_LeftBar);
    xr_delete(m_MainMenu);
    xr_delete(m_Render);
    xr_delete(m_TopBar);
    ExecCommand(COMMAND_DESTROY, (u32)0, (u32)0);
}

void UIParticleMainForm::Draw()
{
    m_MainMenu->Draw();
    m_TopBar->Draw();
    m_RightBar->Draw();
    m_LeftBar->Draw();
    if (bDemoImGui)
        ImGui::ShowDemoWindow(&bDemoImGui);
    m_Render->Draw();
}

bool UIParticleMainForm::Frame()
{
    if (UI)
        return UI->Idle();
    return false;
}
