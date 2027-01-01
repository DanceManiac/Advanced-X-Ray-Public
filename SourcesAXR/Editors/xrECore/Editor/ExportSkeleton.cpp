// Roman-n/HybridXRay e9e52c53, xrECore/Editor/ExportSkeleton
#include "ExportSkeleton.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

float g_EpsSkelPositionDelta = EPS;

u16             CSkeletonCollectorPacked::VPack(SSkelVert& V)
{
    u32 P = 0xffffffff;

    u32 ix, iy, iz;
    ix = iFloor(float(V.offs.x - m_VMmin.x) / m_VMscale.x * clpSMX);
    iy = iFloor(float(V.offs.y - m_VMmin.y) / m_VMscale.y * clpSMY);
    iz = iFloor(float(V.offs.z - m_VMmin.z) / m_VMscale.z * clpSMZ);
    R_ASSERT(ix <= clpSMX && iy <= clpSMY && iz <= clpSMZ);

    int similar_pos = -1;
    {
        U32Vec& vl = m_VM[ix][iy][iz];
        for (U32It it = vl.begin(); it != vl.end(); it++)
        {
            SSkelVert& src = m_Verts[*it];
            if (src.similar_pos(V))
            {
                if (src.similar(V))
                {
                    P = *it;
                    break;
                }
                similar_pos = *it;
            }
        }
    }

    if (0xffffffff == P)
    {
        if (similar_pos >= 0)
            V.offs.set(m_Verts[similar_pos].offs);
        P = m_Verts.size();
        m_Verts.push_back(V);

        m_VM[ix][iy][iz].push_back(P);

        u32 ixE, iyE, izE;
        ixE = iFloor(float(V.offs.x + m_VMeps.x - m_VMmin.x) / m_VMscale.x * clpSMX);
        iyE = iFloor(float(V.offs.y + m_VMeps.y - m_VMmin.y) / m_VMscale.y * clpSMY);
        izE = iFloor(float(V.offs.z + m_VMeps.z - m_VMmin.z) / m_VMscale.z * clpSMZ);

        R_ASSERT(ixE <= clpSMX && iyE <= clpSMY && izE <= clpSMZ);

        if (ixE != ix)
            m_VM[ixE][iy][iz].push_back(P);
        if (iyE != iy)
            m_VM[ix][iyE][iz].push_back(P);
        if (izE != iz)
            m_VM[ix][iy][izE].push_back(P);
        if ((ixE != ix) && (iyE != iy))
            m_VM[ixE][iyE][iz].push_back(P);
        if ((ixE != ix) && (izE != iz))
            m_VM[ixE][iy][izE].push_back(P);
        if ((iyE != iy) && (izE != iz))
            m_VM[ix][iyE][izE].push_back(P);
        if ((ixE != ix) && (iyE != iy) && (izE != iz))
            m_VM[ixE][iyE][izE].push_back(P);
    }
    VERIFY(P < u16(-1));
    return (u16)P;
}

CSkeletonCollectorPacked::CSkeletonCollectorPacked(const Fbox& _bb, int apx_vertices, int apx_faces)
{
    Fbox bb;
    bb.set(_bb);
    bb.grow(EPS_L);
    // Params
    m_VMscale.set(bb.max.x - bb.min.x + EPS, bb.max.y - bb.min.y + EPS, bb.max.z - bb.min.z + EPS);
    m_VMmin.set(bb.min).sub(EPS);
    m_VMeps.set(m_VMscale.x / clpSMX / 2, m_VMscale.y / clpSMY / 2, m_VMscale.z / clpSMZ / 2);
    m_VMeps.x     = (m_VMeps.x < EPS_L) ? m_VMeps.x : EPS_L;
    m_VMeps.y     = (m_VMeps.y < EPS_L) ? m_VMeps.y : EPS_L;
    m_VMeps.z     = (m_VMeps.z < EPS_L) ? m_VMeps.z : EPS_L;

    invalid_faces = 0;

    // Preallocate memory
    m_Verts.reserve(apx_vertices);
    m_Faces.reserve(apx_faces);

    int _size    = (clpSMX + 1) * (clpSMY + 1) * (clpSMZ + 1);
    int _average = (apx_vertices / _size) / 2;
    for (int ix = 0; ix < clpSMX + 1; ix++)
        for (int iy = 0; iy < clpSMY + 1; iy++)
            for (int iz = 0; iz < clpSMZ + 1; iz++)
                m_VM[ix][iy][iz].reserve(_average);
}
//----------------------------------------------------

