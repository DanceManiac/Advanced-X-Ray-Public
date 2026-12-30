// Roman-n/HybridXRay e9e52c53, ActorEditor/UI_ActorTools.cpp
//---------------------------------------------------------------------------

#include "stdafx.h"
#include "../../Include/xrRender/Kinematics.h"
#include "../../Include/xrRender/KinematicsAnimated.h"
#include "../../Include/xrRender/DrawUtils.h"
#include "../../xrEngine/Render.h"
#include "../../xrEngine/xrLevel.h"
#include "../../xrCDB/xr_area.h"
#include "../../xrCDB/ISpatial.h"
#include "../../xrPhysics/xrPhysics.h"
#include "../../xrPhysics/IPHWorld.h"
#include "../xrECore/Editor/pick_defs.h"
#include "../xrECore/Editor/ImageManager.h"
CActorTools* ATools = nullptr;
//------------------------------------------------------------------------------
#define CHECK_SNAP(R, A, C)   \
    {                         \
        R += A;               \
        if (fabsf(R) >= C)    \
        {                     \
            A = snapto(R, C); \
            R = 0;            \
        }                     \
        else                  \
        {                     \
            A = 0;            \
        }                     \
    }

static void ShapeRotate(CBone& Bone, const Fvector& _amount)
{
    Fvector amount = _amount;
    Fmatrix _IT;
    _IT.invert(Bone._LTransform());
    if (Tools->GetSettings(etfCSParent))
        _IT.transform_dir(amount);
    switch (Bone.shape.type)
    {
        case SBoneShape::stBox:
        {
            Fmatrix R;
            R.setXYZi(amount.x, amount.y, amount.z);
            Bone.shape.box.transform(Bone.shape.box, R);
        }
        break;
        case SBoneShape::stSphere:
            break;
        case SBoneShape::stCylinder:
        {
            Fmatrix R;
            R.setXYZi(amount.x, amount.y, amount.z);
            R.transform_dir(Bone.shape.cylinder.m_direction);
        }
        break;
    }
}

static void ShapeMove(CBone& Bone, const Fvector& _amount)
{
    Fvector amount = _amount;
    Fmatrix _IT;
    _IT.invert(Bone._LTransform());
    if (Tools->GetSettings(etfCSParent))
        _IT.transform_dir(amount);
    switch (Bone.shape.type)
    {
        case SBoneShape::stBox:
            Bone.shape.box.m_translate.add(amount);
            break;
        case SBoneShape::stSphere:
            Bone.shape.sphere.P.add(amount);
            break;
        case SBoneShape::stCylinder:
        {
            Bone.shape.cylinder.m_center.add(amount);
        }
        break;
    }
}

void CBone::BoneRotate( const Fvector& _axis, float angle)
{
    if (!fis_zero(angle))
    {
        if (Tools->GetSettings(etfCSParent))
        {
            // bind pose CS
            mot_rotate.x += _axis.x * angle;
            mot_rotate.y += _axis.y * angle;
            mot_rotate.z += _axis.z * angle;

            ClampByLimits();
            
        }
        else
        {
            // local CS
            Fmatrix mBind, mBindI, mRotate, mLocal, mLocalBP;
            mBind.setXYZi(rest_rotate);
            mBindI.invert(mBind);

            Fvector axis;
            _MTransform().transform_dir(axis, _axis);

            // rotation
            mRotate.rotation(axis, angle);
            mLocal.mul(mRotate, _MTransform());
            mLocal.getXYZi(mot_rotate);

            // local clamp
            Fvector mot;
            mLocalBP.mul(mBindI, mLocal);
            mLocalBP.getXYZi(mot);

            IK_data.clamp_by_limits(mot);

            mLocalBP.setXYZi(mot);
            mLocal.mul(mBind, mLocalBP);
            mLocal.getXYZi(mot_rotate);
        }
    }
}

static BOOL g_BatchWorking = FALSE;

void                  EngineModel::DeleteVisual()
{
    DeletePhysicsShell();
    if (m_pVisual)
        ::Render->model_Delete(m_pVisual, TRUE);
    m_pVisual = 0;
    m_pBlend  = 0;
}

void EngineModel::OnRender()
{
    Fmatrix temp = Fmatrix();
    UpdateObjectXform(temp);
}




CActorTools::CActorTools(xrGameMaterialLibraryInterface& Materials) : CToolCustom(Materials)
{
    m_CurrentSlot = 0;
    m_AVTransform.identity();
    m_IsPhysics           = false;
    m_ChooseSkeletonBones = false;
    m_Props               = 0;
    m_pEditObject         = 0;
    m_bObjectModified     = false;
    m_ObjectItems         = 0;
    m_Flags.zero();
    m_EditMode = emObject;
    fFogness   = 0.9f;
    dwFogColor = 0xffffffff;
}

CActorTools::~CActorTools() {}



const u32   color_bone_sel_color  = 0xFFFFFFFF;
const u32   color_bone_norm_color = 0xFFFFFF00;
const u32   color_bone_link_color = 0xFFA0A000;
const u32   color_bone_sel_cm     = 0xFFFF0000;
const u32   color_bone_norm_cm    = 0xFF700000;
const float joint_size            = 0.025f;

