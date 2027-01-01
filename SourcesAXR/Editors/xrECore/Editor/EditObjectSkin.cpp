// Roman-n/HybridXRay e9e52c53, EditObjectEditor.cpp, EditObjectSkin.cpp, xrEngine/BoneEditor.cpp
#include "EditObject.h"

void SJointIKData::clamp_by_limits(Fvector& dest_xyz)
{
    switch (type)
    {
        case jtRigid:
            dest_xyz.set(0.f, 0.f, 0.f);
            break;
        case jtJoint:
            clamp(dest_xyz.x, limits[0].limit.x, limits[0].limit.y);
            clamp(dest_xyz.y, limits[1].limit.x, limits[1].limit.y);
            clamp(dest_xyz.z, limits[2].limit.x, limits[2].limit.y);
            break;
        case jtWheel:
            clamp(dest_xyz.x, limits[0].limit.x, limits[0].limit.y);
            dest_xyz.y = 0;
            break;
        case jtSlider:
            dest_xyz.x = 0.f;
            dest_xyz.y = 0.f;
            clamp(dest_xyz.z, limits[1].limit.x, limits[1].limit.y);
            break;

    }
}

void CBone::ShapeScale(const Fvector& _amount)
{
    switch (shape.type)
    {
        case SBoneShape::stBox:
        {
            Fvector amount = _amount;
            //		Fmatrix _IT;_IT.invert(_LTransform());
            //		_IT.transform_dir(amount,_amount);
            //		if (Tools->GetSettings(etfCSParent)) _IT.transform_dir(amount);
            shape.box.m_halfsize.add(amount);
            if (shape.box.m_halfsize.x < EPS)
                shape.box.m_halfsize.x = EPS;
            if (shape.box.m_halfsize.y < EPS)
                shape.box.m_halfsize.y = EPS;
            if (shape.box.m_halfsize.z < EPS)
                shape.box.m_halfsize.z = EPS;
        }
        break;
        case SBoneShape::stSphere:
            shape.sphere.R += _amount.x;
            if (shape.sphere.R < EPS)
                shape.sphere.R = EPS;
            break;
        case SBoneShape::stCylinder:
            shape.cylinder.m_height += _amount.z;
            if (shape.cylinder.m_height < EPS)
                shape.cylinder.m_height = EPS;
            shape.cylinder.m_radius += _amount.x;
            if (shape.cylinder.m_radius < EPS)
                shape.cylinder.m_radius = EPS;
            break;
    }
}

void CBone::BindRotate(const Fvector& _amount)
{
    rest_rotate.add(_amount);
}

void CBone::BindMove(const Fvector& _amount)
{
    rest_offset.add(_amount);
}

bool CBone::Pick(float& dist, const Fvector& S, const Fvector& D, const Fmatrix& parent)
{
    Fvector start, dir;
    Fmatrix M;
    M.mul_43(parent, _LTransform());
    M.invert();
    M.transform_tiny(start, S);
    M.transform_dir(dir, D);
    switch (shape.type)
    {
        case SBoneShape::stBox:
            return shape.box.intersect(start, dir, dist);
        case SBoneShape::stSphere:
            return shape.sphere.intersect(start, dir, dist);
        case SBoneShape::stCylinder:
            return shape.cylinder.intersect(start, dir, dist);
        default:
            Fsphere S;
            S.P.set(0, 0, 0);
            S.R = 0.025f;
            return S.intersect(start, dir, dist);
    }
}

void CBone::BoneMove(const Fvector& _amount)
{
    Fvector amount = _amount;
    switch (IK_data.type)
    {
        case jtSlider:
            amount.x = 0.f;
            amount.y = 0.f;
            rest_i_transform.transform(mot_offset);
            mot_offset.add(amount);
            clamp(mot_offset.z, rest_offset.z + IK_data.limits[0].limit.x, rest_offset.z + IK_data.limits[0].limit.y);
            rest_transform.transform(mot_offset);
            break;
    }
}

void CBone::ClampByLimits()
{
    Fmatrix mBind, mBindI, mLocal, mLocalBP;
    mBind.setXYZi(rest_rotate);
    mBindI.invert(mBind);

    mLocal.setXYZi(mot_rotate);
    mLocalBP.mul(mBindI, mLocal);
    Fvector mot;
    mLocalBP.getXYZi(mot);

    IK_data.clamp_by_limits(mot);

    mLocalBP.setXYZi(mot);
    mLocal.mul(mBind, mLocalBP);
    mLocal.getXYZi(mot_rotate);
}



void        CEditableObject::ResetBones()
{
    BoneVec& lst = m_Bones;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        (*b_it)->ResetData();
}

CBone* CEditableObject::PickBone(const Fvector& S, const Fvector& D, const Fmatrix& parent)
{
    BoneVec& lst  = m_Bones;
    float    dist = 10000.f;
    CBone*   sel  = 0;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
    {
        if ((*b_it)->Pick(dist, S, D, parent))
            sel = *b_it;
    }
    return sel;
}

