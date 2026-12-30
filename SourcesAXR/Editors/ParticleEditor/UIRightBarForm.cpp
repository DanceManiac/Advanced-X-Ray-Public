// Roman-n/HybridXRay e9e52c53, ParticleEditor/UIRightBarForm.cpp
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


UIParticleRightBarForm::UIParticleRightBarForm() {}

UIParticleRightBarForm::~UIParticleRightBarForm() {}

void UIParticleRightBarForm::Draw()
{
    ImGui::Begin("RightBar", 0);
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::CollapsingHeader(("  Custom Object"_RU >> u8"  Пользовательский объект"), /*ImGuiTreeNodeFlags_DefaultOpen |*/ ImGuiTreeNodeFlags_Framed | ImGuiMouseCursor_Hand))
    {
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        if (ImGui::BeginChild("Custom Object"_RU >> u8"Пользовательский объект", ImVec2(0, 166), true, ImGuiStyleVar_WindowTitleAlign | ImGuiMouseCursor_Hand))
        {
            ImGui::Dummy(ImVec2(0, 1));
            ImGui::AlignTextToFramePadding();
            ImGui::BeginGroup();
            PTools->m_ObjectProps->Draw();
            ImGui::EndGroup();
        }
        ImGui::EndChild();
    }
    ImGui::Separator();
    // ------------------------------------------------------------------------------------------------------ //
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader(("  Item Properties"_RU >> u8"  Параметры объекта"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed | ImGuiMouseCursor_Hand))
    {
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        if (ImGui::BeginChild("Item Properties"_RU >> u8"Параметры объекта", ImVec2(0, 0), true, ImGuiStyleVar_WindowTitleAlign | ImGuiMouseCursor_Hand))
        {
            ImGui::Dummy(ImVec2(0, 1));
            ImGui::AlignTextToFramePadding();
            ImGui::BeginGroup();
            PTools->m_ItemProps->Draw();
            ImGui::EndGroup();
        }
        ImGui::EndChild();
    }
    ImGui::End();
}