static void RenderActorBones(CEditableObject& Object, const Fmatrix& _parent)
{
    Fvector scale;
    Fmatrix parent = _parent;

    scale.x        = parent.i.normalize_magn();
    scale.y        = parent.j.normalize_magn();
    scale.z        = parent.k.normalize_magn();
    if (Object.IsSkeleton())
    {
        // render
        BoneVec& lst = Object.Bones();
        for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        {
            Fmatrix& M  = (*b_it)->_LTransform();
            Fvector  p1 = M.c;
            p1.mul(scale);
            parent.transform_tiny(p1);
            u32 c_joint = (*b_it)->flags.is(CBone::flSelected) ? color_bone_sel_color : color_bone_norm_color;
            if (EPrefs->object_flags.is(epoDrawJoints))
                DU->DrawJoint(p1, joint_size, c_joint);
            // center of mass
            if ((*b_it)->shape.type != SBoneShape::stNone)
            {
                Fvector cm;
                M.transform_tiny(cm, (*b_it)->center_of_mass);
                cm.mul(scale);
                parent.transform_tiny(cm);
                if ((*b_it)->flags.is(CBone::flSelected))
                {
                    float sz = joint_size * 2.f;
                    DU->DrawCross(cm, sz, sz, sz, sz, sz, sz, 0xFFFFFFFF, false);
                    DU->DrawRomboid(cm, joint_size * 0.7f, color_bone_sel_cm);
                }
                else
                {
                    DU->DrawRomboid(cm, joint_size * 0.7f, color_bone_norm_cm);
                }
            }

            if ((*b_it)->Parent())
            {
                Fvector p2 = (*b_it)->Parent()->_LTransform().c;
                p2.mul(scale);
                parent.transform_tiny(p2);
                DU->DrawLine(p1, p2, color_bone_link_color);
            }
            if (EPrefs->object_flags.is(epoDrawBoneAxis))
            {
                Fmatrix mat;
                mat.mul(parent, M);
                mat.c = p1;
                DU->DrawObjectAxis(mat, 0.03f, (*b_it)->flags.is(CBone::flSelected));
            }
            if (EPrefs->object_flags.is(epoDrawBoneNames))
            {

                u32 c = (*b_it)->flags.is(CBone::flSelected) ? 0xFFFFFFFF : 0xFF000000;
                u32 s = (*b_it)->flags.is(CBone::flSelected) ? 0xFF000000 : 0xFF909090;
                DU->OutText(p1, (*b_it)->Name().c_str(), c, s);
            }
            if (EPrefs->object_flags.is(epoDrawBoneShapes))
            {
                Fmatrix mat = M;

                // масштаб модели не влияет на шейпы
                // mat.mulA_43	(parent);
                // mat.c.mul	(scale);

                // Шейпы масштабируются вместе с моделью
                mat.mulA_43(_parent);

                u32 c = (*b_it)->flags.is(CBone::flSelected) ? 0x80ffffff : 0x300000ff;
                if ((*b_it)->shape.Valid())
                {
                    switch ((*b_it)->shape.type)
                    {
                        case SBoneShape::stBox:
                            DU->DrawOBB(mat, (*b_it)->shape.box, c, c);
                            break;
                        case SBoneShape::stSphere:
                            DU->DrawSphere(mat, (*b_it)->shape.sphere, c, c, TRUE, TRUE);
                            break;
                        case SBoneShape::stCylinder:
                            DU->DrawCylinder(mat, (*b_it)->shape.cylinder.m_center, (*b_it)->shape.cylinder.m_direction, (*b_it)->shape.cylinder.m_height, (*b_it)->shape.cylinder.m_radius, c, c, TRUE, TRUE);
                            break;
                    }
                }
            }
        }
    }
}

void CActorTools::Render()
{
    if (!m_bReady)
        return;
    PrepareLighting();
    m_PreviewObject.Render(Graphics);
    if (m_pEditObject)
    {
        Fmatrix World = IsEngineMode() ? Fidentity : m_AVTransform;
        if (IsPhysics())
            m_RenderObject.UpdateObjectXform(World);
        if (m_RenderObject.IsRenderable() && ActorMainForm->GetLeftBarForm()->GetRenderMode() == UIActorLeftBarForm::Render_Engine)
        {
            if (auto Commands = UI->GetViewportCommands())
                for (bool Strict : { false, true })
                    for (int Priority = 0; Priority < 4; ++Priority)
                        Commands->DrawVisual(m_RenderObject.m_pVisual, &World._11, Priority, Strict);
            if (EPrefs->object_flags.is(epoDrawJoints))
            {
                auto K = m_RenderObject.m_pVisual->dcast_PKinematics();
                if (K)
                {
                    u16 bcnt = K->LL_BoneCount();
                    for (u16 bidx = 0; bidx < bcnt; ++bidx)
                    {


                        Fmatrix M       = Fmatrix().mul(World, K->LL_GetTransform(bidx));

                        Fvector p1      = M.c;
                        u32     c_joint = color_bone_norm_color;
                        DU->DrawJoint(p1, joint_size, c_joint);

                        if (EPrefs->object_flags.is(epoDrawBoneAxis))
                        {
                            DU->DrawObjectAxis(M, 0.03f, false);
                        }
                    }
                }
            }
        }
        else
        {
            // update transform matrix
            if (!IsPhysics())
                World = m_AVTransform;
            if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
                static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode),
                UI->ViewFlags.is(rsRenderTextures), UI->ViewFlags.is(rsFilterLinear)))
            {
                m_pEditObject->Render(Graphics, World, nullptr, true);
                Graphics.End();
            }
            RenderActorBones(*m_pEditObject, World);
        }
    }

    inherited::Render();
}

void CActorTools::RenderEnvironment() {}