void CEditableObject::SelectBones(bool bVal)
{
    BoneVec& lst = m_Bones;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        (*b_it)->Select(bVal);
}

void CEditableObject::SelectBone(CBone* b, bool bVal)
{
    if (b)
        b->Select(bVal);
}

int CEditableObject::GetSelectedBones(BoneVec& sel_bones)
{
    BoneVec& lst = m_Bones;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        if ((*b_it)->flags.is(CBone::flSelected))
            sel_bones.push_back(*b_it);
    return sel_bones.size();
}

void CEditableObject::ClampByLimits(bool bSelOnly)
{
    BoneVec& lst = m_Bones;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        if (!bSelOnly || (bSelOnly && (*b_it)->Selected()))
            (*b_it)->ClampByLimits();
}

void CEditableObject::OnBindTransformChange()
{
    CalculateBindPose();
    GotoBindPose();
}

void CEditableObject::AddBone(CBone* parent_bone)
{
    CBone*    B = xr_new<CBone>();

    string256 new_name;
    u32       i = 0;

    do
    {
        sprintf(new_name, "bone%.3d", i++);
    }
    while (FindBoneByName(new_name));

    B->EditorMaterials = &Materials;
    B->SetName(new_name);
    B->SetWMap("");
    B->SetRestParams(0.01f, Fvector().set(0, 0, 0), Fvector().set(0, 0, 0));

    B->ResetData();
    B->Reset();

    if (parent_bone)
    {
        B->SetParentName(parent_bone->Name().c_str());
    }
    else
    {
        int bid = GetRootBoneID();
        if (bid >= 0 && bid < BoneCount())
            GetBone(bid)->SetParentName(B->Name().c_str());
        B->SetParentName("");
    }

    if (!m_BoneParts.empty())
        m_BoneParts.front().bones.push_back(B->Name());
    m_Bones.push_back(B);
    PrepareBones();
    for (auto Motion : m_SMotions)
        Motion->SortBonesBySkeleton(m_Bones);
}

bool CEditableObject::DeleteBone(CBone* bone)
{
    auto It = std::find(m_Bones.begin(), m_Bones.end(), bone);
    if (It == m_Bones.end() || (!bone->Parent() && bone->children.size() != 1))
        return false;
    auto Part = BonePart(bone);
    if (Part != m_BoneParts.end())
    {
        Part->bones.erase(std::find(Part->bones.begin(), Part->bones.end(), bone->Name()));
        if (Part->bones.empty())
        {
            const auto PartId = Part - m_BoneParts.begin();
            for (auto Motion : m_SMotions)
            {
                auto& Id = Motion->m_BoneOrPart;
                if (Motion->m_Flags.test(esmFX) || Id == BI_NONE)
                    continue;
                if (Id == PartId)
                    Id = BI_NONE;
                else if (Id > PartId)
                    --Id;
            }
            m_BoneParts.erase(Part);
        }
    }
    for (auto Child : bone->children)
        Child->SetParentName(bone->Parent() ? *bone->Parent()->Name() : "");
    m_Bones.erase(It);
    for (auto Motion : m_SMotions)
    {
        auto& Tracks = Motion->BoneMotions();
        auto Track = std::find_if(Tracks.begin(), Tracks.end(), [bone](const st_BoneMotion& T) { return T.name == bone->Name(); });
        if (Track != Tracks.end())
        {
            for (int Channel = 0; Channel < ctMaxChannel; ++Channel)
                xr_delete(Track->envs[Channel]);
            Tracks.erase(Track);
        }
    }
    xr_delete(bone);
    if (!PrepareBones())
        return false;
    for (auto Motion : m_SMotions)
        Motion->SortBonesBySkeleton(m_Bones);
    return true;
}

BPIt CEditableObject::BonePart(CBone* B)
{
    BPIt it   = FirstBonePart();
    BPIt it_e = LastBonePart();
    for (; it != it_e; ++it)
    {
        RStringVec::iterator iit   = (*it).bones.begin();
        RStringVec::iterator iit_e = (*it).bones.end();
        for (; iit != iit_e; ++iit)
        {
            if (*iit == B->Name())
                return it;
        }
    }
    return it_e;
}

void CEditableObject::RenameBone(CBone* bone, LPCSTR new_name)
{
    auto Part = BonePart(bone);
    if (Part != m_BoneParts.end())
        *std::find(Part->bones.begin(), Part->bones.end(), bone->Name()) = new_name;
    for (BoneIt b_it = m_Bones.begin(); b_it != m_Bones.end(); ++b_it)
    {
        CBone* B = *b_it;
        if (B->ParentName() == bone->Name())
            B->SetParentName(new_name);
    }

    for (SMotionIt s_it = m_SMotions.begin(); s_it != m_SMotions.end(); ++s_it)
    {
        CSMotion* M = *s_it;
        for (BoneMotionIt bm_it = M->BoneMotions().begin(); bm_it != M->BoneMotions().end(); ++bm_it)
        {
            if (bm_it->name == bone->Name())
                bm_it->name = new_name;
        }
    }

    bone->SetName(new_name);
}
