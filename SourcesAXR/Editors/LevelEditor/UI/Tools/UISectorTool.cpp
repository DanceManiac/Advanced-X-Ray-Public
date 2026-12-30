// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UISectorTool.cpp
#include "../../Editor/UI_LevelMain.h"
#include "../../Editor/UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../../Scene/SceneSummaryInfo.h"
#include "../../../../xrEngine/device.h"
#include "../../../../Include/xrRender/DebugRender.h"
#include "../../../../Include/xrRender/DrawUtils.h"
#include "../../Editor/Entry/StaticObject/SceneObject.h"
#include "../../Editor/Entry/Sector/sector.h"
#include "../../Editor/Entry/Portal/portal.h"
#include "../../Editor/Tools/Sector/ESceneSectorTools.h"
#include "../../Editor/Tools/Portal/EScenePortalTools.h"
#include "../../Editor/Tools/Sector/ESceneSectorControls.h"
#include "../../Editor/Tools/Portal/EScenePortalControls.h"
#include "../../Editor/Utils/portalutils.h"
#include "UISectorTool.h"
#include "UIPortalTool.h"
#include "../../../FreeMagic/MgcConvexHull2D.h"
#include "../../../FreeMagic/MgcAppr3DPlaneFit.h"
#include "../../../ShaderEditor/SHCompilerTools.h"
UISectorTool::UISectorTool()
{
    m_Edit              = false;
    m_CreateNewMultiple = false;
    m_CreateNewSingle   = false;
    m_MeshAdd           = true;
    m_BoxPick           = false;
}

UISectorTool::~UISectorTool() {}
void UISectorTool::Draw()
{
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::CollapsingHeader(("  Commands"_RU >> u8"  Управление"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTableFlags_NoBordersInBody))
    {
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        ImGui::BeginGroup();
        {
            if (ImGui::Button("Validate Sectors"_RU >> u8"Проверка Секторов", ImVec2(-1, 0)))
            {
                PortalUtils.Validate(true);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Capture Volume"_RU >> u8"Захват уровней", ImVec2(-1, 0)))
            {
                CSector* S = PortalUtils.GetSelectedSector();
                if (S)
                {
                    S->CaptureInsideVolume();
                    LUI->Scene.UndoSave();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Distribute Objects"_RU >> u8"Распределить объекты", ImVec2(-1, 0)))
            {
                CSector* S = PortalUtils.GetSelectedSector();
                if (S)
                {
                    S->DistributeInsideObjects();
                    LUI->Scene.UndoSave();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::Separator();
            if (ImGui::Button("Create Default"_RU >> u8"Создать базовый сектор", ImVec2(-1, 0)))
            {
                CCustomObject* O = LUI->Scene.FindObjectByName(DEFAULT_SECTOR_NAME, OBJCLASS_SECTOR);
                if (O)
                    Msg("Default sector already present. Remove this and try again.");
                else
                {
                    if (!PortalUtils.CreateDefaultSector())
                        Msg("Default can't created.");
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Remove Default"_RU >> u8"Удалить базовый сектор", ImVec2(-1, 0)))
            {
                if (!PortalUtils.RemoveDefaultSector())
                    Msg("Default sector not found.");
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        ImGui::Separator();
        ImGui::EndGroup();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    // ------------------------------------------------------------------------------------------------------ //
    if (m_Edit && ImGui::CollapsingHeader(("  Edit"_RU >> u8"  Редактор"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTableFlags_NoBordersInBody))
    {
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        ImGui::BeginGroup();
        {
            ImGui::Separator();
            if (ImGui::Checkbox("Create New Single(From Mesh)"_RU >> u8"Создать одиночный(Для Меша)", &m_CreateNewSingle))
            {
                m_CreateNewMultiple = false;
            }
            if (ImGui::Checkbox("Create New Multiple(From Object)"_RU >> u8"Создать множественный(Для Объекта)", &m_CreateNewMultiple))
            {
                m_CreateNewSingle = false;
            }
            ImGui::Separator();
            ImGui::Separator();
            ImGui::Text("Meshes"_RU >> u8"Модель:");
            ImGui::SameLine();
            if (ImGui::RadioButton(" M+ "_RU >> u8" +Mеш ", m_MeshAdd))
            {
                m_MeshAdd = true;
            }
            ImGui::SameLine();
            if (ImGui::RadioButton(" M- "_RU >> u8" -Mеш ", !m_MeshAdd))
            {
                m_MeshAdd = false;
            }
            ImGui::Separator();
            if (ImGui::Checkbox("Box Pick"_RU >> u8"Выбрать кубические", &m_BoxPick))
                ;
            if (m_CreateNewSingle || m_CreateNewMultiple)
            {
                m_BoxPick = false;
            }
        }
        ImGui::Separator();
        ImGui::EndGroup();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}
