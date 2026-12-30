// Roman-n/HybridXRay e9e52c53, ShaderEditor/UIRightBarForm.cpp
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

UIShaderRightBarForm::UIShaderRightBarForm() {}

UIShaderRightBarForm::~UIShaderRightBarForm() {}

void UIShaderRightBarForm::Draw()
{
    ImGui::Begin("RightBar", 0);
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    // ------------------------------------------------------------------------------------------------------ //
    if (!STools->m_PreviewProps->Empty())
    {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (ImGui::CollapsingHeader(("  Preview"_RU >> u8"  Предпросмотр"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed))
        {
            ImGui::SameLine(0, 10);
            ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
            if (ImGui::BeginChild("Preview"_RU >> u8"Предпросмотр", ImVec2(0, 100), true))
            {
                ImGui::Dummy(ImVec2(0, 1));
                ImGui::AlignTextToFramePadding();
                ImGui::BeginGroup();
                STools->m_PreviewProps->Draw();
                ImGui::EndGroup();
            }
            ImGui::EndChild();
        }
    }
    // ------------------------------------------------------------------------------------------------------ //
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader(("  Item Properties"_RU >> u8"  Параметры объекта"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed))
    {
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        if (ImGui::BeginChild("Item Properties"_RU >> u8"Параметры объекта", ImVec2(0, 0), true))
        {
            ImGui::Dummy(ImVec2(0, 1));
            ImGui::AlignTextToFramePadding();
            ImGui::BeginGroup();
            STools->m_ItemProps->Draw();
            ImGui::EndGroup();
        }
        ImGui::EndChild();
    }
    ImGui::End();
}