void CActorTools::OnFrame()
{
    if (!m_bReady)
        return;
    //.    if (m_KeyBar) m_KeyBar->UpdateBar();
    m_PreviewObject.Update();
    if (m_pEditObject)
    {
        // update matrix
        Fmatrix mTranslate, mRotate, mScale;
        mRotate.setXYZ(m_pEditObject->a_vRotate);
        mTranslate.translate(m_pEditObject->a_vPosition);
        mScale.scale(m_pEditObject->a_vScale, m_pEditObject->a_vScale, m_pEditObject->a_vScale);
        m_AVTransform.mul(mTranslate, mRotate);
        m_AVTransform.mulA_43(mScale);



        if (!ActorMainForm->GetKeyForm()->AutoChange())
        {
            m_pEditObject->m_SMParam.t_current = float(ActorMainForm->GetKeyForm()->Position());
        }
        if (!IsEngineMode() && m_pEditObject->IsSkeleton())
        {
            auto Motion = m_pEditObject->GetActiveSMotion();
            if (Motion)
            {
                auto& Time = m_pEditObject->m_SMParam;
                m_pEditObject->Evaluate(*Motion, Time.Frame());
                if (ActorMainForm->GetKeyForm()->AutoChange())
                    Time.Update(Device.fTimeDelta, Motion->fSpeed, !Motion->m_Flags.is(esmStopAtEnd));
            }
            else
                m_pEditObject->CalculateAnimation(nullptr);
        }
        if (m_RenderObject.IsRenderable() && m_pEditObject->IsSkeleton() && m_RenderObject.m_pVisual)
        {
            auto KA = m_RenderObject.m_pVisual->dcast_PKinematicsAnimated();
            if (KA && !ActorMainForm->GetKeyForm()->AutoChange() && m_RenderObject.m_pBlend)
            {
                float tm = float(ActorMainForm->GetKeyForm()->Position());
                for (int k = 0; k < MAX_PARTS; k++)
                {
                    if (KA->LL_PartBlendsCount(k))
                    {
                        CBlend* B      = KA->LL_PartBlend(k, 0);
                        B->timeCurrent = tm;
                    }
                }
            }

            IKinematics* K = m_RenderObject.m_pVisual->dcast_PKinematics();
            if (!K)
                return;
            // K->Bone_Calculate(&K->LL_GetData(K->LL_GetBoneRoot()),&Fidentity);
            if (!ActorMainForm->GetKeyForm()->AutoChange())
                K->CalculateBones_Invalidate();
            K->CalculateBones(TRUE);
        }
    }
    if (m_Flags.is(flRefreshShaders))
    {
        m_Flags.set(flRefreshShaders, FALSE);
        for (auto& Mesh : m_pEditObject->Meshes())
            Mesh.UnloadRenderBuffers();
    }
    if (m_Flags.is(flMakeThumbnail))
    {
        m_Flags.set(flMakeThumbnail, FALSE);
        RealMakeThumbnail();
    }
    if (m_Flags.is(flGenerateLODHQ) || m_Flags.is(flGenerateLODLQ))
    {
        RealGenerateLOD(m_Flags.is(flGenerateLODHQ));
        m_Flags.set(flGenerateLODHQ, FALSE);
        m_Flags.set(flGenerateLODLQ, FALSE);
    }
    if (m_Flags.is(flRefreshSubProps))
    {
        m_Flags.set(flRefreshSubProps, FALSE);

        xr_vector<ListItem*> items;
        m_ObjectItems->GetSelected(0, items, false);
        OnObjectItemsFocused(items);
    }

    if (m_Flags.is(flRefreshProps))
        RealUpdateProperties();


}

bool CActorTools::OnCreate()
{
    inherited::OnCreate();
    m_ObjectItems = xr_new<UIItemListForm>();
    m_ObjectItems->m_Flags.set(UIItemListForm::fMultiSelect, true);
    m_Props = xr_new<UIPropertiesForm>();
    m_Props->SetModifiedEvent(TOnModifiedEvent(this, &CActorTools::OnItemModified));
    m_ObjectItems->SetOnItemsFocusedEvent(TOnILItemsFocused(this, &CActorTools::OnObjectItemsFocused));
    m_PreviewObject.OnCreate();

    // key bar

    OnDeviceCreate();
    return true;
}

void CActorTools::OnDestroy()
{
    PhysicsStopSimulate();
    inherited::OnDestroy();

    xr_delete(m_Props);
    xr_delete(m_ObjectItems);
    m_PreviewObject.OnDestroy();
    UndoClear();

    m_PreviewObject.Clear();
    m_RenderObject.Clear();
    xr_delete(m_pEditObject);
}

bool CActorTools::IfModified()
{
    if (TUI::SessionClose == TUI::ShuttingDown)
        return true;
    if (IsModified())
    {
        int mr = ELog.DlgMsg(mtConfirmation, "# The '%s' has been modified.\nDo you want to save your changes?", GetEditFileName().c_str());
        switch (mr)
        {
            case mrYes:
                if (!ExecCommand(COMMAND_SAVE))
                    return false;
                else
                {
                    m_bObjectModified = false;
                }
                break;
            case mrNo:
                if (TUI::SessionClose == TUI::ConfirmingClose)
                    return true;
                m_bObjectModified = false;
                break;
            case mrCancel:
                return false;
        }
    }
    return true;
}

void CActorTools::Modified()
{
    m_bObjectModified = true;
    UndoSave();
    ExecCommand(COMMAND_UPDATE_CAPTION);
}
void CActorTools::OnBoneModified(void)
{
    Modified();
    RefreshSubProperties();
    UndoSave();
}
void CActorTools::OnItemModified(void)
{
    switch (m_EditMode)
    {
        case emObject:
            OnObjectModified();
            break;
        case emMotion:
            OnMotionDefsModified();
            break;
        case emBone:
            OnBoneModified();
            break;
        case emSurface:
            OnObjectModified();
            break;
        case emMesh:
            break;
    }
}

LPCSTR CActorTools::GetInfo()
{
    return 0;
}

void CActorTools::ZoomObject(BOOL bSelOnly)
{
    VERIFY(m_bReady);
    if (m_pEditObject)
    {
        Fbox BB;
        switch (m_EditMode)
        {
            case emBone:
            {
                BoneVec lst;
                if (m_pEditObject->GetSelectedBones(lst))
                {
                    BB.invalidate();
                    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
                    {
                        Fvector C = {0, 0, 0};
                        float   r = 0.5f;
                        switch ((*b_it)->shape.type)
                        {
                            case SBoneShape::stBox:
                                r = _max(_max((*b_it)->shape.box.m_halfsize.x, (*b_it)->shape.box.m_halfsize.y), (*b_it)->shape.box.m_halfsize.z);
                                C = (*b_it)->shape.box.m_translate;
                                break;
                            case SBoneShape::stSphere:
                                r = (*b_it)->shape.sphere.R;
                                C = (*b_it)->shape.sphere.P;
                                break;
                            case SBoneShape::stCylinder:
                                r = _max((*b_it)->shape.cylinder.m_height, (*b_it)->shape.cylinder.m_radius);
                                C = (*b_it)->shape.cylinder.m_center;
                                break;
                        }
                        (*b_it)->_LTransform().transform_tiny(C);
                        m_AVTransform.transform_tiny(C);
                        Fbox bb;
                        bb.set(C, C);
                        bb.grow(r);
                        BB.merge(bb);
                    }
                }
            }
            break;
            default:
                BB = m_pEditObject->GetBox();
        }
        UI->Camera.ZoomExtents(BB);
    }
}

