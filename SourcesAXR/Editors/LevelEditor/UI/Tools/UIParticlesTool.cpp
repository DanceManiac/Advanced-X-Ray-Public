// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIParticlesTool.cpp
#include "../../Editor/UI_LevelMain.h"
#include "../../Editor/UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../../Editor/Entry/Particles/EParticlesObject.h"
#include "UIParticlesTool.h"

void FillParticleItems(ListItemsVec& Items);

UIParticlesTool::UIParticlesTool()
{
    m_Current       = nullptr;
    m_ParticlesList = xr_new<UIItemListForm>();
    m_ParticlesList->SetOnItemFocusedEvent(TOnILItemFocused(this, &UIParticlesTool::OnItemFocused));
    ListItemsVec items;
    FillParticleItems(items);
    m_ParticlesList->AssignItems(items);
}

UIParticlesTool::~UIParticlesTool()
{
    xr_delete(m_ParticlesList);
}

void UIParticlesTool::Draw()
{
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::CollapsingHeader(("  Commands"_RU >> u8"  Управление Партиклов"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTableFlags_NoBordersInBody))
    {
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        ImGui::BeginGroup();
        {
            ImGui::Text("Ref's Select:   "_RU >> u8"Добавить:       ");
            ImGui::SameLine(0, 20);
            if (ImGui::Button(" + ", ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight())))
            {
                SelByRef(true);
            };
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine(0, 8);
            if (ImGui::Button(" - ", ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight())))
            {
                SelByRef(false);
            };
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::Text("Selected:        "_RU >> u8"Действие:       ");
            ImGui::SameLine(0, 21);
            if (ImGui::ArrowButton(" play ", ImGuiDir_Right))
            {
                ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_PS).begin();
                ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_PS).end();
                for (; _F != _E; _F++)
                {
                    if ((*_F)->Visible() && (*_F)->Selected())
                        ((EParticlesObject*)(*_F))->Play();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine(0, 8);
            if (ImGui::Button("stop", ImVec2(0, ImGui::GetFrameHeight())))
            {
                ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_PS).begin();
                ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_PS).end();
                for (; _F != _E; _F++)
                {
                    if ((*_F)->Visible() && (*_F)->Selected())
                        ((EParticlesObject*)(*_F))->Stop();
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        ImGui::Separator();
        ImGui::EndGroup();
    }
    // ------------------------------------------------------------------------------------------------------ //
    ImGui::Separator();
    ImGui::Text("Library:"_RU >> u8"Библиотека:", ImVec2(0.5f, 0.5f));
    ImGui::Separator();
    // ------------------------------------------------------------------------------------------------------ //
    if (ImGui::CollapsingHeader(("  Particles"_RU >> u8"  Партиклы"), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTableFlags_NoBordersInBody))
    {
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine(0, 10);
        ImGui::BulletTextColored(ImVec4(0.75, 1.5, 0, 0.85), "");
        ImGui::BeginGroup();
        {
            ImGui::Separator();
            m_ParticlesList->Draw();
            ImGui::Separator();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::EndGroup();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

void UIParticlesTool::SelByRef(bool flag)
{
    if (m_Current)
    {
        ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_PS).begin();
        ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_PS).end();
        for (; _F != _E; _F++)
        {
            if ((*_F)->Visible())
            {
                EParticlesObject* _O = (EParticlesObject*)(*_F);
                if (_O->RefCompare(m_Current))
                    _O->Select(flag);
            }
        }
    }
}

void UIParticlesTool::OnItemFocused(ListItem* item)
{
    m_Current = nullptr;
    if (item)
    {
        m_Current = item->Key();
    }
}
