// Roman-n/HybridXRay e9e52c53, ShaderEditor/UITopBarForm.cpp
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

UIShaderTopBarForm::UIShaderTopBarForm()
{
    m_tUndo         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Undo");
    m_timeUndo      = 0;
    m_tRedo         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Redo");
    m_timeRedo      = 0;
    m_tSave         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\save");
    m_tReload       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\reload_configs");
    m_tOpenGameData = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open_gamedata");
}

UIShaderTopBarForm::~UIShaderTopBarForm() {}

void UIShaderTopBarForm::Draw()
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
        ImGui::BeginDisabled(!STools->Document()->History.CanStep(false));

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
        ImGui::BeginDisabled(!STools->Document()->History.CanStep(true));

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

        if (ImGui::ImageButton(m_tSave.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickSave();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Save all '.xr'"_RU >> u8"Сохранить все '.xr'");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tReload.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickReload();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Reload everything '.xr'"_RU >> u8"Перезагрузить все '.xr'");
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
    }
    ImGui::SameLine(0, 1);
    ImGui::End();
    ImGui::PopStyleVar(5);
}

void UIShaderTopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UIShaderTopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UIShaderTopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE);
}
void UIShaderTopBarForm::ClickReload()
{
    ExecCommand(COMMAND_LOAD);
}

void UIShaderTopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$sdk_library$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}
