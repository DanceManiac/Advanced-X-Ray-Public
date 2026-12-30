// Roman-n/HybridXRay e9e52c53, ActorEditor/UITopBarForm.cpp
#include "stdafx.h"
#include "UITopBarForm.h"

UIActorTopBarForm::UIActorTopBarForm()
{
    m_tUndo         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Undo");
    m_timeUndo      = 0;
    m_tRedo         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Redo");
    m_timeRedo      = 0;
    m_tNew          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\new");
    m_tOpen         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open");
    m_tSave         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\save");
    m_tOpenGameData = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open_gamedata");
    m_Simulate      = false;
}

UIActorTopBarForm::~UIActorTopBarForm() {}

void UIActorTopBarForm::Draw()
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

        if (ImGui::ImageButton(m_tNew.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickNew();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Clear/New Scene"_RU >> u8"Очистить/Новая сцена");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tOpen.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickOpen();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Open file"_RU >> u8"Открыть файл");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tSave.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickSave();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Save file"_RU >> u8"Сохранить файл");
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

        m_Simulate = ATools->IsPhysics();
        if (ImGui::Checkbox("Simulate"_RU >> u8"Симуляция физики", &m_Simulate))
        {
            if (m_Simulate)
                ATools->PhysicsSimulate();
            else
                ATools->PhysicsStopSimulate();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Activates physics simulation."_RU >> u8"Активирует симуляцию физики.");
        }
    }
    ImGui::SameLine(0, 1);
    ImGui::End();
    ImGui::PopStyleVar(5);
}

void UIActorTopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UIActorTopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UIActorTopBarForm::ClickNew()
{
    ExecCommand(COMMAND_CLEAR);
}
void UIActorTopBarForm::ClickOpen()
{
    ExecCommand(COMMAND_LOAD);
}
void UIActorTopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE, xr_string(ATools->m_LastFileName.c_str()));
}

void UIActorTopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$game_data$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}
