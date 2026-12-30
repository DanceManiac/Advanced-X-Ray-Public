// Roman-n/HybridXRay e9e52c53, ParticleEditor/UITopBarForm.cpp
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
#include <shellapi.h>


UIParticleTopBarForm::UIParticleTopBarForm()
{
    m_tUndo            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Undo");
    m_timeUndo         = 0;
    m_tRedo            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Redo");
    m_timeRedo         = 0;
    m_tSaveParticles   = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\save");
    m_tReloadParticles = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\reload_configs");
    m_tOpen            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open");
    m_tSaveXr          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\save_xr");
    m_tOpenGameData    = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open_gamedata");
    m_tValidate        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\validate");
}

UIParticleTopBarForm::~UIParticleTopBarForm() {}

void UIParticleTopBarForm::Draw()
{
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + UI->GetMenuBarHeight()));
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, UIToolBarSize));
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags window_flags = 0
        | ImGuiWindowFlags_NoDocking
        | ImGuiWindowFlags_NoTitleBar
        | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoScrollbar
        | ImGuiWindowFlags_NoSavedSettings;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2, 2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(2, 2));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 2));
    ImGui::Begin("TOOLBAR", NULL, window_flags);
    {
        // The original editor does not register history commands for all libraries.
        ImGui::BeginDisabled(!PTools->CanStep(false));

        if (ImGui::ImageButton(m_tUndo.Get(), ImVec2(20, 20), ImVec2(m_timeUndo > Device.TimerAsync() ? 0.5 : 0, 0), ImVec2(m_timeUndo > Device.TimerAsync() ? 1 : 0.5, 1), 0))
        {
            m_timeUndo = Device.TimerAsync() + 130;
            ClickUndo();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Undo the last action."_RU >> u8"Отменить последнее действие.");
        }
        ImGui::SameLine();

        ImGui::EndDisabled();
        ImGui::BeginDisabled(!PTools->CanStep(true));

        if (ImGui::ImageButton(m_tRedo.Get(), ImVec2(20, 20), ImVec2(m_timeRedo > Device.TimerAsync() ? 0.5 : 0, 0), ImVec2(m_timeRedo > Device.TimerAsync() ? 1 : 0.5, 1), 0))
        {
            m_timeRedo = Device.TimerAsync() + 130;
            ClickRedo();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Repeat the last action."_RU >> u8"Повторить последнее действие.");
        }
        ImGui::SameLine();

        ImGui::EndDisabled();

        if (ImGui::ImageButton(m_tSaveParticles.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickSaveParticles();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Save the particles in unpacked form, in 'rawdata/particles'"_RU >> u8"Сохранить партиклы в распакованном виде, в 'rawdata/particles'");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tReloadParticles.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickReloadParticles();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Reload particles from 'rawdata/particles'"_RU >> u8"Перезагрузить партиклы из 'rawdata/particles'");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tOpen.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickOpen();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Open file .xr"_RU >> u8"Открыть файл .xr");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tSaveXr.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickSaveXr();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Save file .xr"_RU >> u8"Сохранить файл .xr");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tOpenGameData.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickOpenGameData();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Open folder 'GameData'"_RU >> u8"Открыть папку 'GameData'");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tValidate.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickValidate();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Particle Validation."_RU >> u8"Валидация партиклов.");
        }
    }
    ImGui::SameLine(0, 1);
    ImGui::End();
    ImGui::PopStyleVar(5);
}

void UIParticleTopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UIParticleTopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UIParticleTopBarForm::ClickSaveParticles()
{
    ExecCommand(COMMAND_SAVE);
}
void UIParticleTopBarForm::ClickReloadParticles()
{
    ExecCommand(COMMAND_LOAD);
}

void UIParticleTopBarForm::ClickOpen()
{
    ExecCommand(COMMAND_LOAD_XR);
}
void UIParticleTopBarForm::ClickSaveXr()
{
    ExecCommand(COMMAND_SAVE_XR);
}

void UIParticleTopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$game_data$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}

void UIParticleTopBarForm::ClickValidate()
{
    ExecCommand(COMMAND_VALIDATE);
}
