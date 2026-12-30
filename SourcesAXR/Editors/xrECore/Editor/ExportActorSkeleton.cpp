// Roman-n/HybridXRay e9e52c53, ExportSkeleton.cpp, ExportObjectOGF.cpp and EditObject.cpp.
#include "EditObject.h"
#include "ExportSkeleton.h"
#include "../Engine/xrGameMaterialLibraryInterface.h"
#include "../../xrETools/PropSlimTools.h"
#include "../../../Layers/xrRender/xrStripify.h"

void CEditableObject::PrepareOGFDesc(ogf_desc& Desc) const
{
    Desc.source_file = GetName();
    string512 Name;
    Desc.build_name = strconcat(sizeof(Name), Name, "\\\\", Core.CompName, "\\", Core.UserName);
    Desc.build_time = time(nullptr);
    if (Extra.empty())
        return;
    IReader Data((void*)Extra.data(), u32(Extra.size()));
    if (Data.find_chunk(0x0922)) // EOBJ_CHUNK_DESC stores 32-bit times even on x64.
    {
        Data.r_stringZ(Desc.create_name);
        Desc.create_time = Data.r_s32();
        Data.r_stringZ(Desc.modif_name);
        Desc.modif_time = Data.r_s32();
    }
}

void CExportSkeletonCustom::SSplit::MakeProgressive()
{
    Msg("..Make progressive for '%s'", m_Texture.c_str());

    static_assert(sizeof(VIPM_SWR) == sizeof(FSlideWindow));
    VIPM* pVIPM = xr_new<VIPM>();
    pVIPM->VIPM_Init();

    for (SkelVertIt vert_it = m_Verts.begin(); vert_it != m_Verts.end(); vert_it++)
        pVIPM->VIPM_AppendVertex(vert_it->offs, vert_it->uv);
    for (SkelFaceIt f_it = m_Faces.begin(); f_it != m_Faces.end(); f_it++)
        pVIPM->VIPM_AppendFace(f_it->v[0], f_it->v[1], f_it->v[2]);

    VIPM_Result* R = pVIPM->VIPM_Convert(u32(-1), 1.f, 1);

    if (R)
    {
        // Permute vertices
        SkelVertVec temp_list = m_Verts;
        for (u32 i = 0; i < temp_list.size(); i++)
            m_Verts[R->permute_verts[i]] = temp_list[i];

        // Fill indices
        m_Faces.resize(R->indices.size() / 3);
        for (u32 f_idx = 0; f_idx < m_Faces.size(); f_idx++)
        {
            SSkelFace& F = m_Faces[f_idx];
            F.v[0]       = R->indices[f_idx * 3 + 0];
            F.v[1]       = R->indices[f_idx * 3 + 1];
            F.v[2]       = R->indices[f_idx * 3 + 2];
        }

        // Fill SWR
        m_SWR.resize(R->swr_records.size());
        for (u32 swr_idx = 0; swr_idx != m_SWR.size(); swr_idx++)
            CopyMemory(&m_SWR[swr_idx], &R->swr_records[swr_idx], sizeof(FSlideWindow));
    }
    else
    {
        Log("! ..Can't make progressive.");
    }

    Msg("..Progressive end for '%s'", m_Texture.c_str());
    // cleanup
    pVIPM->VIPM_Destroy();
    xr_delete(pVIPM);
}

void CExportSkeletonCustom::SSplit::MakeStripify()
{
    U16Vec Indices(m_Faces.size() * 3), Remap(m_Verts.size());
    static_assert(sizeof(SSkelFace) == 3 * sizeof(u16));
    CopyMemory(Indices.data(), m_Faces.data(), Indices.size() * sizeof(u16));
    xrStripify(Indices, Remap, 24, 0);
    CopyMemory(m_Faces.data(), Indices.data(), Indices.size() * sizeof(u16));
    SkelVertVec Original = m_Verts;
    for (size_t Index = 0; Index < Remap.size(); ++Index)
        m_Verts[Index] = Original[Remap[Index]];
}

