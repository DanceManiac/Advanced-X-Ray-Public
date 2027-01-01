// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Spawn/ESceneSpawnControls.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Spawn/SpawnPoint.h"
#include "../../Tools/Spawn/ESceneSpawnTools.h"
#include "../../Tools/Spawn/ESceneSpawnControls.h"
#include "../../../UI/Tools/UISpawnTool.h"
#include "../../Entry/Shape/EShape.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../xrECore/Editor/EditObject.h"

TUI_ControlSpawnAdd::TUI_ControlSpawnAdd(int st, int act, ESceneToolBase* parent): TUI_CustomControl(st, act, parent) {}

bool TUI_ControlSpawnAdd::AppendCallback(SBeforeAppendCallbackParams* p)
{
    LPCSTR ref_name = ((UISpawnTool*)parent_tool->pForm)->Current();
    if (!ref_name)
    {
        Msg("Nothing selected.");
        return false;
    }
    if (LUI->Scene.m_LevelOp.m_LevelPrefix.c_str())
    {
        p->name_prefix = LUI->Scene.m_LevelOp.m_LevelPrefix.c_str();
        p->name_prefix += "_";
    }
    p->name_prefix += ref_name;
    p->data = (void*)ref_name;
    return (0 != p->name_prefix.length());
}

bool TUI_ControlSpawnAdd::Start(TShiftState Shift)
{
    UISpawnTool* F = (UISpawnTool*)parent_tool->pForm;
    if (F->IsAttachObject())
    {
        CCustomObject* from = LUI->Scene.RayPickObject(UI->ZFar(), UI->m_CurrentRStart, UI->m_CurrentRDir, OBJCLASS_DUMMY, 0, 0);
        if (from && from->FClassID != OBJCLASS_SPAWNPOINT)
        {
            ObjectList lst;
            int        cnt = LUI->Scene.GetQueryObjects(lst, OBJCLASS_SPAWNPOINT, 1, 1, 0);
            if (1 != cnt)
                Msg("Select one shape.");
            else
            {
                CSpawnPoint* base = dynamic_cast<CSpawnPoint*>(lst.back());
                R_ASSERT(base);
                if (base->AttachObject(from))
                {
                    if (!(Shift & ssAlt))
                    {
                        F->SetAttachObject(false);
                        ResetActionToSelect();
                    }
                }
                else
                {
                    Msg("Attach impossible.");
                }
            }
        }
        else
        {
            Msg("Attach impossible.");
        }
    }
    else
    {
        DefaultAddObject(Shift, TBeforeAppendCallback(this, &TUI_ControlSpawnAdd::AppendCallback));
    }
    return false;
}
