// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/UITopBarForm.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Scene/Scene.h"
#include "../Scene/LEPhysics.h"
#include "../../../xrEngine/device.h"
#include <shellapi.h>
#include "UITopBarForm.h"
#include "../Editor/Builder/Builder.h"
#include "../Editor/Tools/Spawn/ESceneSpawnTools.h"
#include "../../xrECore/Editor/UIWeatherPropForm.h"


UITopBarForm::UITopBarForm()
{
    m_tUndo                  = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Undo");
    m_timeUndo               = 0;
    m_tRedo                  = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\Redo");
    m_timeRedo               = 0;
    m_tNew                   = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\new");
    m_tOpen                  = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open");
    m_tSave                  = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\save");
    m_tCForm                 = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\CForm");
    m_tAIMap                 = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AIMap");
    m_tGGraph                = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\GGraph");
    m_tPlayInEditor          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\play_in_editor");
    m_tPlayPC                = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\play_pc");
    m_tBuildAndMake          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\build_all");
    m_tPlayCleanGame         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\play_clean_game");
    m_tTerminated            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\terminated");

    m_tReloadConfigs         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\reload_configs");
    m_tOpenGameData          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\open_gamedata");
    m_VerifySpaceRestrictors = false;
    m_Simulate = false;
}

UITopBarForm::~UITopBarForm() {}

