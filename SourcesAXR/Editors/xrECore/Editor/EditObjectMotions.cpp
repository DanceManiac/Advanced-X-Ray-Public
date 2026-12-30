// Roman-n/HybridXRay e9e52c53, EditObjectMotions.cpp
#include "EditObject.h"

static void CalculateAnimBone(CBone* bone, CSMotion* motion, Fmatrix& parent)
{
    Flags8 flags;
    flags.zero();
    if (motion)
        flags = motion->GetMotionFlags(bone->SelfID);

    Fmatrix&       M = bone->_MTransform();
    Fmatrix&       L = bone->_LTransform();

    const Fvector& r = bone->_Rotate();
    if (!bone->callback_overwrite())
    {
        if (flags.is(st_BoneMotion::flWorldOrient))
        {
            M.setXYZi(r.x, r.y, r.z);
            M.c.set(bone->_Offset());
            L.mul(parent, M);
            L.i.set(M.i);
            L.j.set(M.j);
            L.k.set(M.k);

            Fmatrix LI;
            LI.invert(parent);
            M.mulA_43(LI);
        }
        else
        {
            M.setXYZi(r.x, r.y, r.z);
            M.c.set(bone->_Offset());
            L.mul(parent, M);
        }
    }
    if (bone->callback())
    {
        bone->callback()(bone);
        M.mul_43(Fmatrix().invert(parent), L);
        // bone->_Offset().set( M.c );
    }

    bone->_RenderTransform().mul_43(bone->_LTransform(), bone->_RITransform());
}
static void CalculateAnim(CBone* bone, CSMotion* motion, Fmatrix& parent)
{
    CalculateAnimBone(bone, motion, parent);
    // Calculate children
    for (BoneIt b_it = bone->children.begin(); b_it != bone->children.end(); b_it++)
        CalculateAnim(*b_it, motion, bone->_LTransform());
}

static void CalculateRest(CBone* bone, Fmatrix& parent)
{
    Fmatrix& R = bone->_RTransform();
    R.setXYZi(bone->_RestRotate());
    R.c.set(bone->_RestOffset());
    bone->_LRTransform() = R;
    R.mulA_43(parent);
    bone->_RITransform().invert(bone->_RTransform());

    // Calculate children
    for (BoneIt b_it = bone->children.begin(); b_it != bone->children.end(); b_it++)
        CalculateRest(*b_it, bone->_RTransform());
}

ICF bool pred_sort_B(CBone* A, CBone* B)
{
    return (xr_strcmp(A->Name().c_str(), B->Name().c_str()) < 0);
}
static void fill_bones_by_parent(BoneVec& bones, CBone* start)
{
    bones.push_back(start);
    for (BoneIt b_it = start->children.begin(); b_it != start->children.end(); b_it++)
        fill_bones_by_parent(bones, *b_it);
}

bool CEditableObject::PrepareBones()
{
    for (auto& Mesh : m_Meshes)
        Mesh.UnloadRenderBuffers();
    if (m_Bones.empty() || m_Bones.size() >= BI_NONE)
        return false;
    CBone* Root = nullptr;
    xr_map<xr_string, CBone*> Names;
    for (auto Bone : m_Bones)
    {
        Bone->children.clear();
        Bone->parent = nullptr;
        if (!Bone->Name().size() || !Names.emplace(*Bone->Name(), Bone).second)
            return false;
    }
    std::sort(m_Bones.begin(), m_Bones.end(), pred_sort_B);
    for (auto Bone : m_Bones)
    {
        if (Bone->ParentName().size())
        {
            auto Parent = Names.find(*Bone->ParentName());
            if (Parent == Names.end() || Parent->second == Bone)
                return false;
            Bone->parent = Parent->second;
            Bone->parent->children.push_back(Bone);
        }
        else
        {
            if (Root)
                return false;
            Root = Bone;
        }
    }
    if (!Root)
        return false;
    BoneVec Ordered;
    fill_bones_by_parent(Ordered, Root);
    if (Ordered.size() != m_Bones.size())
        return false;
    m_Bones.swap(Ordered);
    for (size_t Index = 0; Index < m_Bones.size(); ++Index)
    {
        m_Bones[Index]->SelfID = int(Index);
        m_Bones[Index]->Reset();
    }
    Fmatrix Identity;
    Identity.identity();
    CalculateRest(Root, Identity);
    CalculateAnim(Root, nullptr, Identity);
    return true;
}

