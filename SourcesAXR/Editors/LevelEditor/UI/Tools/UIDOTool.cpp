// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIDOTool.cpp
#include "../../Editor/UI_LevelMain.h"
#include "../../Editor/UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../../../xrECore/Editor/EditorTexture.h"
#include "../../../xrECore/Editor/EThumbnail.h"
#include "../../Editor/Tools/Details/ESceneDOTools.h"
#include "../../UI/Tools/UIDOTool.h"
#include "../../UI/UIDOShuffle.h"
#include "../../UI/UIDOOneColor.h"
UIDOTool::UIDOTool()
{
    m_DOShuffle = false;
}

UIDOTool::~UIDOTool() {}

void UIDOTool::SaveChanges()
{
    DM->SetChanged(TRUE);
    LUI->Scene.UndoSave();
}

void UIDOTool::Draw()
{
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::CollapsingHeader(("  Commands"_RU >> u8"  Редактор Растительности"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTableFlags_NoBordersInBody))
    {
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        ImGui::BeginGroup();
        {
            if (ImGui::Button("First Initialize"_RU >> u8"Первая сборка", ImVec2(-1, 0)))
            {
                if (DM->Initialize())
                    SaveChanges();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Reinitialize All"_RU >> u8"Пересобрать всё", ImVec2(-1, 0)))
            {
                if (DM->Reinitialize())
                    SaveChanges();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Reinitialize Objects Only"_RU >> u8"Пересобрать одиночные", ImVec2(-1, 0)))
            {
                if (DM->UpdateObjects(true, false))
                    SaveChanges();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Reinitialize Selected Slot Objects"_RU >> u8"Пересобрать в таблице", ImVec2(-1, 0)))
            {
                if (DM->UpdateObjects(false, true))
                    SaveChanges();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::Separator();
            ImGui::Separator();
            if (ImGui::Button("Update Renderer"_RU >> u8"Обновить", ImVec2(-1, 0)))
            {
                DM->InvalidateCache();
                SaveChanges();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::Separator();
            ImGui::Separator();
            if (ImGui::Button("Clear Slots"_RU >> u8"Очистить таблицу", ImVec2(-1, 0)))
            {
                if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to reset slots?") == mrYes)
                {
                    DM->ClearSlots();
                    SaveChanges();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Clear Details"_RU >> u8"Очистить в сцене", ImVec2(-1, 0)))
            {
                if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to clear details?") == mrYes)
                {
                    ExecCommand(COMMAND_UPDATE_PROPERTIES);
                    DM->Clear();
                    SaveChanges();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::Separator();
            ImGui::Separator();
            if (ImGui::Button("Object List"_RU >> u8"Открыть таблицу", ImVec2(-1, 0)))
            {
                m_DOShuffle = true;
                UIDOShuffle::Show(DM);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        ImGui::EndGroup();
    }
}

void UIDOTool::OnDrawUI()
{
    if (m_DOShuffle)
    {
        if (UIDOShuffle::GetResult())
        {
            m_DOShuffle = false;
            SaveChanges();
        }
        UIDOShuffle::Update();
    }
}
