// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/UIMainForm.cpp.
#include "../Editor/UI_LevelMain.h"
#include "../Scene/Scene.h"
#include "../Editor/UI_LevelTools.h"
#include "../../xrECore/Editor/UI_ToolsCustom.h"
#include "../../xrECore/Editor/EditorPreferences.h"
#include "../../xrECore/Editor/UIWeatherPropForm.h"
#include "../../xrECore/Editor/EditorChooseEvents.h"
#include "../../xrECore/Editor/UIRenderForm.h"
#include "../../xrEUI/ImGuizmo.h"
#include "../../../xrEngine/defines.h"
#include "../Editor/Utils/Gizmo/IM_Manipulator.h"
#include "../Editor/Utils/LevelPreferences.h"
#include "ObjectList/UIObjectList.h"
#include "UILPropertiesFrom.h"
#include "UIWorldPropertiesFrom.h"
#include "UILeftBarForm.h"
#include "UITopBarForm.h"
#include "UIMainMenuForm.h"
#include "UIMainForm.h"
#include "../../xrECore/Editor/UIEditLightAnimForm.h"
#include "../../xrECore/Editor/UIAboutForm.h"
#include "../../xrECore/Editor/UIImageEditorForm.h"
#include "../../xrECore/Editor/UISoundEditorForm.h"
#include "../../xrECore/Editor/UIMinimapEditorForm.h"

UIMainForm* MainForm = nullptr;

UIMainForm::UIMainForm() : m_TopBar(nullptr), m_Render(nullptr), m_MainMenu(nullptr),
    m_LeftBar(nullptr), m_Properties(nullptr), m_WorldProperties(nullptr)
{
}

bool UIMainForm::Initialize()
{
    if (m_Render)
        return true;
    EnableReceiveCommands();
    if (!ExecCommand(COMMAND_INITIALIZE, (u32)0, (u32)0))
        return false;
    ExecCommand(COMMAND_UPDATE_GRID);
    ExecCommand(COMMAND_RENDER_FOCUS);
    FillChooseEvents(LUI->Scene.GetMaterials(), xrUIManager::GetDevice(), PreviewSoundSource);
    FillModelChooseEvents();
    m_TopBar          = xr_new<UITopBarForm>();
    m_Render          = xr_new<UIRenderForm>();
    m_MainMenu        = xr_new<UIMainMenuForm>();
    m_LeftBar         = xr_new<UILeftBarForm>();
    m_Properties      = xr_new<UILPropertiesFrom>(std::ref(*LTools->GetProperties()));
    m_WorldProperties = xr_new<UIWorldPropertiesFrom>(std::ref(*LTools->GetWorldProperties()));
    m_Render->SetContextMenuEvent(TOnRenderContextMenu(this, &UIMainForm::DrawContextMenu));
    m_Render->SetToolBarEvent(TOnRenderToolBar(this, &UIMainForm::DrawRenderToolBar));
    if (dynamic_cast<CLevelPreferences*>(EPrefs)->OpenObjectList)
    {
        UIObjectList::Show();
    }
    if (!dynamic_cast<CLevelPreferences*>(EPrefs)->OpenProperties)
    {
        m_Properties->Close();
    }
    if (!dynamic_cast<CLevelPreferences*>(EPrefs)->OpenWorldProperties)
    {
        m_WorldProperties->Close();
    }

    // Action
    m_tMenu         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\menu");
    m_tSelect       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\select");
    m_tAdd          = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\add");
    m_tMove         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\move");
    m_tScale        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\scale");
    m_tRotate       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\rotate");

    // Snap
    m_tGSnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\gsnap");
    m_tOSnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\osnap");
    m_tMoveToSnap   = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\movetosnap");
    m_tNSnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\nsnap");
    m_tVSnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\vsnap");
    m_tASnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\asnap");
    m_tMSnap        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\msnap");
    m_tZoom         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\zoom");
    m_tZoomSel      = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\zoomsel");

    // Axis
    m_tShowAxisMove = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AxisMove");
    m_tX            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AxisX");
    m_tY            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AxisY");
    m_tZ            = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AxisZ");
    m_tZX           = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\AxisZX");

    m_tGrid         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\grid");
    m_tScaleGrid    = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\scale_grid");
    m_tAngle        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\angle");

    m_tShowPivot    = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\pivot");
    m_tCsLocal      = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\cslocal");
    m_tNuScale      = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\nuscale");
    m_tEdgedFaces   = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\EdgedFaces");

    // View
    m_tVFront       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewFront");
    m_tVBack        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewB");
    m_tVLeft        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewLeft");
    m_tVRight       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewRight");
    m_tVTop         = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewTop");
    m_tVBottom      = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewB");
    m_tVReset       = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ViewReset");

    // Camera
    m_tPlaneMove = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\PlaneMove");
    m_tArcBall = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\ArcBall");
    m_tFreeFly = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\FreeFly");
    return true;
}