bool CEditableObject::Evaluate(CSMotion& Motion, float Time)
{
    if (m_Bones.empty() || Motion.BoneMotions().size() != m_Bones.size())
        return false;
    for (size_t Index = 0; Index < m_Bones.size(); ++Index)
        if (Motion.BoneMotions()[Index].name != m_Bones[Index]->Name())
            return false;
    for (auto Bone : m_Bones)
    {
        Fvector Offset, Rotation;
        Motion._Evaluate(Bone->SelfID, Time, Offset, Rotation);
        Bone->_Update(Offset, Rotation);
    }
    Fmatrix Identity;
    Identity.identity();
    CalculateAnim(m_Bones.front(), &Motion, Identity);
    return true;
}

void CEditableObject::SetActiveSMotion(CSMotion* mot)
{
    m_ActiveSMotion = mot;
    if (m_ActiveSMotion)
        m_SMParam.Set(m_ActiveSMotion);
}

bool CEditableObject::RemoveSMotion(const char* name)
{
    SMotionVec& lst = m_SMotions;
    for (SMotionIt m = lst.begin(); m != lst.end(); m++)
        if ((stricmp((*m)->Name(), name) == 0))
        {
            if (m_ActiveSMotion == *m)
                SetActiveSMotion(0);
            xr_delete(*m);
            lst.erase(m);
            return true;
        }
    return false;
}

bool CEditableObject::AppendSMotion(LPCSTR fname, SMotionVec* inserted)
{
    if (!IsSkeleton() || !fname || !*fname)
        return false;

    bool bRes = true;
    Msg("# ..Append motion '%s'", fname);

    LPCSTR ext = strrchr(fname, '.');
    if (!ext || (stricmp(ext, ".skl") && stricmp(ext, ".skls")))
        return false;
    if (0 == stricmp(ext, ".skl"))
    {
        CSMotion* M = xr_new<CSMotion>();
        if (!M->LoadMotion(fname))
        {
            Msg("! ..Motion '%s' can't load. Append failed.", fname);
            xr_delete(M);
            bRes = false;
        }
        else
        {
            string256 name;
            _splitpath(fname, 0, 0, name, 0);
            if (CheckBoneCompliance(M))
            {
                M->SortBonesBySkeleton(m_Bones);
                string256 m_name;
                GenerateSMotionName(m_name, name, M);
                M->SetName(m_name);
                m_SMotions.push_back(M);
                if (inserted)
                    inserted->push_back(M);
                // optimize
                M->Optimize();
            }
            else
            {
                Msg("! Append failed.", fname);
                xr_delete(M);
                bRes = false;
            }
        }
    }
    else if (0 == stricmp(ext, ".skls"))
    {
        IReader* F = FS.r_open(fname);
        if (!F)
        {
            Msg("! Can't open file '%s'.", fname);
            bRes = false;
        }
        if (bRes)
        {
            // object motions
            int cnt = F->r_u32();
            for (int k = 0; k < cnt; k++)
            {
                CSMotion* M = xr_new<CSMotion>();
                if (!M->Load(*F))
                {
                    Msg("! Motion '%s' has different version. Load failed.", M->Name());
                    Msg("& ..Motion '%s' can't load. Append failed.", M->Name());
                    xr_delete(M);
                    bRes = false;
                    break;
                }
                if (!CheckBoneCompliance(M))
                {
                    xr_delete(M);
                    bRes = false;
                    Msg("! ..Append failed. '%s'", fname);
                    break;
                }
                if (bRes)
                {
                    M->SortBonesBySkeleton(m_Bones);
                    string256 m_name;
                    GenerateSMotionName(m_name, M->Name(), M);
                    M->SetName(m_name);
                    m_SMotions.push_back(M);
                    if (inserted)
                        inserted->push_back(M);
                    // optimize
                    M->Optimize();
                }
            }
        }
        if (F)
            FS.r_close(F);
    }
    return bRes;
}

void CEditableObject::ClearSMotions()
{
    SetActiveSMotion(0);
    for (SMotionIt m_it = m_SMotions.begin(); m_it != m_SMotions.end(); m_it++)
        xr_delete(*m_it);
    m_SMotions.clear();
}

bool CEditableObject::SaveSMotions(const char* fname)
{
    CMemoryWriter F;
    F.w_u32(m_SMotions.size());
    for (SMotionIt m_it = m_SMotions.begin(); m_it != m_SMotions.end(); m_it++)
        (*m_it)->Save(F);
    return F.save_to(fname);
}

bool CEditableObject::RenameSMotion(const char* old_name, const char* new_name)
{
    if (stricmp(old_name, new_name) == 0)
        return true;
    if (FindSMotionByName(new_name))
        return false;
    CSMotion* M = FindSMotionByName(old_name);
    if (!M || !new_name || !*new_name || xr_strlen(new_name) >= 256)
        return false;
    M->SetName(new_name);
    return true;
}

