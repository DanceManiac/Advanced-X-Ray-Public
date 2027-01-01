// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Shape/ESceneShapeTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../Entry/Shape/EShape.h"
#include "../../Tools/Shape/ESceneShapeTools.h"
#include "../../Tools/Shape/ESceneShapeControls.h"
#include "../../../UI/Tools/UIShapeTool.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"

void ESceneShapeTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    AddControl(xr_new<TUI_ControlShapeAdd>(estDefault, etaAdd, this));
    pForm                       = xr_new<UIShapeTool>();
    ((UIShapeTool*)pForm)->Tool = this;
}

void ESceneShapeTool::RemoveControls()
{
    inherited::RemoveControls();
}

CCustomObject* ESceneShapeTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CEditShape>(data, name);
    O->FParentTools  = this;
    return O;
}

void ESceneShapeTool::OnEditLevelBounds(bool recalc)
{
    ObjectList::iterator it          = m_Objects.begin();
    ObjectList::iterator it_e        = m_Objects.end();

    CEditShape*          level_shape = NULL;

    for (; it != it_e; ++it)
    {
        CEditShape* es = dynamic_cast<CEditShape*>(*it);
        R_ASSERT(es);
        if (es->m_shape_type == eShapeLevelBound)
        {
            level_shape = es;
            break;
        }
    }
    bool b_recalc = recalc || (level_shape == NULL);

    if (!level_shape)
    {
        level_shape               = dynamic_cast<CEditShape*>(CreateObject(NULL, "level_bbox"));
        level_shape->m_shape_type = eShapeLevelBound;
        Fmatrix M;
        M.identity();
        level_shape->add_box(M);

        LUI->Scene.AppendObject(level_shape);
    }

    if (b_recalc)
    {
        Fbox bg, br;
        bool HasBounds = LUI->Scene.GetBox(br, OBJCLASS_SCENEOBJECT);
        bool r1 = LUI->Scene.GetBox(bg, OBJCLASS_GROUP);
        if (r1)
            br.merge(bg);
        else if (!HasBounds)
            return;

        Fvector vec;
        br.getsize(vec);
        level_shape->FScale = vec;
        //      level_shape->OnUpdateTransform();
        //      level_shape->ApplyScale();

        br.getcenter(vec);
        level_shape->FPosition = vec;
        static_cast<CCustomObject*>(level_shape)->UpdateTransform(true);
        LUI->Scene.UndoSave();
    }
}
void ESceneShapeTool::OnActivate()
{
    inherited::OnActivate();
    ((UIShapeTool*)pForm)->EditLevelBound = false;
}

void ESceneShapeTool::OnDeactivate()
{
    inherited::OnDeactivate();
    ((UIShapeTool*)pForm)->EditLevelBound = false;
}