bool CActorTools::Load(LPCSTR obj_name)
{
    xr_string full_name;
    full_name = obj_name;

    VERIFY(m_bReady);
    CEditableObject* O = xr_new<CEditableObject>(std::ref(MaterialLibrary));
    if (FS.exist(full_name.c_str()) && O->Load(full_name.c_str()))
    {
        xr_delete(m_pEditObject);
        m_pEditObject = O;
        ///  m_pEditObject->Optimize ();
        // delete visual
        m_RenderObject.Clear();

        ActorMainForm->GetLeftBarForm()->SetRenderMode(false);

        UpdateProperties();
        return true;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Can't load object file '%s'.", obj_name);
    }
    xr_delete(O);
    return false;
}

bool CActorTools::Save(LPCSTR obj_name, bool bInternal)
{
    xr_string full_name;
    full_name = obj_name;
    VERIFY(m_bReady);
    if (m_pEditObject)
    {
        if (m_pEditObject->Save(full_name.c_str()))
        {
            if (!bInternal)
                m_bObjectModified = false;
            return true;
        }
    }
    return false;
}

void CActorTools::Reload()
{
    VERIFY(m_bReady);
    // visual part
}

void CActorTools::OnDeviceCreate()
{
    if (m_pEditObject)
    {
        MakePreview();
    }
}

void CActorTools::OnDeviceDestroy()
{
    if (m_pEditObject)
    {
        for (auto& Mesh : m_pEditObject->Meshes())
            Mesh.UnloadRenderBuffers();
        m_RenderObject.DeleteVisual();
    }
}

void CActorTools::Clear()
{
    PhysicsStopSimulate();
    inherited::Clear();
    appended_motions.clear();
    m_CurrentMotion = "";
    m_CurrentSlot   = 0;
    // delete visuals

    xr_delete(m_pEditObject);
    m_RenderObject.Clear();
    //	m_PreviewObject.Clear();
    m_ObjectItems->ClearList();
    m_Props->ClearProperties();

    m_bObjectModified = false;
    m_Flags.set(flUpdateGeometry | flUpdateMotionDefs | flUpdateMotionKeys | flReadOnlyMode, FALSE);
    m_EditMode = emObject;

    UI->RedrawScene();
}

void             CActorTools::OnShowHint(SStringVec& SS) {}
extern xr_string MakeFullBoneName(CBone* bone);
bool             CActorTools::MouseStart(TShiftState Shift)
{
    inherited::MouseStart(Shift);
    switch (m_Action)
    {
        case etaSelect:
            switch (ActorMainForm->GetLeftBarForm()->GetPickMode())
            {
                case 2:
                {
                    CBone* B    = m_pEditObject->PickBone(UI->m_CurrentRStart, UI->m_CurrentRDir, m_AVTransform);
                    bool   bVal = B ? (Shift & ssAlt) ? false : ((Shift & ssCtrl) ? !B->Selected() : true) : false;
                    if (B)
                        SelectListItem(BONES_PREFIX, B ? MakeFullBoneName(B).c_str() : 0, bVal, (Shift & ssCtrl) || (Shift & ssAlt), true);
                }
                break;
                case 1:
                {
                    SRayPickInfo pinf;
                    float        dis = UI->ZFar();
                    Fmatrix      iTransform;
                    iTransform.invert(m_AVTransform);
                    if (m_pEditObject->RayPick(dis, UI->m_CurrentRStart, UI->m_CurrentRDir, iTransform, &pinf))
                    {
                        const auto* surf = pinf.e_mesh->GetSurfaceByFaceID(pinf.inf.id, *m_pEditObject);
                        xr_string s_name = xr_string("Surfaces\\") + xr_string(surf->Name.c_str());
                        m_ObjectItems->SelectItem(s_name.c_str());
                    }
                }
                break;
            }
            break;
        case etaAdd:
            break;
        case etaMove:
            break;
        case etaRotate:
            break;
    }
    return m_bHiddenMode;
}

bool CActorTools::MouseEnd(TShiftState Shift)
{
    inherited::MouseEnd(Shift);
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
        {
            switch (m_EditMode)
            {
                case emObject:
                    if (Shift & ssCtrl)
                        OnMotionKeysModified();
                    break;

                case emBone:
                    if (Shift & ssCtrl)
                        OnBoneModified();

                    if (Shift & ssAlt)
                        OnBoneModified();
                    break;
            }
        }
        break;
        case etaRotate:
        {
            switch (m_EditMode)
            {
                case emObject:
                    if (Shift & ssCtrl)
                        OnMotionKeysModified();
                    break;

                case emBone:
                    if (Shift & ssCtrl)
                        OnBoneModified();

                    if (Shift & ssAlt)
                        OnBoneModified();
                    break;
            }
        }
        break;
        case etaScale:
        {
            switch (m_EditMode)
            {
                case emBone:
                    if (Shift & ssCtrl)
                        OnBoneModified();
                    break;
            }
        }
        break;
    }
    return true;
}

void CActorTools::MouseMove(TShiftState Shift)
{
    inherited::MouseMove(Shift);
    if (!m_pEditObject)
        return;

    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
        {
            switch (m_EditMode)
            {
                case emObject:
                    m_pEditObject->a_vPosition.add(m_MovedAmount);
                    break;

                case emBone:
                    BoneVec lst;
                    if (m_pEditObject->GetSelectedBones(lst))
                    {
                        if (Shift & ssCtrl)
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                ShapeMove(*(*b_it), m_MovedAmount);
                        }
                        else if (Shift & ssAlt)
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                (*b_it)->BindMove(m_MovedAmount);

                            m_pEditObject->OnBindTransformChange();
                            RefreshSubProperties();
                        }
                        else
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                (*b_it)->BoneMove(m_MovedAmount);

                            RefreshSubProperties();
                        }
                    }
                    break;
            }
        }
        break;
        case etaRotate:
        {
            switch (m_EditMode)
            {
                case emObject:
                    if (Shift & ssCtrl)
                        m_pEditObject->a_vRotate.mad(m_RotateVector, m_RotateAmount);
                    break;

                case emBone:
                {
                    BoneVec lst;
                    Fvector rot;
                    rot.mul(m_RotateVector, m_RotateAmount);
                    if (m_pEditObject->GetSelectedBones(lst))
                    {
                        if (Shift & ssCtrl)
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                ShapeRotate(*(*b_it), rot);
                        }
                        else if (Shift & ssAlt)
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                (*b_it)->BindRotate(rot);

                            m_pEditObject->OnBindTransformChange();
                            RefreshSubProperties();
                        }
                        else
                        {
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                (*b_it)->BoneRotate(m_RotateVector, m_RotateAmount);

                            RefreshSubProperties();
                        }
                    }
                }
                break;
            }
        }
        break;
        case etaScale:
        {
            switch (m_EditMode)
            {
                case emBone:
                    if (Shift & ssCtrl)
                    {
                        BoneVec lst;
                        if (m_pEditObject->GetSelectedBones(lst))
                            for (BoneIt b_it = lst.begin(); b_it != lst.end(); ++b_it)
                                (*b_it)->ShapeScale(m_ScaleAmount);
                    }
                    break;
            }
        }
        break;
    }
}

