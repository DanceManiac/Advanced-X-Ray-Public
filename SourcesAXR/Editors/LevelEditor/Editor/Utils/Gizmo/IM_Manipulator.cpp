// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/Gizmo/IM_Manipulator.cpp
// Originally by B.O.R.S.C.H.T. team
// see https://bitbucket.org/stalker/xray-csky_borscht_sdk
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../Tools/Base/ESceneCustomOTools.h"
#include "../../Entry/CustomObject.h"
#include "../../../../xrEUI/ImGuizmo.h"
#include "IM_Manipulator.h"

IM_Manipulator imManipulator;

void           IM_Manipulator::Render(float canvasX, float canvasY, float canvasWidth, float canvasHeight)
{
    // The R4 viewport scope has already restored the game matrices at UI time.
    if (canvasWidth <= 0 || canvasHeight <= 0)
        return;
    Fmatrix View, Projection;
    UI->Camera.GetView(View);
    Projection.build_projection(deg2rad(UI->Camera.FOV()), UI->RenderAspect(),
        UI->Camera._Znear(), UI->Camera._Zfar());
    ImGuizmo::SetRect(canvasX, canvasY, canvasWidth, canvasHeight);
    ImGuizmo::SetDrawlist();

    ESceneCustomOTool* tool = LUI->Scene.GetOTool(LTools->CurrentClassID());
    if (!tool)
        return;

    ObjectList lst;
    tool->GetQueryObjects(lst, TRUE, TRUE, FALSE);
    if (lst.size() < 1)
        return;

    const bool IsCSParent   = Tools->GetSettings(etfCSParent);
    Fmatrix    ObjectMatrix = lst.front()->FTransform;
    Fmatrix    DeltaMatrix  = Fidentity;

    switch (LTools->GetAction())
    {
        case etaMove:
        {
            float  MoveSnap[3];
            float* PtrMoveSnap = LTools->GetSettings(etfMSnap) ? MoveSnap : nullptr;

            if (PtrMoveSnap)
                std::fill_n(MoveSnap, std::size(MoveSnap), Tools->m_MoveSnap);

            const bool IsManipulated = ImGuizmo::Manipulate((float*)&View, (float*)&Projection, ImGuizmo::TRANSLATE, ImGuizmo::WORLD, (float*)&ObjectMatrix, (float*)&DeltaMatrix, PtrMoveSnap);

            if (IsManipulated)
            {
                for (ObjectIt it = lst.begin(); it != lst.end(); it++)
                    (*it)->Move(DeltaMatrix.c);
            }
        }
        break;
        case etaRotate:
        {
            float  RotateSnap;
            float* PtrRotateSnap = LTools->GetSettings(etfASnap) ? &RotateSnap : nullptr;

            if (PtrRotateSnap)
                RotateSnap = rad2deg(Tools->m_RotateSnapAngle);

            Fvector OriginalRotation;

            ObjectMatrix.getXYZ(OriginalRotation);

            const bool IsManipulated = ImGuizmo::Manipulate((float*)&View, (float*)&Projection, ImGuizmo::ROTATE, ImGuizmo::WORLD, (float*)&ObjectMatrix, (float*)&DeltaMatrix, PtrRotateSnap);

            if (IsManipulated)
            {
                Fvector DeltaXYZ;

                DeltaMatrix.getXYZ(DeltaXYZ);

                for (ObjectIt it = lst.begin(); it != lst.end(); it++)
                {
                    void (CCustomObject::*Handler)(Fvector&, float);

                    if (IsCSParent)
                        Handler = &CCustomObject::RotateParent;
                    else
                        Handler = &CCustomObject::RotateLocal;

                    ((*it)->*Handler)(Fvector().set(0, 0, 1), -DeltaXYZ.z);
                    ((*it)->*Handler)(Fvector().set(1, 0, 0), -DeltaXYZ.x);
                    ((*it)->*Handler)(Fvector().set(0, 1, 0), -DeltaXYZ.y);
                }
                UI->UpdateScene();
            }
        }
        break;
        case etaScale:
        {
            float  ScaleSnap[3];
            float* PtrScaleSnap = LTools->GetSettings(etfScaleFixed) ? ScaleSnap : nullptr;

            if (PtrScaleSnap)
                std::fill_n(ScaleSnap, std::size(ScaleSnap), Tools->m_ScaleFixed);

            const bool IsManipulated = ImGuizmo::Manipulate((float*)&View, (float*)&Projection, ImGuizmo::SCALE, ImGuizmo::LOCAL, (float*)&ObjectMatrix, (float*)&DeltaMatrix, PtrScaleSnap);

            if (IsManipulated)
            {
                Fvector Scale;
                Scale.x = DeltaMatrix.i.magnitude();
                Scale.y = DeltaMatrix.j.magnitude();
                Scale.z = DeltaMatrix.k.magnitude();

                for (ObjectIt it = lst.begin(); it != lst.end(); it++)
                {
                    Fvector Scaled;
                    Scaled.mul(Scale, (*it)->GetScale());
                    (*it)->SetScale(Scaled);
                }
                UI->UpdateScene();
            }
        }
        break;
    }

    if (ImGuizmo::IsUsing() && !m_active)
    {
        // activate
        m_active = true;
    }

    if (!ImGuizmo::IsUsing() && m_active)
    {
        // deactivate
        LUI->Scene.UndoSave();
        m_active = false;
    }
}