CSMotion* CEditableObject::FindSMotionByName(const char* name, const CSMotion* Ignore)
{
    if (name && name[0])
    {
        SMotionVec& lst = m_SMotions;
        for (SMotionIt m = lst.begin(); m != lst.end(); m++)
            if ((Ignore != (*m)) && (stricmp((*m)->Name(), name) == 0))
                return (*m);
    }
    return 0;
}

void CEditableObject::GenerateSMotionName(char* buffer, const char* start_name, const CSMotion* M)
{
    xr_strcpy(buffer, 256, start_name);
    int idx = 0;
    while (FindSMotionByName(buffer, M))
    {
        xr_sprintf(buffer, 256, "%.240s_%02d", start_name, idx);
        idx++;
    }
    strlwr(buffer);
}

BoneIt CEditableObject::FindBoneByNameIt(const char* name)
{
    return std::find_if(m_Bones.begin(), m_Bones.end(), [name](CBone* Bone) { return name && !stricmp(*Bone->Name(), name); });
}

int CEditableObject::FindBoneByNameIdx(LPCSTR name)
{
    BoneIt b_it = FindBoneByNameIt(name);
    return (b_it == m_Bones.end()) ? -1 : b_it - m_Bones.begin();
}

CBone* CEditableObject::FindBoneByName(const char* name)
{
    BoneIt b_it = FindBoneByNameIt(name);
    return (b_it == m_Bones.end()) ? 0 : *b_it;
}

int CEditableObject::GetRootBoneID()
{
    for (BoneIt b_it = m_Bones.begin(); b_it != m_Bones.end(); b_it++)
        if ((*b_it)->IsRoot())
            return b_it - m_Bones.begin();
    return -1;
}

int CEditableObject::PartIDByName(LPCSTR name)
{
    for (BPIt it = m_BoneParts.begin(); it != m_BoneParts.end(); it++)
        if (it->alias == name)
            return it - m_BoneParts.begin();
    return -1;
}

shared_str CEditableObject::BoneNameByID(int id)
{
    VERIFY((id >= 0) && (id < (int)m_Bones.size()));
    return m_Bones[id]->Name();
}

u16 CEditableObject::GetBoneIndexByWMap(const char* wm_name) const
{
    auto bone = std::find_if(m_Bones.begin(), m_Bones.end(), [wm_name](CBone* Bone) { return wm_name && Bone->WMap().size() && !stricmp(*Bone->WMap(), wm_name); });
    return (bone == m_Bones.end()) ? BI_NONE : (u16)(bone - m_Bones.begin());
}

void CEditableObject::GetBoneWorldTransform(u32 bone_idx, float t, CSMotion* motion, Fmatrix& matrix)
{
    VERIFY(bone_idx < m_Bones.size());
    int idx = bone_idx;
    matrix.identity();
    IntVec lst;
    do
    {
        lst.push_back(idx);
    }
    while ((idx = m_Bones[idx]->Parent() ? m_Bones[idx]->Parent()->SelfID : -1) > -1);
    for (int i = lst.size() - 1; i >= 0; i--)
    {
        idx           = lst[i];
        Flags8  flags = motion->GetMotionFlags(idx);
        Fvector T, R;
        Fmatrix rot, mat;
        motion->_Evaluate(idx, t, T, R);
        if (flags.is(st_BoneMotion::flWorldOrient))
        {
            rot.setXYZi(R.x, R.y, R.z);
            mat.identity();
            mat.c.set(T);
            mat.mulA_43(matrix);
            mat.i.set(rot.i);
            mat.j.set(rot.j);
            mat.k.set(rot.k);
        }
        else
        {
            mat.setXYZi(R.x, R.y, R.z);
            mat.c.set(T);
            mat.mulA_43(matrix);
        }
        matrix.set(mat);
    }
}

CSMotion* CEditableObject::ResetSAnimation(bool bGotoBindPose)
{
    CSMotion* M = m_ActiveSMotion;
    SetActiveSMotion(0);
    if (bGotoBindPose)
        GotoBindPose();
    return M;
}

void CEditableObject::GotoBindPose()
{
    BoneVec& lst = m_Bones;
    for (BoneIt b_it = lst.begin(); b_it != lst.end(); b_it++)
        (*b_it)->Reset();
    Fmatrix Identity;
    Identity.identity();
    if (!m_Bones.empty())
        CalculateAnim(m_Bones.front(), nullptr, Identity);
}

bool CEditableObject::CheckBoneCompliance(CSMotion* Motion)
{
    if (!Motion || !IsSkeleton())
        return false;
    xr_set<shared_str> Seen;
    for (const auto& Track : Motion->BoneMotions())
        if (!Track.name.size() || !FindBoneByName(*Track.name) || !Seen.insert(Track.name).second)
            return false;
    // AXR SortBonesBySkeleton inserts missing tracks in the bind pose.
    return true;
}