bool CActorTools::Pick(TShiftState Shift)
{
    return false;
}

bool CActorTools::RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n)
{
    if (m_PreviewObject.m_pObject)
    {
        SRayPickInfo pinf;
        if (m_PreviewObject.m_pObject->RayPick(dist, start, dir, Fidentity, &pinf))
        {
            if (pt)
                pt->set(pinf.pt);
            if (n)
            {
                const Fvector* PT[3];
                const auto& Face = pinf.e_mesh->Faces()[pinf.inf.id];
                for (unsigned Corner = 0; Corner < 3; ++Corner)
                    PT[Corner] = &pinf.e_mesh->Vertices()[Face.pv[Corner].pindex];
                n->mknormal(*PT[0], *PT[1], *PT[2]);
            }
            return true;
        }
        else
            return false;
    }
    else
    {
        Fvector np;
        np.mad(start, dir, dist);
        if ((start.y > 0) && (np.y < 0.f))
        {
            if (pt)
                pt->set(start);
            if (n)
                n->set(0.f, 1.f, 0.f);
            return true;
        }
        else
            return false;
    }
}

void CActorTools::GetStatTime(float& a, float& b, float& c)
{
    if (m_RenderObject.IsRenderable() && ActorMainForm->GetLeftBarForm()->GetRenderMode() == UIActorLeftBarForm::Render_Engine && m_RenderObject.m_pBlend)
    {
        a = 0;
        b = m_RenderObject.m_pBlend->timeTotal / m_RenderObject.m_pBlend->speed;
        c = m_RenderObject.m_pBlend->timeCurrent / m_RenderObject.m_pBlend->speed;
        if (c > b)
        {
            int cnt = iFloor(c / b);
            c -= (cnt * b);
        }
    }
    else
    {
        if (ActorMainForm->GetLeftBarForm()->GetRenderMode() == UIActorLeftBarForm::Render_Editor && m_pEditObject && m_pEditObject->GetActiveSMotion())
        {
            SAnimParams& P = m_pEditObject->m_SMParam;
            a              = P.min_t;
            b              = P.max_t;
            c              = P.t_current;
        }
        else
        {
            a = 0;
            b = 0;
            c = 0;
        }
    }
}

bool CActorTools::IsEngineMode()
{
    return ActorMainForm->GetLeftBarForm()->GetRenderMode() == UIActorLeftBarForm::Render_Engine;
}

void CActorTools::SelectPreviewObject(bool bClear)
{
    if (bClear)
    {
        m_PreviewObject.Clear();
        return;
    }
    m_PreviewObject.SelectObject();
}

void CActorTools::SetPreviewObjectPrefs()
{
    m_PreviewObject.SetPreferences();
}

void CActorTools::OnObjectModified(void)
{
    m_Flags.set(flUpdateGeometry, TRUE);
    OnGeometryModified();
}

void CActorTools::ShowClipMaker() {}

bool CActorTools::Import(LPCSTR initial, LPCSTR obj_name)
{
    string_path full_name;
    if (initial)
        FS.update_path(full_name, initial, obj_name);
    else
        strcpy(full_name, obj_name);

    VERIFY(m_bReady);
    CEditableObject* O = xr_new<CEditableObject>(std::ref(MaterialLibrary));
    if (O->Load(full_name))
    {
        O->m_objectFlags.set(CEditableObject::eoDynamic, TRUE);
        O->m_objectFlags.set(CEditableObject::eoProgressive, TRUE);
        xr_delete(m_pEditObject);
        m_pEditObject = O;
        // delete visual
        m_RenderObject.Clear();
        ActorMainForm->GetLeftBarForm()->SetRenderMode(false);

        UpdateProperties();
        return true;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Can't load object file '%s'.", obj_name);
    }
    xr_delete(O);

    return false;
}

bool CActorTools::ExportOGF(LPCSTR name)
{
    if (m_pEditObject && m_pEditObject->ExportOGF(name, (m_pEditObject->m_objectFlags.is(CEditableObject::eoSoCInfluence) ? 2 : 4)))
        return true;
    return false;
}

bool CActorTools::ExportOMF(LPCSTR name)
{
    VERIFY(m_bReady);
    if (m_pEditObject && m_pEditObject->ExportOMF(name))
        return true;
    return false;
}

bool CActorTools::ExportOBJ(LPCSTR name)
{
    VERIFY(m_bReady);
    if (m_pEditObject && m_pEditObject->ExportOBJ(name))
        return true;
    return false;
}

