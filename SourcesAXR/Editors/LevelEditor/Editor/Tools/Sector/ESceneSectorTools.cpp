// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Sector/ESceneSectorTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Entry/Sector/sector.h"
#include "../../Entry/Portal/portal.h"
#include "../../Tools/Sector/ESceneSectorTools.h"
#include "../../Tools/Portal/EScenePortalTools.h"
#include "../../Tools/Sector/ESceneSectorControls.h"
#include "../../Tools/Portal/EScenePortalControls.h"
#include "../../Utils/portalutils.h"
#include "../../../UI/Tools/UISectorTool.h"
#include "../../../UI/Tools/UIPortalTool.h"
#include "../../../../FreeMagic/MgcConvexHull2D.h"
#include "../../../../FreeMagic/MgcAppr3DPlaneFit.h"
#include "../../../../ShaderEditor/SHCompilerTools.h"

/* TODO 1 -oAlexMX -cTODO: Create tools as AI Map */

void ESceneSectorTool::CreateControls()
{
    //	inherited::CreateControls();
    AddControl(xr_new<TUI_ControlSectorSelect>(estDefault, etaSelect, this));
    AddControl(xr_new<TUI_ControlSectorAdd>(estDefault, etaAdd, this));
    // frame
    pForm = xr_new<UISectorTool>();
    //  pFrame 			= xr_new<TfraSector>((TComponent*)0);
}

void ESceneSectorTool::RemoveControls()
{
    inherited::RemoveControls();
}

void ESceneSectorTool::_OnObjectRemove(CSceneObject* obj)
{
    if (obj && !m_Objects.empty())
    {
        auto* meshes = obj->Meshes();
        for (auto m_it = meshes->begin(); m_it != meshes->end(); ++m_it)
        {
            for (ObjectIt _F = m_Objects.begin(); _F != m_Objects.end(); ++_F)
            {
                CSector* sector = dynamic_cast<CSector*>(*_F);
                VERIFY(sector);
                if (sector->DelMesh(obj, &*m_it))
                    break;
            }
        }
    }
}

void ESceneSectorTool::OnObjectRemove(CCustomObject* O, bool bDeleting)
{
    inherited::OnObjectRemove(O, bDeleting);

    if (bDeleting)
    {
        CSceneObject* obj = dynamic_cast<CSceneObject*>(O);
        if (!obj)
        { /*
          CGroupObject* go = dynamic_cast<CGroupObject*>(O);
          if(go && !go->IsOpened())
          {
              ObjectList 					lst;
              go->GetObjects				(lst);

              ObjectList::iterator it 	= lst.begin();
              ObjectList::iterator it_e 	= lst.end();
              for(; it!=it_e; ++it)
              {
                  CSceneObject* obj2 	= dynamic_cast<CSceneObject*>(*it);
                  _OnObjectRemove(obj2);
              }
          } */
        }
        else
            _OnObjectRemove(obj);
    }
}

void ESceneSectorTool::OnBeforeObjectChange(CCustomObject* O)
{
    inherited::OnBeforeObjectChange(O);

    CSceneObject* obj = dynamic_cast<CSceneObject*>(O);
    if (obj && !m_Objects.empty())
    {
        auto* meshes = obj->Meshes();
        for (auto m_it = meshes->begin(); m_it != meshes->end(); m_it++)
        {
            for (ObjectIt _F = m_Objects.begin(); _F != m_Objects.end(); _F++)
            {
                CSector* sector = dynamic_cast<CSector*>(*_F);
                VERIFY(sector);
                if (sector->DelMesh(obj, &*m_it))
                    break;
            }
        }
    }
}

void ESceneSectorTool::FillProp(LPCSTR pref, PropItemVec& items)
{
    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Draw Solid"), &m_Flags, flDrawSolid);
    inherited::FillProp(pref, items);
}

CCustomObject* ESceneSectorTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CSector>(data, name);
    O->FParentTools  = this;
    return O;
}