void CEditableObject::CalculateAnimation(CSMotion* motion)
{
    Fmatrix Identity;
    Identity.identity();
    if (!m_Bones.empty())
        CalculateAnim(m_Bones.front(), motion, Identity);
}
float CEditableObject::GetBonesBottom()
{
    float bottom = FLT_MAX;
    VERIFY(!m_Bones.empty());
    for (BoneIt b_it = m_Bones.begin() + 1; b_it != m_Bones.end(); b_it++)
        if (!(*b_it)->IsRoot() && (*b_it)->_LTransform().c.y < bottom)
            bottom = (*b_it)->_LTransform().c.y;
    return bottom;
}

static void SetBoneTransform(CBone& bone, const Fmatrix& T, const Fmatrix& parent)
{
    bone._LTransform() = T;
    Fmatrix LI;
    LI.invert(parent);
    bone._MTransform().mul_43(LI, T);
    bone._RenderTransform().mul_43(bone._LTransform(), bone._RITransform());
}
bool CEditableObject::AnimateRootObject(CSMotion* motion)
{
    VERIFY(motion);
    if (!motion->m_Flags.test(esmRootMover))
        return false;
    CBone& root_bone = *m_Bones[GetRootBoneID()];
    if (root_bone.children.size() != 1)
        return false;
    return true;
}
void CEditableObject::GetAnchorForRootObjectAnimation(Fmatrix& anchor)
{
    CBone& root_bone = *m_Bones[GetRootBoneID()];
    VERIFY(root_bone.children.size() == 1);
    CBone& anchor_bone = *root_bone.children[0];
    anchor             = anchor_bone._LTransform();
    anchor.invert();
}
static void AlineYtoGlobalFrame(Fmatrix& in_out_m)
{
    Fmatrix& m = in_out_m;

    m.i.y      = 0;
    m.k.y      = 0;

    m.j.x      = 0;
    m.j.y      = 1;
    m.j.z      = 0;

    float smi  = m.i.x * m.i.x + m.i.z * m.i.z;
    float smk  = m.k.x * m.k.x + m.k.z * m.k.z;
    bool  bi   = smi > EPS_S;
    bool  bk   = smk > EPS_S;
    if (smk > smi && bk)
    {
        m.k.mul(1.f / _sqrt(smk));
        m.i.crossproduct(m.j, m.k);
    }
    else if (bi)
    {
        m.i.mul(1.f / _sqrt(smi));
        m.k.crossproduct(m.i, m.j);
    }
    else   // if( !bi && !bk )
    {
        // unreal indeed
        m = Fidentity;
    }

    //    if		 ( bi && bk )
    //   {
    //		m.i.mul( 1.f/_sqrt( smi ) );
    //       m.k.mul( 1.f/_sqrt( smk ) );
    //   }

}
void CEditableObject::CalculateRootObjectAnimation(const Fmatrix& anchor)
{
    float  bottom    = GetBonesBottom();
    CBone& root_bone = *m_Bones[GetRootBoneID()];
    VERIFY(root_bone.children.size() == 1);
    CBone&        anchor_bone    = *root_bone.children[0];
    const Fmatrix gl_anchor      = Fmatrix().mul_43(anchor_bone._LTransform(), anchor);

    Fmatrix       root_transform = gl_anchor;   // gl_anchor;
    AlineYtoGlobalFrame(root_transform);

    root_transform.c   = gl_anchor.c;
    root_transform.c.y = bottom;
    SetBoneTransform(root_bone, root_transform, Fmatrix().identity());

    SetBoneTransform(anchor_bone, anchor_bone._LTransform(), root_transform);

    //  for (BoneIt b_it=root_bone .children.begin(); b_it!=root_bone .children.end(); b_it++)
    //  	SetBoneTransform(   *(*b_it), (*(*b_it))._LTransform(), root_transform );
}
void CEditableObject::CalculateBindPose()
{
    Fmatrix Identity;
    Identity.identity();
    if (!m_Bones.empty())
        CalculateRest(m_Bones.front(), Identity);
}

bool CEditableObject::VerifyBoneParts()
{
    if (m_BoneParts.size() > 4)
        return false;
    xr_set<shared_str> Names;
    xr_set<shared_str> Parts;
    for (const auto& Part : m_BoneParts)
    {
        if (!Part.alias.size() || !Parts.insert(Part.alias).second || Part.bones.empty())
            return false;
        for (const auto& Name : Part.bones)
            if (!Name.size() || !FindBoneByName(*Name) || !Names.insert(Name).second)
                return false;
    }
    return Names.size() == m_Bones.size();
}

void CEditableObject::OptimizeSMotions()
{
    for (auto Motion : m_SMotions)
        Motion->Optimize();
}