void UITopBarForm::Draw()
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
            ImGui::SetTooltip("Load level"_RU >> u8"Загрузить уровень");
        }
        ImGui::SameLine();
        if (ImGui::ImageButton(m_tSave.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickSave();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Save level"_RU >> u8"Сохранить уровень");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tCForm.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickCForm();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Need rebuild CFORM"_RU >> u8"Need rebuild CFORM");
        }
        ImGui::SameLine();
        if (ImGui::ImageButton(m_tAIMap.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickAIMap();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Need rebuild AIMAP"_RU >> u8"Need rebuild AIMAP");
        }
        ImGui::SameLine();
        if (ImGui::ImageButton(m_tGGraph.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickGGraph();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Need rebuild GAME GRAPH"_RU >> u8"Need rebuild GAME GRAPH");
        }
        ImGui::SameLine();

        if (LTools->IsCompilerRunning() || LTools->IsGameRunning())
        {
            if (ImGui::ImageButton(m_tTerminated.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
            {
                ClickTerminated();
            }
        }
        else
        {
            if (ImGui::ImageButton(m_tPlayInEditor.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
            {
                ClickPlayInEditor();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Play level (F8 to return)"_RU >> u8"Играть на уровне (F8 — вернуться в редактор)");
            }
        }
        ImGui::SameLine();
        {
            ImGui::SameLine(0, 4);
            if (ImGui::ArrowButton("##PlaySettings", ImGuiDir_Down, ImVec2(ImGui::GetFrameHeight(), 20), 0))
                ImGui::OpenPopup("test");

            ImGui::SameLine();
            if (ImGui::BeginPopup("test"))
            {
                ImGui::Checkbox("Verify space restrictors"_RU >> u8"Верификация рестрикторов", &m_VerifySpaceRestrictors);
                ImGui::EndPopup();
            }
        }

        if (LTools->IsCompilerRunning() || LTools->IsGameRunning())
        {
            ImGui::BeginDisabled();
        }
        ImGui::SameLine();
        if (ImGui::ImageButton(m_tReloadConfigs.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickReloadConfigs();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Reload all configs in folder 'Gamedata'"_RU >> u8"Перезагрузить все конфиги в папке 'Gamedata'");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tBuildAndMake.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickBuildAndMake();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Build And Make"_RU >> u8"Обновить и сбилдить");
        }
        ImGui::SameLine();

        if (ImGui::ImageButton(m_tPlayPC.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickPlayPC();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Run current level on the engine outside of the editor."_RU >> u8"Запустить текущий уровень, на движке вне редактора.");
        }
        ImGui::SameLine();
        if (ImGui::ImageButton(m_tPlayCleanGame.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickPlayCleanGame();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Run a clean game on the engine outside of the editor."_RU >> u8"Запустить чистую игру, на движке вне редактора.");
        }
        ImGui::SameLine();

        if (LTools->IsCompilerRunning() || LTools->IsGameRunning())
        {
            ImGui::EndDisabled();
        }

        if (ImGui::ImageButton(m_tOpenGameData.Get(), ImVec2(20, 20), ImVec2(0, 0), ImVec2(1, 1), 0))
        {
            ClickOpenGameData();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Open folder 'GameData'"_RU >> u8"Открыть папку 'GameData'");
        }
        ImGui::SameLine(0, 50);
        if (ImGui::Checkbox("Game lighting (R4)"_RU >> u8"Игровой свет (R4)", &UI->GameLighting))
            UI->RedrawScene();
        ImGui::SameLine();
        m_Simulate = g_scene_physics.Simulating();
        if (ImGui::Checkbox("Physics simulation"_RU >> u8"Симуляция физики", &m_Simulate))
        {
            ExecCommand(COMMAND_SIMULATE, TRUE);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Activates the physics simulation of the selected object(s)."_RU >> u8"Активирует симуляцию физики выделенного объекта(ов).");
        }
        ImGui::SameLine(0, 15);
        if (ImGui::Button("Use position"_RU >> u8"Использовать позицию"))
        {
            ExecCommand(COMMAND_USE_SIMULATE_POSITIONS, TRUE);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Use the position of the selected object when physics simulation is active. The position of the object will be applied when simulating physics."_RU >> u8"Использовать позицию выделенного объекта, при активной симуляции физики. Применится положение объекта при симуляции физики.");
        }
    }
    ImGui::SameLine(0, 1);
    ImGui::End();
    ImGui::PopStyleVar(5);
}

void UITopBarForm::ClickUndo()
{
    ExecCommand(COMMAND_UNDO);
}

void UITopBarForm::ClickRedo()
{
    ExecCommand(COMMAND_REDO);
}

void UITopBarForm::ClickNew()
{
    ExecCommand(COMMAND_CLEAR);
}
void UITopBarForm::ClickOpen()
{
    ExecCommand(COMMAND_LOAD);
}
void UITopBarForm::ClickSave()
{
    ExecCommand(COMMAND_SAVE, xr_string(LTools->m_LastFileName.c_str()));
}
extern ENGINE_API CInifile* pGameIni;

void UITopBarForm::ClickReloadConfigs()
{
    if (LUI->Scene.locked() || LUI->IsPlayInEditor())
        return;
    string_path System, Game;
    if (!FS.exist(System, "$game_config$", "system.ltx") ||
        !FS.exist(Game, "$game_config$", "game.ltx"))
    {
        ELog.Msg(mtError, "! Missing system.ltx or game.ltx");
        return;
    }
    auto Settings = xr_new<CInifile>(System, TRUE);
    auto GameIni = xr_new<CInifile>(Game, TRUE);
    if (Settings->section_count() && GameIni->section_count())
    {
        std::swap(Settings, pSettings);
        std::swap(GameIni, pGameIni);
        if (auto Spawns = static_cast<ESceneSpawnTool*>(LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)))
            Spawns->ReloadConfigs();
        UIWeatherPropForm::ReloadConfigs();
        Tools->UpdateProperties();
        UI->RedrawScene();
    }
    else
        ELog.Msg(mtError, "! Cannot reload empty system.ltx or game.ltx");
    xr_delete(Settings);
    xr_delete(GameIni);
}

void UITopBarForm::ClickBuildAndMake()
{
    if (Builder.Compile(false, false))
    {
        LTools->RunXrLC();
    }
}

void UITopBarForm::ClickOpenGameData()
{
    string_path GameDataPath;
    FS.update_path(GameDataPath, "$game_data$", "");
    ShellExecuteA(NULL, "open", GameDataPath, NULL, NULL, SW_SHOWDEFAULT);
}
void UITopBarForm::ClickCForm()
{
    LUI->Scene.BuildCForm();
}
void UITopBarForm::ClickAIMap()
{
    LUI->Scene.BuildAIMap();
}
void UITopBarForm::ClickGGraph()
{
    LUI->Scene.BuildGameGraph();
}
void UITopBarForm::ClickPlayInEditor()
{
    LUI->Scene.Play();
}
void UITopBarForm::ClickTerminated()
{
    LTools->Terminated();
}
void UITopBarForm::ClickPlayPC()
{
    LUI->Scene.BuildForPCPlay();
}
void UITopBarForm::ClickPlayCleanGame()
{
    LTools->RunGame("");
}