IC void BuildGroups(CBone* B, U16Vec& tgt, u16 id, u16& last_id)
{
    if (B->IK_data.ik_flags.is(SJointIKData::flBreakable))
        id = ++last_id;
    tgt[B->SelfID] = id;
    for (BoneIt bone_it = B->children.begin(); bone_it != B->children.end(); bone_it++)
        BuildGroups(*bone_it, tgt, id, last_id);
}

static bool ExportBone(CBone& Bone, IWriter& F, float scale, BOOL adjust_mass)
{
    // check valid
    if (!Bone.shape.Valid())
    {
        Msg("! Bone '%s' has invalid shape.", *Bone.Name());
        return false;
    }
    if (!Bone.EditorMaterials || !Bone.game_mtl.size())
        return false;
    auto M = Bone.EditorMaterials->GetMaterialIt(*Bone.game_mtl);
    if (M == Bone.EditorMaterials->LastMaterial() || !(*M)->Flags.is(SDKMaterial::flDynamic))
    {
        Msg("! Bone '%s' has invalid dynamic material '%s'.", *Bone.Name(), *Bone.game_mtl);
        return false;
    }

    F.w_u32(OGF_IKDATA_VERSION);
    F.w_stringZ(Bone.game_mtl);

    SBoneShape scaled_shape = Bone.shape;
    scaled_shape.box.m_translate.mul(scale);
    scaled_shape.box.m_halfsize.mul(scale);
    scaled_shape.sphere.P.mul(scale);
    scaled_shape.sphere.R *= scale;
    scaled_shape.cylinder.m_center.mul(scale);
    scaled_shape.cylinder.m_height *= scale;
    scaled_shape.cylinder.m_radius *= scale;
    F.w(&scaled_shape, sizeof(SBoneShape));

    Bone.IK_data.Export(F);

    Fvector scaled_offset = Bone._RestOffset();
    scaled_offset.mul(scale);

    Fvector scaled_center_of_mass = Bone.center_of_mass;
    scaled_center_of_mass.mul(scale);

    float scaled_mass = Bone.mass * (scale * scale * scale);

    F.w_fvector3(Bone._RestRotate());
    F.w_fvector3(scaled_offset);
    F.w_float(adjust_mass ? scaled_mass : Bone.mass);
    F.w_fvector3(scaled_center_of_mass);
    return true;
}

