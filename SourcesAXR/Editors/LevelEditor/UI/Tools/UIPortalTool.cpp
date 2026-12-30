// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIPortalTool.cpp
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
UIPortalTool::UIPortalTool() {}

UIPortalTool::~UIPortalTool() {}

void UIPortalTool::Draw()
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
            if (ImGui::Button("Invert Orientation"_RU >> u8"Инвертировать", ImVec2(-1, 0)))
            {
                ObjectList lst;
                if (LUI->Scene.GetQueryObjects(lst, OBJCLASS_PORTAL, 1, 1, 0))
                {
                    for (ObjectIt it = lst.begin(); it != lst.end(); it++)
                    {
                        CPortal* _O = (CPortal*)*it;
                        _O->InvertOrientation(true);
                    }
                }
            }
            if (ImGui::Button("Compute All Portals"_RU >> u8"Компилировать все порталы", ImVec2(-1, 0)))
            {
                if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure want to destroy all existing portals and compute them again?"))
                {
                    int cnt = PortalUtils.CalculateAllPortals();
                    if (cnt)
                        Msg("Calculated '%d' portal(s).", cnt);
                }
            }
            if (ImGui::Button("Compute Sel. Portals"_RU >> u8"Компилировать выбранное", ImVec2(-1, 0)))
            {
                if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure want to destroy all existing portals and compute them again?"))
                {
                    int cnt = PortalUtils.CalculateSelectedPortals();
                    if (cnt)
                        Msg("Calculated '%d' portal(s).", cnt);
                }
            }
            if (ImGui::Button("Remove Similar"_RU >> u8"Очистить", ImVec2(-1, 0)))
            {
                tool->RemoveSimilar();
            }
        }
        ImGui::Separator();
        ImGui::EndGroup();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}