bool CActorTools::ExportCPP(LPCSTR name)
{
    if (m_pEditObject)
    {
        auto& meshes = m_pEditObject->Meshes();
        string_path  tmp;
        IWriter*     W = FS.w_open(name);
        if (!W)
            return false;

        for (auto m_it = meshes.begin(); m_it != meshes.end(); m_it++)
        {
            CEditableMesh* mesh = &*m_it;
            const auto* faces = mesh->Faces().data();
            const auto* verts = mesh->Vertices().data();
            FvectorVec Generated(mesh->Faces().size() * 3);
            for (size_t Index = 0; Index < mesh->Faces().size(); ++Index)
            {
                const auto& Face = faces[Index];
                auto& Normal = Generated[Index * 3];
                Normal.mknormal(verts[Face.pv[0].pindex], verts[Face.pv[1].pindex], verts[Face.pv[2].pindex]);
                Generated[Index * 3 + 1] = Generated[Index * 3 + 2] = Normal;
            }
            const auto* vnormals = Generated.data();
            const auto* normals = mesh->Normals().empty() ? vnormals : mesh->Normals().data();
            sprintf(tmp, "MESH %s {", mesh->m_Name.c_str());
            W->w_string(tmp);
            sprintf(tmp, "\tVERTEX_COUNT %d", u32(mesh->Vertices().size()));
            W->w_string(tmp);
            sprintf(tmp, "\tFACE_COUNT %d", u32(mesh->Faces().size()));
            W->w_string(tmp);
            W->w_string("\tconst Fvector vertices[VERTEX_COUNT] = {");
            for (u32 v_id = 0; v_id < u32(mesh->Vertices().size()); v_id++)
            {
                sprintf(tmp, "\t\t{% 3.6f,\t% 3.6f,\t% 3.6f},", VPUSH(verts[v_id]));
                W->w_string(tmp);
            }
            W->w_string("\t}");
            W->w_string("\tconst u16 faces[FACE_COUNT*3] = {");
            for (u32 f_id = 0; f_id < u32(mesh->Faces().size()); f_id++)
            {
                sprintf(tmp, "\t\t%-d,\t\t%-d,\t\t%-d,", faces[f_id].pv[0].pindex, faces[f_id].pv[1].pindex, faces[f_id].pv[2].pindex);
                W->w_string(tmp);
            }
            W->w_string("\t}");
            W->w_string("\tconst Fvector normals[FACE_COUNT*3] = {");
            for (u32 n_id = 0; n_id < u32(mesh->Faces().size()) * 3; n_id++)
            {
                sprintf(tmp, "\t\t{% 3.6f,\t% 3.6f,\t% 3.6f},", VPUSH(normals[n_id]));
                W->w_string(tmp);
            }
            W->w_string("\t}");
            W->w_string("\tconst Fvector vnormals[FACE_COUNT*3] = {");
            for (u32 vn_id = 0; vn_id < u32(mesh->Faces().size()) * 3; vn_id++)
            {
                sprintf(tmp, "\t\t{% 3.6f,\t% 3.6f,\t% 3.6f},", VPUSH(vnormals[vn_id]));
                W->w_string(tmp);
            }
            W->w_string("\t}");
            W->w_string("}");
        }
        FS.w_close(W);
        return true;
    }
    return false;
}

#include "../xrECore/Editor/EDetailModel.h"
bool CActorTools::ExportDM(LPCSTR name)
{
    VERIFY(m_bReady);
    if (m_pEditObject)
    {
        Msg("# ..Export [%s]", name);
        EDetail DM = EDetail(false);
        if (!DM.Update(m_pEditObject->GetName()))
            return false;
        DM.Export(name);
        Msg("+ ..File [%s] exported", name);
        return true;
    }
    return false;
}

void CActorTools::WorldMotionRotate(const Fvector& R)
{
    R_ASSERT(m_pEditObject && (!m_CurrentMotion.empty()));
    CSMotion* M      = m_pEditObject->FindSMotionByName(m_CurrentMotion.c_str());
    int       rootId = m_pEditObject->GetRootBoneID();
    M->WorldRotate(rootId, R.y, R.x, R.z);
    OnMotionKeysModified();
}

void CActorTools::SetCurrentMotion(LPCSTR name, u16 slot)
{
    if (m_pEditObject)
    {
        if ((m_CurrentMotion != name) || (m_CurrentSlot != slot))
        {
            m_CurrentMotion = name;
            m_CurrentSlot   = slot;
            CSMotion* M     = m_pEditObject->FindSMotionByName(name);
            if (M)
            {
                m_pEditObject->SetActiveSMotion(M);
            }
            PlayMotion();
        }
    }
}

CSMotion* CActorTools::GetCurrentMotion()
{
    return m_pEditObject ? m_pEditObject->FindSMotionByName(m_CurrentMotion.c_str()) : 0;
}

CSMotion* CActorTools::FindMotion(LPCSTR name)
{
    return m_pEditObject ? m_pEditObject->FindSMotionByName(name) : 0;
}

LPCSTR CActorTools::ExtractMotionName(LPCSTR full_name, LPCSTR prefix)
{
    LPCSTR _templ = "\\Slot ";
    if (0 == strstr(full_name, _templ))
        return full_name + xr_strlen(prefix) + 1;
    else
    {
        LPCSTR mot_nm = strstr(full_name, _templ);
        mot_nm += xr_strlen(_templ);
        while (isdigit(*mot_nm))
        {
            ++mot_nm;
        }
        return mot_nm + 1;
    }
    //    	return full_name + xr_strlen(prefix) + 1 + xr_strlen(_templ) + 1;
}

u16 CActorTools::ExtractMotionSlot(LPCSTR full_name, LPCSTR prefix)
{
    LPCSTR _templ  = "\\Slot ";
    u16    slot    = 0;
    LPCSTR slot_nm = strstr(full_name, _templ);
    if (0 != slot_nm)
    {
        string16 tmp;
        slot_nm += xr_strlen(_templ);
        u32 ii = 0;
        while (isdigit(*slot_nm))
        {
            tmp[ii] = slot_nm[0];
            ++slot_nm;
            ++ii;
        }
        tmp[ii] = 0;
        slot    = u16(atoi(tmp) - 1);
    }
    return slot;
}

xr_string CActorTools::BuildMotionPref(u16 slot, LPCSTR prefix)
{
    VERIFY(slot < MAX_ANIM_SLOT);
    string32 slot_nm;
    sprintf(slot_nm, "Slot %1d", slot + 1);
    return PrepareKey(prefix, slot_nm).c_str();
}

void CActorTools::OptimizeMotions()
{
    if (m_pEditObject)
    {
        m_pEditObject->OptimizeSMotions();
        Modified();
        UndoSave();
    }
}

BOOL CImageManager::CreateOBJThumbnail(LPCSTR tex_name, CEditableObject* obj, int age)
{
    BOOL    bResult  = TRUE;
    // save render params
    Flags32 old_flag = UI->ViewFlags;
    // set render params
    UI->ViewFlags.set(rsStatistic | rsDrawGrid, FALSE);
    //	u32 cc						= 	EPrefs.scene_clear_color;
    //	EPrefs.scene_clear_color 	= 	0x00333333;

    U32Vec pixels;
    u32    w = 512, h = 512;
    if (UI->MakeScreenshot(pixels, w, h))
    {
        EObjectThumbnail tex(tex_name, false);
        tex.CreateFromData(pixels.data(), w, h, obj->GetFaceCount(), obj->GetVertexCount());
        bResult = tex.SaveObject(age);
    }
    else
    {
        bResult = FALSE;
        ELog.DlgMsg(mtError, "! Can't make screenshot.");
    }

    // restore render params
    UI->ViewFlags = old_flag;
    //	EPrefs.scene_clear_color 	= cc;
    return bResult;
}