bool CExportSkeleton::PrepareGeometry(u8 influence)
{
    // AXR CKinematics uses a 64-bit visibility mask.
    if (m_Source->Meshes().empty() || !m_Source->IsSkeleton() || !m_Source->IsDynamic() ||
        (influence != 2 && influence != 4) || m_Source->BoneCount() > 64 || m_Source->a_vScale <= EPS)
        return false;
    bool   bBreakable = false;
    U16Vec bone_brk_parts(m_Source->BoneCount());
    CBone* root = 0;
    for (BoneIt bone_it = m_Source->FirstBone(); bone_it != m_Source->LastBone(); bone_it++)
    {
        CBone* B = *bone_it;
        if (B->IK_data.ik_flags.is(SJointIKData::flBreakable))
            bBreakable = true;
        if (B->IsRoot())
            root = B;
    }
    if (bBreakable)
    {
        if (!root)
            return false;
        u16 last_id = 0;
        BuildGroups(root, bone_brk_parts, 0, last_id);
    }

    bool bRes = true;
    U16Vec tmp_bone_lst;
    for (auto& Mesh : m_Source->Meshes())
    {
        xr_vector<st_SVert> Vertices;
        if (!Mesh.GenerateSVertices(*m_Source, influence, Vertices))
            return false;
        u16 SurfaceIndex = 0;
        for (const auto& Entry : Mesh.SurfaceFaces())
        {
            if (Entry.second.empty())
                continue;
            const auto* surf = Mesh.GetSurfaceByFaceID(Entry.second.front(), *m_Source);
            if (!surf || !surf->Texture.size() || !surf->Shader.size() || ((surf->FVF >> 8) & 15) != 1)
                return false;
            const u16 SurfaceID = m_Source->m_objectFlags.is(CEditableObject::eoOptimizeSurf) ? 0 : SurfaceIndex++;
            for (int f_idx : Entry.second)
            {
                if (!bRes)
                    break;

                {
                    SSkelVert v[3];
                    tmp_bone_lst.clear();
                    u32 link_type = _max(Vertices[f_idx * 3 + 0].bones.size(), Vertices[f_idx * 3 + 1].bones.size());
                    link_type     = _max(link_type, Vertices[f_idx * 3 + 2].bones.size());
                    VERIFY(link_type > 0 && link_type <= (u32)influence);

                    if (influence == 2)
                        link_type = 1;

                    for (int k = 0; k < 3; k++)
                    {
                        st_SVert& sv = Vertices[f_idx * 3 + k];
                        VERIFY(sv.bones.size() > 0 && (u8)sv.bones.size() <= influence);

                        Fvector offs = sv.offs;
                        offs.mul(m_Source->a_vScale);

                        if ((influence == 2 ? (sv.bones.size() == 1) : (link_type == 1)))
                        {
                            st_SVert::bone b[2];
                            b[0].id = sv.bones[0].id;
                            b[1].id = sv.bones[0].id;
                            b[0].w  = 1.f;
                            b[1].w  = 0.f;
                            v[k].set(offs, sv.norm, sv.uv, 2, b);
                            tmp_bone_lst.push_back(sv.bones[0].id);
                        }
                        else if (influence == 2)
                        {
                            if (fsimilar(sv.bones[1].w, 0.f, EPS_L))
                            {
                                v[k].set(offs, sv.norm, sv.uv, (u8)sv.bones.size(), sv.bones.begin());
                                tmp_bone_lst.push_back(sv.bones[0].id);
                            }
                            else if (fsimilar(sv.bones[0].w, 0.f, EPS_L))
                            {
                                std::swap(sv.bones[0], sv.bones[1]);
                                v[k].set(offs, sv.norm, sv.uv, (u8)sv.bones.size(), sv.bones.begin());
                                tmp_bone_lst.push_back(sv.bones[1].id);
                            }
                            else
                            {
                                link_type = 2;
                                v[k].set(offs, sv.norm, sv.uv, (u8)sv.bones.size(), sv.bones.begin());
                                tmp_bone_lst.push_back(sv.bones[0].id);
                                tmp_bone_lst.push_back(sv.bones[1].id);
                            }
                        }
                        else
                        {
                            if (link_type == 2)
                            {
                                {
                                    v[k].set(offs, sv.norm, sv.uv, (u8)sv.bones.size(), sv.bones.begin());

                                    for (u32 i = 0; i < sv.bones.size(); ++i)
                                    {
                                        tmp_bone_lst.push_back(sv.bones[i].id);
                                    }
                                }
                            }
                            else if (link_type == 4 || link_type == 3)
                            {
                                v[k].set(offs, sv.norm, sv.uv, (u8)sv.bones.size(), sv.bones.begin());

                                for (u32 i = 0; i < sv.bones.size(); ++i)
                                    tmp_bone_lst.push_back(sv.bones[i].id);
                            }
                        }
                    }
                    u16 bone_brk_part = 0;
                    if (bBreakable)
                    {
                        std::sort(tmp_bone_lst.begin(), tmp_bone_lst.end());
                        U16It ne = std::unique(tmp_bone_lst.begin(), tmp_bone_lst.end());
                        tmp_bone_lst.erase(ne, tmp_bone_lst.end());
                        U16It tit     = tmp_bone_lst.begin();
                        bone_brk_part = bone_brk_parts[*tit];
                        tit++;

                        for (; tit != tmp_bone_lst.end(); tit++)
                        {
                            if (bone_brk_part != bone_brk_parts[*tit])
                            {
                                Msg("! Can't export object as breakable. Object have N-Link face(s).");
                                bRes = false;
                            }
                        }
                    }

                    int mtl_idx = FindSplit(surf->Shader, surf->Texture, bone_brk_part, SurfaceID);
                    if (mtl_idx < 0)
                    {
                        Fmatrix mScale;
                        mScale.scale(m_Source->a_vScale, m_Source->a_vScale, m_Source->a_vScale);

                        Fbox box;
                        box.xform(m_Source->GetBox(), mScale);

                        m_Splits.emplace_back(surf, box, bone_brk_part, SurfaceID);
                        mtl_idx                              = m_Splits.size() - 1;
                        m_Splits[mtl_idx].m_SkeletonLinkType = 0;
                    }

                    SSplit& cur_split = m_Splits[mtl_idx];

                    if (influence == 4)
                        cur_split.m_SkeletonLinkType = _max(link_type, cur_split.m_SkeletonLinkType);
                    else
                    {
                        cur_split.m_bSoC             = TRUE;
                        cur_split.m_SkeletonLinkType = _max(link_type, cur_split.m_SkeletonLinkType);
                    }

                    cur_split.m_UsedBones.insert(cur_split.m_UsedBones.end(), tmp_bone_lst.begin(), tmp_bone_lst.end());

                    cur_split.add_face(v[0], v[1], v[2], m_Source->m_objectFlags.is(CEditableObject::eoHQExportPlus));

                    if (surf->Flags.is(CSurface::sf2Sided))
                    {
                        v[0].norm.invert();
                        v[1].norm.invert();
                        v[2].norm.invert();
                        cur_split.add_face(v[0], v[2], v[1], m_Source->m_objectFlags.is(CEditableObject::eoHQExportPlus));
                    }
                }
            }
        }

    }
    if (!bRes)
        return false;
    m_Splits.erase(std::remove_if(m_Splits.begin(), m_Splits.end(),
        [](SSplit& Split) { return !Split.valid(); }), m_Splits.end());
    if (m_Splits.empty())
        return false;
    std::stable_sort(m_Splits.begin(), m_Splits.end(),
        [](const SSplit& A, const SSplit& B) { return A.m_sort_id > B.m_sort_id; });
    for (auto& Split : m_Splits)
    {
        std::sort(Split.m_UsedBones.begin(), Split.m_UsedBones.end());
        Split.m_UsedBones.erase(std::unique(Split.m_UsedBones.begin(), Split.m_UsedBones.end()), Split.m_UsedBones.end());
        if (!Split.CalculateTB())
            return false;
    }
    ComputeBounding();
    return true;
}