CExportSkeletonCustom::SSplit::SSplit(const CSurface* surf, const Fbox& bb, u16 part, u16 SurfaceID): CSkeletonCollectorPacked(bb)
{
    //.	m_b2Link	= xrGameManager::GetGame() == EGame::SHOC;
    m_SkeletonLinkType = 1;
    m_Shader           = surf->Shader;
    m_Texture          = surf->Texture;
    m_PartID           = part;
    m_id               = SurfaceID;
    m_sort_id          = SurfaceID;
    m_bSoC             = xrGameManager::GetGame() == EGame::SHOC;
}

int CExportSkeletonCustom::FindSplit(shared_str shader, shared_str texture, u16 part_id, u16 surf_id)
{
    for (SplitIt it = m_Splits.begin(); it != m_Splits.end(); it++)
        if (it->m_Shader.equal(shader) && it->m_Texture.equal(texture) && (it->m_PartID == part_id) && (it->m_id == surf_id) && it->GetVertexBound())
            return it - m_Splits.begin();
    return -1;
}

void CExportSkeletonCustom::SSplit::Save(IWriter& F)
{
    // Header
    F.open_chunk(OGF_HEADER);
    ogf_header H;
    H.format_version = xrOGF_FormatVersion;
    H.type           = (m_SWR.size()) ? MT_SKELETON_GEOMDEF_PM : MT_SKELETON_GEOMDEF_ST;
    H.shader_id      = 0;
    H.bb.min         = m_Box.min;
    H.bb.max         = m_Box.max;
    m_Box.getsphere(H.bs.c, H.bs.r);
    F.w(&H, sizeof(H));
    F.close_chunk();

    // Texture
    F.open_chunk(OGF_TEXTURE);
    F.w_stringZ(m_Texture);
    F.w_stringZ(m_Shader);
    F.close_chunk();

    // Vertices
    F.open_chunk(OGF_VERTICES);
    if (m_bSoC)
        F.w_u32(m_SkeletonLinkType == 2 ? OGF_VERTEXFORMAT_FVF_2L : OGF_VERTEXFORMAT_FVF_1L);
    else
        F.w_u32(m_SkeletonLinkType);
    F.w_u32(m_Verts.size());

    if (!m_bSoC)
    {
        if (m_SkeletonLinkType == 1)
        {
            for (SkelVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); ++v_it)
            {
                SSkelVert& pV = *v_it;
                pV.sort_by_weight();
                F.w(&pV.offs, sizeof(Fvector));     // position (offset)
                F.w(&pV.norm, sizeof(Fvector));     // normal
                F.w(&pV.tang, sizeof(Fvector));     // T
                F.w(&pV.binorm, sizeof(Fvector));   // B
                F.w(&pV.uv, sizeof(Fvector2));      // tu,tv
                F.w_u32(pV.bones[0].id);
            }
        }
        else if (m_SkeletonLinkType == 2)
        {
            for (SkelVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); v_it++)
            {
                SSkelVert& pV = *v_it;
                pV.sort_by_weight();
                float _weight_b0 = 0.0f;

                // write vertex
                F.w_u16(pV.bones[0].id);

                if (pV.bones.size() == 2)
                {
                    F.w_u16(pV.bones[1].id);
                    _weight_b0 = pV.bones[1].w / (pV.bones[0].w + pV.bones[1].w);
                }
                else
                {
                    F.w_u16(pV.bones[0].id);
                    // Log("filling up foo-bone");
                    _weight_b0 = 1.0f;
                }

                F.w(&pV.offs, sizeof(Fvector));     // position (offset)
                F.w(&pV.norm, sizeof(Fvector));     // normal
                F.w(&pV.tang, sizeof(Fvector));     // T
                F.w(&pV.binorm, sizeof(Fvector));   // B
                F.w_float(_weight_b0);
                F.w(&pV.uv, sizeof(Fvector2));   // tu,tv
            }
        }
        else if (m_SkeletonLinkType == 3 || m_SkeletonLinkType == 4)
        {
            for (SkelVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); v_it++)
            {
                SSkelVert& pV = *v_it;
                pV.sort_by_weight();
                u32 i      = 0;

                u32 _bones = pV.bones.size();
                R_ASSERT(m_SkeletonLinkType >= pV.bones.size());
                for (i = 0; i < m_SkeletonLinkType; ++i)
                {
                    if (i < _bones)
                    {
                        F.w_u16(pV.bones[i].id);
                    }
                    else
                    {
                        F.w_u16(pV.bones[0].id);
                        // Log("filling up foo-bone");
                    }
                }

                // write vertex
                F.w(&pV.offs, sizeof(Fvector));     // position (offset)
                F.w(&pV.norm, sizeof(Fvector));     // normal
                F.w(&pV.tang, sizeof(Fvector));     // T
                F.w(&pV.binorm, sizeof(Fvector));   // B

                for (i = 0; i < m_SkeletonLinkType - 1; ++i)
                {
                    if (i < _bones)
                    {
                        F.w_float(pV.bones[i].w);
                    }
                    else
                    {
                        F.w_float(0.0f);
                    }
                }
                F.w(&pV.uv, sizeof(Fvector2));   // tu, tv
            }
        }
    }
    else
    {
        if (m_SkeletonLinkType == 2)
        {
            for (SkelVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); v_it++)
            {
                SSkelVert& pV = *v_it;
                pV.sort_by_weight();
                // write vertex
                F.w_u16(pV.bones[0].id);
                F.w_u16(pV.bones[1].id);
                F.w(&pV.offs, sizeof(Fvector));                               // position (offset)
                F.w(&pV.norm, sizeof(Fvector));                               // normal
                F.w(&pV.tang, sizeof(Fvector));                               // T
                F.w(&pV.binorm, sizeof(Fvector));                             // B
                F.w_float(pV.bones[1].w / (pV.bones[0].w + pV.bones[1].w));   // SV.w = wb[1].weight/(wb[0].weight+wb[1].weight);
                F.w(&pV.uv, sizeof(Fvector2));                                // tu,tv
            }
        }
        else
        {
            for (SkelVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); v_it++)
            {
                SSkelVert& pV = *v_it;
                pV.sort_by_weight();
                F.w(&pV.offs, sizeof(Fvector));     // position (offset)
                F.w(&pV.norm, sizeof(Fvector));     // normal
                F.w(&pV.tang, sizeof(Fvector));     // T
                F.w(&pV.binorm, sizeof(Fvector));   // B
                F.w(&pV.uv, sizeof(Fvector2));      // tu,tv
                F.w_u32(pV.bones[0].id);
            }
        }
    }

    F.close_chunk();

    // Faces
    F.open_chunk(OGF_INDICES);
    F.w_u32(m_Faces.size() * 3);
    F.w(&m_Faces.front(), m_Faces.size() * 3 * sizeof(WORD));
    F.close_chunk();

    // PMap
    if (m_SWR.size())
    {
        F.open_chunk(OGF_SWIDATA);
        F.w_u32(0);   // reserved space 16 bytes
        F.w_u32(0);
        F.w_u32(0);
        F.w_u32(0);
        F.w_u32(m_SWR.size());   // num collapses
        for (u32 swr_idx = 0; swr_idx < m_SWR.size(); swr_idx++)
            F.w(&m_SWR[swr_idx], sizeof(FSlideWindow));
        F.close_chunk();
    }
}