UIMainForm::~UIMainForm()
{
    if (!m_Render)
        return;
    dynamic_cast<CLevelPreferences*>(EPrefs)->OpenProperties      = !m_Properties->IsClosed();
    dynamic_cast<CLevelPreferences*>(EPrefs)->OpenWorldProperties = !m_WorldProperties->IsClosed();
    dynamic_cast<CLevelPreferences*>(EPrefs)->OpenObjectList      = UIObjectList::IsOpen();
    UIEditLightAnimForm::Shutdown();
    UIMinimapEditorForm::Shutdown();
    UIAboutForm::Shutdown();
    UIImageEditorForm::Shutdown();
    UISoundEditorForm::Shutdown();
    ClearChooseEvents();
    xr_delete(m_WorldProperties);
    xr_delete(m_Properties);
    xr_delete(m_LeftBar);
    xr_delete(m_MainMenu);
    xr_delete(m_Render);
    xr_delete(m_TopBar);
    ExecCommand(COMMAND_DESTROY, (u32)0, (u32)0);
}

void UIMainForm::Draw()
{
    m_MainMenu->Draw();
    m_TopBar->Draw();
    m_LeftBar->Draw();
    m_Properties->Draw();
    m_WorldProperties->Draw();
    m_Render->Draw();
}

bool UIMainForm::Frame()
{
    if (UI)
        return UI->Idle();
    return false;
}