bool CExportSkeleton::ExportGeometry(IWriter& F, u8 infl)
{
    if (!PrepareGeometry(infl))
        return false;

    BoneVec& bones = m_Source->Bones();
    xr_vector<FvectorVec> bone_points(bones.size());
    for (auto& Split : m_Splits)
    {
        if (m_Source->m_objectFlags.is(CEditableObject::eoProgressive))
        {
            if (Split.getTS() >= 65535 || Split.getVS() >= 65535)
                return false;
            Split.MakeProgressive();
        }
        else if (m_Source->m_objectFlags.is(CEditableObject::eoStripify))
            Split.MakeStripify();
    }
    for (u32 it = 0; it < m_Splits.size(); ++it)
    {
        SkelVertVec& lst = m_Splits[it].getV_Verts();
        for (SkelVertIt sv_it = lst.begin(); sv_it != lst.end(); sv_it++)
        {
            bone_points[sv_it->bones[0].id].push_back(sv_it->offs);

            Fmatrix xform = bones[sv_it->bones[0].id]->_RTransform();
            xform.c.mul(m_Source->a_vScale);

            Fmatrix i_xform;
            i_xform.invert(xform);

            i_xform.transform_tiny(bone_points[sv_it->bones[0].id].back());
        }
    }

    // create OGF
    // Header
    ogf_header H;
    H.format_version = xrOGF_FormatVersion;
    H.type           = m_Source->IsAnimated() ? MT_SKELETON_ANIM : MT_SKELETON_RIGID;
    H.shader_id      = 0;
    H.bb.min         = m_Box.min;
    H.bb.max         = m_Box.max;
    m_Box.getsphere(H.bs.c, H.bs.r);
    F.w_chunk(OGF_HEADER, &H, sizeof(H));

    // Desc
    ogf_desc desc;
    m_Source->PrepareOGFDesc(desc);
    F.open_chunk(OGF_S_DESC);
    desc.Save(F);
    F.close_chunk();

    // OGF_CHILDREN
    F.open_chunk(OGF_CHILDREN);
    int chield = 0;
    for (auto split_it = m_Splits.begin(); split_it != m_Splits.end(); split_it++)
    {
        F.open_chunk(chield++);
        split_it->Save(F);
        F.close_chunk();
    }
    F.close_chunk();

    // BoneNames
    F.open_chunk(OGF_S_BONE_NAMES);
    F.w_u32(m_Source->BoneCount());
    int bone_idx = 0;
    for (BoneIt bone_it = m_Source->FirstBone(); bone_it != m_Source->LastBone(); bone_it++, bone_idx++)
    {
        F.w_stringZ((*bone_it)->Name());
        F.w_stringZ((*bone_it)->Parent() ? (*bone_it)->ParentName().c_str() : "");
        Fobb obb;
        if (bone_points[bone_idx].empty())
            obb.invalidate();
        else
            ComputePartOBB(obb, bone_points[bone_idx]);
        F.w(&obb, sizeof(Fobb));
    }
    F.close_chunk();

    bool bRes = true;

    F.open_chunk(OGF_S_IKDATA);
    Msg("..Export bones");
    for (auto bone_it = m_Source->FirstBone(); bone_it != m_Source->LastBone(); ++bone_it, ++bone_idx)
        if (!ExportBone(**bone_it, F, m_Source->a_vScale, m_Source->a_vAdjustMass))
            bRes = false;

    F.close_chunk();

    if (m_Source->GetClassScript().size())
    {
        F.open_chunk(OGF_S_USERDATA);
        F.w_stringZ(m_Source->GetClassScript());
        F.close_chunk();
    }

    if (m_Source->m_LODs.size() && bRes)
    {
        F.open_chunk(OGF_S_LODS);
        F.w_string(*m_Source->m_LODs);
        F.close_chunk();
    }
    return bRes;
}