void CActorTools::RealMakeThumbnail()
{
    if (CurrentObject())
    {
        CEditableObject* obj = CurrentObject();
        xr_string        tex_name, obj_name;
        tex_name = EFS.ChangeFileExt(obj->GetName(), ".thm");
        obj_name = EFS.ChangeFileExt(obj->GetName(), ".object");
        if (!FS.exist(obj_name.c_str()))
            return;

        if (ImageLib.CreateOBJThumbnail(tex_name.c_str(), obj, FS.get_file_age(obj_name.c_str())))
        {
            ELog.Msg(mtInformation, "+ Thumbnail successfully created.");
        }
        else
        {
            ELog.Msg(mtError, "! Making thumbnail failed.");
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Can't create thumbnail. Empty scene.");
    }
}

void CActorTools::RealGenerateLOD(bool hq)
{
    if (m_pEditObject)
    {
        bool engine_render = ActorMainForm->GetLeftBarForm()->GetRenderMode() == UIActorLeftBarForm::Render_Engine;
        ActorMainForm->GetLeftBarForm()->SetRenderMode(false);
        CEditableObject* O = m_pEditObject;

        if (O && O->IsMUStatic())
        {
            BOOL bLod = O->m_objectFlags.is(CEditableObject::eoUsingLOD);
            O->m_objectFlags.set(CEditableObject::eoUsingLOD, FALSE);
            xr_string tex_name;
            tex_name = EFS.ChangeFileExt(O->GetName(), "");

            string_path fname;
            FS.update_path(fname, _objects_, "");

            if (tex_name.find(fname) == 0)
            {
                tex_name.erase(0, xr_strlen(fname));
            }

            string_path tmp;
            strcpy(tmp, tex_name.c_str());
            _ChangeSymbol(tmp, '\\', '_');
            _ChangeSymbol(tmp, ':', '_');
            tex_name = xr_string("lod_") + tmp;
            tex_name = EFS.AppendFolderToName(tex_name, 1, TRUE);
            const bool Saved = ImageLib.CreateLODTexture(*O, tex_name.c_str(), hq ? 4 : 1);
            for (auto& Mesh : O->Meshes())
                Mesh.UnloadRenderBuffers();
            O->m_objectFlags.set(CEditableObject::eoUsingLOD, bLod);
            if (!Saved)
                ELog.Msg(mtError, "! LOD for object '%s' could not be saved.", O->GetName());
            else
                ELog.Msg(mtInformation, "+ LOD for object '%s' successfully created.", O->GetName());
        }
        else
        {
            ELog.Msg(mtError, "! Can't create LOD texture from non 'Multiple Usage' object.", O->GetName());
        }
        ActorMainForm->GetLeftBarForm()->SetRenderMode(engine_render);
    }
}

bool CActorTools::BatchConvert(LPCSTR fn, int flags, float scale)
{
    CInifile Manifest(fn, TRUE, TRUE, FALSE);
    const auto SafeRelative = [](LPCSTR Name)
    {
        return Name && *Name && *Name != '\\' && !strpbrk(Name, ":/") && !strstr(Name, "..") &&
            xr_strlen(Name) < sizeof(string_path) / 2;
    };
    const auto Convert = [&](LPCSTR Section, bool Motions)
    {
        if (!Manifest.section_exist(Section))
            return true;
        const auto& Entries = Manifest.r_section(Section).Data;
        Msg("# Start converting %u %s items...", unsigned(Entries.size()), Section);
        bool Success = !Entries.empty();
        for (const auto& Entry : Entries)
        {
            if (UI->NeedAbort())
                return false;
            if (!SafeRelative(Entry.first.c_str()) || !SafeRelative(Entry.second.c_str()))
            {
                Msg("! Invalid relative path in [%s]", Section);
                Success = false;
                continue;
            }
            string_path Source, Target;
            FS.update_path(Source, _objects_, EFS.ChangeFileExt(Entry.first.c_str(), ".object").c_str());
            FS.update_path(Target, _game_meshes_, EFS.ChangeFileExt(Entry.second.c_str(), Motions ? ".omf" : ".ogf").c_str());
            CEditableObject Object(MaterialLibrary);
            bool Converted = FS.exist(Source) && Object.Load(Source);
            if (Converted)
            {
                Object.a_vScale = scale;
                Object.a_vAdjustMass = (flags & 1) != 0;
                Converted = Motions ? Object.ExportOMF(Target) :
                    Object.ExportOGF(Target, Object.m_objectFlags.is(CEditableObject::eoSoCInfluence) ? 2 : 4);
            }
            Msg("%s %s -> %s", Converted ? "+ OK" : "! FAILED", Source, Target);
            Success &= Converted;
        }
        return Success;
    };
    if (!Manifest.section_exist("ogf") && !Manifest.section_exist("omf"))
        return false;
    const BOOL Previous = g_BatchWorking;
    g_BatchWorking = TRUE;
    const bool Geometry = Convert("ogf", false);
    const bool Animation = Convert("omf", true);
    g_BatchWorking = Previous;
    return Geometry && Animation;
}

void CActorTools::PhysicsSimulate()
{
    if (!m_pEditObject || !m_pEditObject->IsSkeleton() || m_IsPhysics || physics_world())
        return;
    // The AXR physics shell binds to the actual R4 kinematics of this object.
    if (!m_RenderObject.IsRenderable() || !IsEngineMode())
        MakePreview();
    if (!m_RenderObject.IsRenderable())
        return;
    CreatePhysicsWorld();
    if (!ObjectSpace)
        return;
    Fmatrix Initial = Fidentity;
    m_RenderObject.CreatePhysicsShell(&Initial);
    m_IsPhysics = m_RenderObject.HasPhysicsShell();
    if (!m_IsPhysics)
        DestroyPhysicsWorld();
    else
        ActorMainForm->GetLeftBarForm()->SetRenderMode(true);
}

void CActorTools::PhysicsStopSimulate()
{
    m_IsPhysics = false;
    m_RenderObject.DeletePhysicsShell();
    DestroyPhysicsWorld();
}

void CActorTools::CreatePhysicsWorld()
{
    if (ObjectSpace || physics_world() || !g_SpatialSpace || !g_SpatialSpacePhysic || !strstr(Core.Params, "-sdk"))
        return;
    IReader* File = FS.r_open("$server_data_root$", "ActorEditorLevel.cform");
    if (!File)
    {
        Msg("! Missing ActorEditorLevel.cform");
        return;
    }
    hdrCFORM Header = {};
    if (File->elapsed() >= sizeof(Header))
        File->r(&Header, sizeof(Header));
    if (Header.version != CFORM_CURRENT_VERSION || Header.vertcount < 3 || Header.facecount < 1 ||
        size_t(File->elapsed()) != Header.vertcount * sizeof(Fvector) + Header.facecount * sizeof(CDB::TRI_DEPRECATED))
    {
        FS.r_close(File);
        Msg("! Invalid ActorEditorLevel.cform");
        return;
    }
    auto Verts = reinterpret_cast<Fvector*>(File->pointer());
    auto Input = reinterpret_cast<CDB::TRI_DEPRECATED*>(Verts + Header.vertcount);
    xr_vector<CDB::TRI> Faces;
    Faces.reserve(Header.facecount);
    for (u32 Index = 0; Index < Header.facecount; ++Index)
    {
        const auto& Face = Input[Index];
        if (Face.verts[0] >= Header.vertcount || Face.verts[1] >= Header.vertcount || Face.verts[2] >= Header.vertcount)
        {
            FS.r_close(File);
            Msg("! Invalid ActorEditorLevel.cform vertex index");
            return;
        }
        Faces.emplace_back(Input[Index]);
    }
    ObjectSpace = xr_new<CObjectSpace>();
    ObjectSpace->Create(Verts, Faces.data(), Header, nullptr, nullptr, nullptr);
    FS.r_close(File);
    create_physics_world(false, ObjectSpace, nullptr, &Device);
}

void CActorTools::DestroyPhysicsWorld()
{
    if (ObjectSpace && physics_world())
        destroy_physics_world();
    xr_delete(ObjectSpace);
}

bool CActorTools::GetSelectionPosition(Fmatrix& result)
{
    result = m_AVTransform;
    return true;
}

void PreviewModel::OnCreate()
{
    m_Props = xr_new<UIPropertiesForm>();
}

void PreviewModel::OnDestroy()
{
    Clear();
    xr_delete(m_Props);
}

void PreviewModel::Clear()
{
    xr_delete(m_pObject);
    m_LastObjectName.clear();
    m_vPosition.set(0.f, 0.f, 0.f);
}

void PreviewModel::SelectObject()
{
    UIChooseForm::SelectItem(smObject, 1, m_LastObjectName.c_str());
    Choosing = true;
}

void PreviewModel::Draw(xrGameMaterialLibraryInterface& Materials)
{
    if (Choosing)
    {
        xr_string Name;
        bool Accepted = false;
        if (UIChooseForm::GetResult(Accepted, Name))
        {
            Choosing = false;
            if (Accepted && !Name.empty())
            {
                string_path Path;
                auto Object = xr_new<CEditableObject>(std::ref(Materials));
                if (FS.exist(Path, "$objects$", Name.c_str(), ".object") && Object->Load(Path))
                {
                    Clear();
                    m_pObject = Object;
                    m_LastObjectName = Name;
                }
                else
                {
                    xr_delete(Object);
                    ELog.Msg(mtError, "! Can't load preview object '%s'.", Name.c_str());
                }
            }
        }
        else
            UIChooseForm::Update();
    }
    if (ShowProperties)
    {
        if (ImGui::Begin("Preview prefs"_RU >> u8"Настройки предпросмотра", &ShowProperties))
            m_Props->Draw();
        ImGui::End();
    }
}

static xr_token		sa_token					[ ]={
    { "+Z",		PreviewModel::saZp	},
    { "-Z",		PreviewModel::saZn	},
    { "+X",		PreviewModel::saXp	},
    { "-X",		PreviewModel::saXn	},
    { 0,		0								}
};

void PreviewModel::SetPreferences()
{
    PropItemVec items;
    PHelper().CreateFlag32		(items, 	"Scroll", 		&m_Flags, 		pmScroll);
    PHelper().CreateFloat		(items, 	"Speed (m/c)",	&m_fSpeed,		-10000.f,10000.f,0.01f,2);
    PHelper().CreateFloat		(items, 	"Segment (m)",	&m_fSegment,	0.01f,10000.f,0.01f,2);
    PHelper().CreateToken32		(items,		"Scroll axis",	(u32*)&m_ScrollAxis,	sa_token);
    m_Props->AssignItems		(items);
    ShowProperties = true;
}
void PreviewModel::Render(CEditorRenderDevice& Graphics)
{
    if (m_pObject){
        float angle;
        switch (m_ScrollAxis){
        case saZp: angle = 0;		break;
        case saZn: angle = PI;		break;
        case saXp: angle = PI_DIV_2;break;
        case saXn: angle =-PI_DIV_2;break;
        default: return;
        }
        Fmatrix R,T;
        R.rotateY(angle);
        T.translate(m_vPosition);
        T.mulA_43(R);
        if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
            static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode),
            UI->ViewFlags.is(rsRenderTextures), UI->ViewFlags.is(rsFilterLinear)))
        {
            m_pObject->Render(Graphics, T);
            Graphics.End();
        }
    }
}

void PreviewModel::Update()
{
    if (m_Flags.is(pmScroll))
    {
        m_vPosition.z += m_fSpeed*Device.fTimeDelta;
        if (m_fSegment > EPS)
            m_vPosition.z = fmodf(m_vPosition.z, m_fSegment);
    }
}



void CActorTools::PrepareLighting()
{
    Lighting.PrepareModel();
    Graphics.SetLighting(UI->ViewFlags.is(rsLighting) ? &Lighting : nullptr);
}