void UIMainForm::DrawContextMenu()
{
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::BeginMenu("Edit"_RU >> u8"Правка"))
    {
        if (ImGui::MenuItem("Duplicate"_RU >> u8"Дублировать"))
        {
            ExecCommand(COMMAND_DUPLICATE);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::Separator();
        if (ImGui::MenuItem("Copy"_RU >> u8"Копировать"))
        {
            ExecCommand(COMMAND_COPY);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::MenuItem("Paste"_RU >> u8"Вставить"))
        {
            ExecCommand(COMMAND_PASTE);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::Separator();
        if (ImGui::MenuItem("Cut"_RU >> u8"Вырезать"))
        {
            ExecCommand(COMMAND_CUT);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::Separator();
        if (ImGui::MenuItem("Delete"_RU >> u8"Удалить"))
        {
            ExecCommand(COMMAND_DELETE_SELECTION);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::EndMenu();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::BeginMenu("Visiblity"_RU >> u8"Видимость"))
    {
        if (ImGui::MenuItem("Hide Selected"_RU >> u8"Скрыть выделенное"))
        {
            ExecCommand(COMMAND_HIDE_SEL, FALSE);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::MenuItem("Hide Unselected"_RU >> u8"Скрыть невыделенное"))
        {
            ExecCommand(COMMAND_HIDE_UNSEL);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::MenuItem("Hide All"_RU >> u8"Скрыть ВСЁ"))
        {
            ExecCommand(COMMAND_HIDE_ALL, FALSE);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::Separator();
        if (ImGui::MenuItem("Unhide All"_RU >> u8"Показать ВСЁ"))
        {
            ExecCommand(COMMAND_HIDE_ALL, TRUE);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::EndMenu();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::Separator();
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::MenuItem("Properties"_RU >> u8"Свойства"))
    {
        ExecCommand(COMMAND_SHOW_PROPERTIES);
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

void UIMainForm::DrawRenderToolBar(ImVec2 Pos, ImVec2 Size)
{
    // --------------------------------------------------------------------------------------------
    // Меню
    {
        ImGui::BeginGroup();
        {
            if (ImGui::BeginPopupContextItem("MenuScene"))
            {
                {
                    bool selected = UI->ViewFlags.test(rsDrawSafeRect);
                    if (ImGui::MenuItem("Draw Safe Rect"_RU >> u8"Сжать вьюпорт", "", &selected))
                    {
                        UI->ViewFlags.set(rsDrawSafeRect, selected);
                        UI->RedrawScene();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                {
                    bool selected = UI->ViewFlags.test(rsDrawGrid);
                    if (ImGui::MenuItem("Draw Grid"_RU >> u8"Показать сетку", "", &selected))
                    {
                        UI->ViewFlags.set(rsDrawGrid, selected);
                        UI->RedrawScene();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                ImGui::Separator();
                {
                    bool selected = UI->ViewFlags.test(rsFog);
                    if (ImGui::MenuItem("Fog"_RU >> u8"Туман", "", &selected))
                    {
                        UI->ViewFlags.set(rsFog, selected);
                        UI->RedrawScene();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                {
                    if (ImGui::BeginMenu("Environment"_RU >> u8"Погода"))
                    {
                        // --------------------------------------------------------------------------------------------
                        {
                            if (ImGui::Button("Weather properties"_RU >> u8"Свойства погоды"))
                            {
                                ExecCommand(COMMAND_WEATHER_PROPERTIES);
                            }
                            if (ImGui::IsItemHovered())
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        }
                        // --------------------------------------------------------------------------------------------
                        ImGui::Separator();
                        // --------------------------------------------------------------------------------------------
                        UIWeatherPropForm::DrawCycleList();
                        ImGui::Separator();
                        if (ImGui::Button("Reload"_RU >> u8"Перезагрузить"))
                        {
                            UIWeatherPropForm::Reload();
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        // --------------------------------------------------------------------------------------------
                        ImGui::EndMenu();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                ImGui::Separator();
                if (ImGui::BeginMenu("Render"_RU >> u8"Экран"))
                {
                    if (ImGui::BeginMenu("Quality"_RU >> u8"Качество"))
                    {
                        static bool selected[4] = {false, false, true, false};
                        if (ImGui::MenuItem("25%", "", &selected[0]))
                        {
                            selected[1] = selected[2] = selected[3] = false;
                            UI->SetRenderQuality(1 / 4.f);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::MenuItem("50%", "", &selected[1]))
                        {
                            selected[0] = selected[2] = selected[3] = false;
                            UI->SetRenderQuality(1 / 2.f);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::MenuItem("100%", "", &selected[2]))
                        {
                            selected[1] = selected[0] = selected[3] = false;
                            UI->SetRenderQuality(1.f);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::MenuItem("200%", "", &selected[3]))
                        {
                            selected[1] = selected[2] = selected[0] = false;
                            UI->SetRenderQuality(2.f);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        ImGui::EndMenu();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    if (ImGui::BeginMenu("Fill Mode"_RU >> u8"Режим отображения"))
                    {
                        bool selected[3] = {UI->FillMode == TUI::Points, UI->FillMode == TUI::Wireframe, UI->FillMode == TUI::Solid};
                        if (ImGui::MenuItem("Point"_RU >> u8"Точки", "", &selected[0]))
                        {
                            UI->FillMode = TUI::Points;
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::MenuItem("Wireframe"_RU >> u8"Рёбра", "", &selected[1]))
                        {
                            UI->FillMode = TUI::Wireframe;
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        if (ImGui::MenuItem("Solid"_RU >> u8"Норма", "", &selected[2]))
                        {
                            UI->FillMode = TUI::Solid;
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        ImGui::EndMenu();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    {
                        bool selected = UI->ViewFlags.test(rsEdgedFaces);
                        if (ImGui::MenuItem("Edged Faces"_RU >> u8"Показать Рёбра", "", &selected))
                        {
                            UI->ViewFlags.set(rsEdgedFaces, selected);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    {
                        bool selected = UI->ViewFlags.test(rsLighting);
                        if (ImGui::MenuItem("Lighting"_RU >> u8"Выключить Свет", "", &selected))
                        {
                            UI->ViewFlags.set(rsLighting, selected);
                            UI->RedrawScene();
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::Separator();

                {
                    bool selected = UI->ViewFlags.test(rsMuteSounds);
                    if (ImGui::MenuItem("Mute Sounds"_RU >> u8"Отключить звуки", "", &selected))
                    {
                        UI->ViewFlags.set(rsMuteSounds, selected);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                {
                    bool selected = UI->ViewFlags.test(rsRenderRealTime);
                    if (ImGui::MenuItem("Real Time"_RU >> u8"В реальном времени", "", &selected))
                    {
                        UI->ViewFlags.set(rsRenderRealTime, selected);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                ImGui::Separator();
                {
                    bool selected = UI->ViewFlags.test(rsStatistic);
                    if (ImGui::MenuItem("Stats"_RU >> u8"Статистика", "", &selected))
                    {
                        UI->ViewFlags.set(rsStatistic, selected);
                        UI->RedrawScene();
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                ImGui::EndPopup();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::ImageButton(m_tMenu.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                ImGui::OpenPopup("MenuScene");
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Menu"_RU >> u8"Меню");
            }
        }
        ImGui::EndGroup();
    }
    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5);
    // --------------------------------------------------------------------------------------------
    // Action
    {
        Fvector  p, n;
        ETAction Action = Tools->GetAction();
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Select
        {
            bool bPushColor = false;
            if (Action == etaSelect)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                if (LUI->ScenePickObjectGeometry(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                    ImGui::SetMouseCursor(ImGuiMouseCursor_СrossSelect);
            }
            if (ImGui::ImageButton(m_tSelect.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                Tools->SetAction(etaSelect);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Select"_RU >> u8"Выбрать");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Add
        {
            bool bPushColor = false;
            if (Action == etaAdd)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                if (LUI->ScenePickObjectGeometry(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
            }
            if (ImGui::ImageButton(m_tAdd.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                Tools->SetAction(etaAdd);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Add"_RU >> u8"Установить в сцене");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Move
        {
            bool bPushColor = false;
            if (Action == etaMove)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                if (LUI->ScenePickObjectGeometry(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                {
                    if (!EPrefs->tools_show_move_axis)
                        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
                    else
                        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
            }
            if (ImGui::ImageButton(m_tMove.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                Tools->SetAction(etaMove);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Move"_RU >> u8"Двигать");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Scale
        {
            bool bPushColor = false;
            if (Action == etaScale)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                if (LUI->ScenePickObjectGeometry(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
            }
            if (ImGui::ImageButton(m_tScale.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                Tools->SetAction(etaScale);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Scale"_RU >> u8"Масштабирование");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Rotate
        {
            bool bPushColor = false;
            if (Action == etaRotate)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                if (LUI->ScenePickObjectGeometry(p, UI->m_CurrentRStart, UI->m_CurrentRDir, 1, &n))
                    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            }
            if (ImGui::ImageButton(m_tRotate.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                Tools->SetAction(etaRotate);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Rotate"_RU >> u8"Вращать");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndGroup();
    }
    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5);
    // --------------------------------------------------------------------------------------------
    // Привязки
    {
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Привязка к объектам
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfOSnap))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tOSnap.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfOSnap, !Tools->GetSettings(etfOSnap));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Object Snap Toggle"_RU >> u8"Привязка к объектам");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Переключатель перемещения привязки к объекту
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfMTSnap))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tMoveToSnap.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfMTSnap, !Tools->GetSettings(etfMTSnap));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Moving Snap To Object Toggle"_RU >> u8"Переключатель перемещения привязки к объекту");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Привязка к Нормалям
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfNormalAlign))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tNSnap.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfNormalAlign, !Tools->GetSettings(etfNormalAlign));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Normal Alignment"_RU >> u8"Привязка к Нормалям");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Привязка к сетке
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfGSnap))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tGSnap.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfGSnap, !Tools->GetSettings(etfGSnap));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Grid Snap Toggle"_RU >> u8"Привязка к сетке");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Привязка к вершинам
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfVSnap))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tVSnap.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfVSnap, !Tools->GetSettings(etfVSnap));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Vertex Snap Toggle"_RU >> u8"Привязка к вершинам");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5);
    // --------------------------------------------------------------------------------------------
    // Фокусировка
    {
        ImGui::BeginGroup();
        // Оптимальный вид - вся сцена
        {
            if (ImGui::ImageButton(m_tZoom.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_ZOOM_EXTENTS, FALSE);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Focus the whole scene"_RU >> u8"Оптимальный вид - вся сцена");
            }
        }
        ImGui::SameLine();
        // --------------------------------------------------------------------------------------------
        // Сфокусироваться на выбранном объекте
        {
            if (ImGui::ImageButton(m_tZoomSel.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_ZOOM_EXTENTS, TRUE);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Focus on the selected object"_RU >> u8"Сфокусироваться на выбранном объекте");
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    ImGui::SameLine(0, ImGui::GetFontSize() * 1.5);
    // --------------------------------------------------------------------------------------------
    // Фиксации манипуляторов
    {
        string_path Temp;
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Move
        {
            {
                bool bPushColor = false;
                if (Tools->GetSettings(etfMSnap))
                {
                    bPushColor = true;
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                }
                if (ImGui::ImageButton(m_tGrid.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    ExecCommand(COMMAND_SET_SETTINGS, etfMSnap, !Tools->GetSettings(etfMSnap));
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    ImGui::SetTooltip("Fixed object movement"_RU >> u8"Фиксированное перемещение объекта");
                }
                if (bPushColor)
                {
                    ImGui::PopStyleColor();
                    ImGui::PopStyleColor();
                }
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 3.5);
            xr_sprintf(Temp, "%.2f", Tools->m_MoveSnap);
            if (ImGui::BeginCombo("##move", Temp, ImGuiComboFlags_None))
            {
                if (ImGui::Selectable("0.01", false))
                {
                    Tools->m_MoveSnap = 0.01f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.05", false))
                {
                    Tools->m_MoveSnap = 0.05f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.1", false))
                {
                    Tools->m_MoveSnap = 0.1f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.5", false))
                {
                    Tools->m_MoveSnap = 0.5f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("1", false))
                {
                    Tools->m_MoveSnap = 1.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("2", false))
                {
                    Tools->m_MoveSnap = 2.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("5", false))
                {
                    Tools->m_MoveSnap = 5.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("10", false))
                {
                    Tools->m_MoveSnap = 10.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("25", false))
                {
                    Tools->m_MoveSnap = 25.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("50", false))
                {
                    Tools->m_MoveSnap = 50.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("100", false))
                {
                    Tools->m_MoveSnap = 100.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("250", false))
                {
                    Tools->m_MoveSnap = 250.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("500", false))
                {
                    Tools->m_MoveSnap = 500.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("The choice of a fixed distance of movement of the object"_RU >> u8"Выбор фиксированного растояния перемещения объекта");
            }
        }
        ImGui::SameLine(0, ImGui::GetFontSize());
        // --------------------------------------------------------------------------------------------
        // Scale
        {
            {
                bool bPushColor = false;
                if (Tools->GetSettings(etfScaleFixed))
                {
                    bPushColor = true;
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                }
                if (ImGui::ImageButton(m_tScaleGrid.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    ExecCommand(COMMAND_SET_SETTINGS, etfScaleFixed, !Tools->GetSettings(etfScaleFixed));
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    ImGui::SetTooltip("Fixed Object Scaling"_RU >> u8"Фиксированное масштабирование объекта");
                }
                if (bPushColor)
                {
                    ImGui::PopStyleColor();
                    ImGui::PopStyleColor();
                }
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 3);
            xr_sprintf(Temp, "%.2f", Tools->m_ScaleFixed);
            if (ImGui::BeginCombo("##scale", Temp, ImGuiComboFlags_None))
            {
                if (ImGui::Selectable("0.01", false))
                {
                    Tools->m_ScaleFixed = 0.01f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.05", false))
                {
                    Tools->m_ScaleFixed = 0.05f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.1", false))
                {
                    Tools->m_ScaleFixed = 0.1f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.25", false))
                {
                    Tools->m_ScaleFixed = 0.25f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("0.5", false))
                {
                    Tools->m_ScaleFixed = 0.5f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("1", false))
                {
                    Tools->m_ScaleFixed = 1.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("2", false))
                {
                    Tools->m_ScaleFixed = 2.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("5", false))
                {
                    Tools->m_ScaleFixed = 5.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("10", false))
                {
                    Tools->m_ScaleFixed = 10.f;
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Setting a Fixed Object Scaling"_RU >> u8"Установка фиксированного масштабирования объекта");
            }
        }
        ImGui::SameLine(0, ImGui::GetFontSize());
        // --------------------------------------------------------------------------------------------*/
        // ROTATE
        {
            {
                bool bPushColor = false;
                if (Tools->GetSettings(etfASnap))
                {
                    bPushColor = true;
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                }
                if (ImGui::ImageButton(m_tAngle.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    ExecCommand(COMMAND_SET_SETTINGS, etfASnap, !Tools->GetSettings(etfASnap));
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    ImGui::SetTooltip("Fixed object rotation angle"_RU >> u8"Фиксированный угол вращения объекта");
                }
                if (bPushColor)
                {
                    ImGui::PopStyleColor();
                    ImGui::PopStyleColor();
                }
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 3);
            xr_sprintf(Temp, "%.f", rad2deg(Tools->m_RotateSnapAngle));
            if (ImGui::BeginCombo("##rotate", Temp, ImGuiComboFlags_None))
            {
                if (ImGui::Selectable("1", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(1.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("5", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(5.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("10", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(10.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("15", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(15.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("45", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(45.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("90", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(90.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("180", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(180.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::Selectable("360", false))
                {
                    Tools->m_RotateSnapAngle = deg2rad(360.f);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Set a fixed rotation angle of the object (in degrees)"_RU >> u8"Установка фиксированного угла вращения объекта(в градусах)");
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------*/
    ImGui::NewLine();
    // --------------------------------------------------------------------------------------------
    // Pivot и прочее...
    {
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Показать Pivot выбранного объекта
        {
            bool bPushColor = false;
            if (EPrefs->object_flags.is(epoDrawPivot))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tShowPivot.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                if (!EPrefs->object_flags.is(epoDrawPivot))
                    EPrefs->object_flags.set(epoDrawPivot, true);
                else
                    EPrefs->object_flags.set(epoDrawPivot, false);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Show Pivot of selected object"_RU >> u8"Показать Pivot выбранного объекта");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Parent CS Toggle
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfCSParent))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tCsLocal.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfCSParent, !Tools->GetSettings(etfCSParent));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Parent CS Toggle"_RU >> u8"Parent CS Toggle");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Маштабирование по осям
        {
            bool bPushColor = false;
            if (Tools->GetSettings(etfNUScale))
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tNuScale.Get(), ImVec2(16, ImGui::GetFontSize()), ImVec2(0, 0), ImVec2(0.5f, 1.f)))
            {
                ExecCommand(COMMAND_SET_SETTINGS, etfNUScale, !Tools->GetSettings(etfNUScale));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Scaling by Axes only"_RU >> u8"Маштабирование только по Осям");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Edged Faces | Краевые грани
        {
            bool selected   = UI->ViewFlags.test(rsEdgedFaces);
            bool bPushColor = false;
            if (selected)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tEdgedFaces.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                if (selected)
                    UI->ViewFlags.set(rsEdgedFaces, selected = false);
                else
                    UI->ViewFlags.set(rsEdgedFaces, selected = true);
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Edged Faces"_RU >> u8"Показать Рёбра");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    ImGui::NewLine();
    // --------------------------------------------------------------------------------------------
    // Выбор Осей.
    {
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Show Move Axis
        {
            bool bPushColor = false;
            if (EPrefs->tools_show_move_axis)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tShowAxisMove.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                if (EPrefs->tools_show_move_axis)
                {
                    EPrefs->tools_show_move_axis = false;
                }
                else
                {
                    EPrefs->tools_show_move_axis = true;
                    Tools->SetAction(etaMove);
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Show Move Axis"_RU >> u8"Показать Ось Перемещения");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        ETAxis Axis = Tools->GetAxis();
        // --------------------------------------------------------------------------------------------
        // Ось X
        {
            bool bPushColor = false;
            if (Axis == etAxisX)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tX.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                ExecCommand(COMMAND_CHANGE_AXIS, etAxisX, !Tools->GetSettings(etAxisX));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Select X Axis"_RU >> u8"Выбрать Ось X");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Ось Y
        {
            bool bPushColor = false;
            if (Axis == etAxisY)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tY.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                ExecCommand(COMMAND_CHANGE_AXIS, etAxisY, !Tools->GetSettings(etAxisY));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Select Y Axis"_RU >> u8"Выбрать Ось Y");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Ось Z
        {
            bool bPushColor = false;
            if (Axis == etAxisZ)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tZ.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                ExecCommand(COMMAND_CHANGE_AXIS, etAxisZ, !Tools->GetSettings(etAxisZ));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Select Z Axis"_RU >> u8"Выбрать Ось Z");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Ось ZX
        {
            bool bPushColor = false;
            if (Axis == etAxisZX)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tZX.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                ExecCommand(COMMAND_CHANGE_AXIS, etAxisZX, !Tools->GetSettings(etAxisZX));
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Select ZX Axis"_RU >> u8"Выбрать Ось ZX");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    ImGui::NewLine();
    // --------------------------------------------------------------------------------------------
    // View
    {
        ImGui::BeginGroup();
        // --------------------------------------------------------------------------------------------
        // Вид спереди.
        {
            {
                if (ImGui::ImageButton(m_tVFront.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewFront();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Front View"_RU >> u8"Вид спереди");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Вид сзади.
        {
            {
                if (ImGui::ImageButton(m_tVBack.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewBack();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Back View"_RU >> u8"Вид сзади");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Вид слева.
        {
            {
                if (ImGui::ImageButton(m_tVLeft.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewLeft();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Left View"_RU >> u8"Вид слева");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Вид справа.
        {
            {
                if (ImGui::ImageButton(m_tVRight.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewRight();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Right View"_RU >> u8"Вид справа");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Вид сверху.
        {
            {
                if (ImGui::ImageButton(m_tVTop.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewTop();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Top View"_RU >> u8"Вид сверху");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Вид снизу.
        {
            {
                if (ImGui::ImageButton(m_tVBottom.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewBottom();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Bottom View"_RU >> u8"Вид снизу");
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Сбросить Вид.
        {
            {
                if (ImGui::ImageButton(m_tVReset.Get(), ImVec2(16, ImGui::GetFontSize())))
                {
                    UI->Camera.ViewReset();
                    UI->RedrawScene();
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Reset View"_RU >> u8"Сбросить Вид");
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    ImGui::NewLine();
    // --------------------------------------------------------------------------------------------
    // Camera
    {
        ImGui::BeginGroup();
        ECameraStyle Camera = UI->Camera.GetStyle();
        // --------------------------------------------------------------------------------------------
        // Свободный режим камеры
        {
            bool bPushColor = false;
            if (Camera == csPlaneMove)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tPlaneMove.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                UI->Camera.SetStyle(csPlaneMove);
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Free camera mode"_RU >> u8"Свободный режим камеры");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Привязка камеры к центру координат|сцены
        {
            bool bPushColor = false;
            if (Camera == cs3DArcBall)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tArcBall.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                UI->Camera.SetStyle(cs3DArcBall);
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Snap the camera to the center of coordinates|scene"_RU >> u8"Привязка камеры к центру координат|сцены");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::Spacing();
        // --------------------------------------------------------------------------------------------
        // Автооблёт сцены камерой
        {
            bool bPushColor = false;
            if (Camera == csFreeFly)
            {
                bPushColor = true;
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Border));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_Border));
            }
            if (ImGui::ImageButton(m_tFreeFly.Get(), ImVec2(16, ImGui::GetFontSize())))
            {
                UI->Camera.SetStyle(csFreeFly);
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Automatic camera flyover of the scene"_RU >> u8"Автооблёт сцены камерой");
            }
            if (bPushColor)
            {
                ImGui::PopStyleColor();
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndGroup();
    }
    // --------------------------------------------------------------------------------------------
    // Gizmo
    {
        imManipulator.Render(Pos.x, Pos.y, Size.x, Size.y);
    }
}