bool CExportSkeleton::Export(IWriter& F, u8 infl)
{
    if (!ExportGeometry(F, infl))
        return false;
    if (m_Source->IsAnimated() && !m_Source->PrepareOMF(F))
        return false;
    return true;
}

bool CEditableObject::PrepareSVGeometry(IWriter& F, u8 infl)
{
    CExportSkeleton E(this);

    float           prev = g_EpsSkelPositionDelta;
    if (m_objectFlags.test(eoHQExport))
        g_EpsSkelPositionDelta = EPS;
    if (m_objectFlags.test(eoHQExportPlus))
        g_EpsSkelPositionDelta = EPS_S;

    bool res               = E.ExportGeometry(F, infl);

    g_EpsSkelPositionDelta = prev;

    return res;
}

bool CEditableObject::PrepareSkeletonOGF(IWriter& F, u8 infl)
{
    CExportSkeleton E(this);
    float           prev = g_EpsSkelPositionDelta;
    if (m_objectFlags.test(eoHQExport))
        g_EpsSkelPositionDelta = EPS;
    if (m_objectFlags.test(eoHQExportPlus))
        g_EpsSkelPositionDelta = EPS_S;

    bool res               = E.Export(F, infl);
    g_EpsSkelPositionDelta = prev;

    return res;
}
