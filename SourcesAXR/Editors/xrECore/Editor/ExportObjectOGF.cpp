// Roman-n/HybridXRay e9e52c53, xrECore/Editor/ExportObjectOGF
#include "ExportObjectOGF.h"
#include "../../../Include/xrLevelVertex.h"
#include "../../../Layers/xrRender/xrStripify.h"

CObjectOGFCollectorPacked::CObjectOGFCollectorPacked(const Fbox& bb, int apx_vertices, int apx_faces)
{
    // Params
    m_VMscale.set(bb.max.x - bb.min.x + EPS, bb.max.y - bb.min.y + EPS, bb.max.z - bb.min.z + EPS);
    m_VMmin.set(bb.min).sub(EPS);
    m_VMeps.set(m_VMscale.x / clpOGFMX / 2, m_VMscale.y / clpOGFMY / 2, m_VMscale.z / clpOGFMZ / 2);
    m_VMeps.x = (m_VMeps.x < EPS_L) ? m_VMeps.x : EPS_L;
    m_VMeps.y = (m_VMeps.y < EPS_L) ? m_VMeps.y : EPS_L;
    m_VMeps.z = (m_VMeps.z < EPS_L) ? m_VMeps.z : EPS_L;

    // Preallocate memory
    m_Verts.reserve(apx_vertices);
    m_Faces.reserve(apx_faces);

    int _size    = (clpOGFMX + 1) * (clpOGFMY + 1) * (clpOGFMZ + 1);
    int _average = (apx_vertices / _size) / 2;
    for (int ix = 0; ix < clpOGFMX + 1; ++ix)
        for (int iy = 0; iy < clpOGFMY + 1; ++iy)
            for (int iz = 0; iz < clpOGFMZ + 1; ++iz)
                m_VM[ix][iy][iz].reserve(_average);
}

u16 CObjectOGFCollectorPacked::VPack(SOGFVert& V)
{
    u32 P = 0xffffffff;

    u32 ix, iy, iz;
    ix = iFloor(float(V.P.x - m_VMmin.x) / m_VMscale.x * clpOGFMX);
    iy = iFloor(float(V.P.y - m_VMmin.y) / m_VMscale.y * clpOGFMY);
    iz = iFloor(float(V.P.z - m_VMmin.z) / m_VMscale.z * clpOGFMZ);
    R_ASSERT(ix <= clpOGFMX && iy <= clpOGFMY && iz <= clpOGFMZ);

    int similar_pos = -1;
    {
        U32Vec& vl = m_VM[ix][iy][iz];
        for (U32It it = vl.begin(); it != vl.end(); it++)
        {
            SOGFVert& src = m_Verts[*it];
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
            V.P.set(m_Verts[similar_pos].P);
        P = m_Verts.size();
        if (P >= 0xFFFF)
            return 0xffff;
        m_Verts.push_back(V);

        m_VM[ix][iy][iz].push_back(P);

        u32 ixE, iyE, izE;
        ixE = iFloor(float(V.P.x + m_VMeps.x - m_VMmin.x) / m_VMscale.x * clpOGFMX);
        iyE = iFloor(float(V.P.y + m_VMeps.y - m_VMmin.y) / m_VMscale.y * clpOGFMY);
        izE = iFloor(float(V.P.z + m_VMeps.z - m_VMmin.z) / m_VMscale.z * clpOGFMZ);

        R_ASSERT(ixE <= clpOGFMX && iyE <= clpOGFMY && izE <= clpOGFMZ);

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

void CObjectOGFCollectorPacked::ComputeBounding()
{
    m_Box.invalidate();
    for (OGFVertIt v_it = m_Verts.begin(); v_it != m_Verts.end(); ++v_it)
        m_Box.modify(v_it->P);
}

CExportObjectOGF::SSplit::SSplit(const CSurface* surf, const Fbox& bb, u16 SurfaceID)
{
    apx_box       = bb;
    m_Surf        = surf;
    m_CurrentPart = NULL;
    m_id          = SurfaceID;
    m_Shader      = surf->Shader;
    m_Texture     = surf->Texture;
    m_sort_id     = SurfaceID;
}

CExportObjectOGF::SSplit::~SSplit()
{
    for (COGFCPIt it = m_Parts.begin(); it != m_Parts.end(); ++it)
        xr_delete(*it);
}

void CExportObjectOGF::SSplit::AppendPart(int apx_vertices, int apx_faces)
{
    m_Parts.push_back(xr_new<CObjectOGFCollectorPacked>(apx_box, apx_vertices, apx_faces));
    m_CurrentPart = m_Parts.back();
}

void CExportObjectOGF::SSplit::SavePart(IWriter& F, CObjectOGFCollectorPacked* part)
{
    // Header
    F.open_chunk(OGF_HEADER);
    ogf_header H;
    H.format_version = xrOGF_FormatVersion;
    H.type           = (part->m_SWR.size()) ? MT_PROGRESSIVE : MT_NORMAL;
    H.shader_id      = 0;
    H.bb.min         = part->m_Box.min;
    H.bb.max         = part->m_Box.max;
    part->m_Box.getsphere(H.bs.c, H.bs.r);
    F.w(&H, sizeof(H));
    F.close_chunk();

    // Texture
    F.open_chunk(OGF_TEXTURE);
    F.w_stringZ(m_Texture);
    F.w_stringZ(m_Shader);
    F.close_chunk();

    // Vertices
    const u32 dwFVF = 0x112; // OGF position, normal, one UV set.
    F.open_chunk(OGF_VERTICES);
    F.w_u32(LevelVertices ? SDKLevelVertexFormat : dwFVF);
    F.w_u32(part->m_Verts.size());
    for (OGFVertIt v_it = part->m_Verts.begin(); v_it != part->m_Verts.end(); ++v_it)
    {
        SOGFVert const& pV = *v_it;
        F.w(&(pV.P), sizeof(float) * 3);   // position (offset)
        if (LevelVertices)
        {
            const auto U = PackLevelTexcoord(pV.UV.x), V = PackLevelTexcoord(pV.UV.y);
            F.w_u32(PackLevelDirection(pV.N, 255));
            F.w_u32(PackLevelDirection(pV.T, U.second));
            F.w_u32(PackLevelDirection(pV.B, V.second));
            F.w_u32(0xffffffff);
            F.w_s16(U.first);
            F.w_s16(V.first);
            continue;
        }
        F.w(&(pV.N), sizeof(float) * 3);   // normal
        F.w_float(pV.UV.x);
        F.w_float(pV.UV.y);   // tu,tv
    }
    F.close_chunk();

    // Faces
    F.open_chunk(OGF_INDICES);
    F.w_u32(part->m_Faces.size() * 3);
    F.w(&part->m_Faces.front(), part->m_Faces.size() * 3 * sizeof(u16));
    F.close_chunk();

    // PMap
    if (part->m_SWR.size())
    {
        F.open_chunk(OGF_SWIDATA);
        F.w_u32(0);   // reserved space 16 bytes
        F.w_u32(0);
        F.w_u32(0);
        F.w_u32(0);
        F.w_u32(part->m_SWR.size());   // num collapses
        for (u32 swr_idx = 0; swr_idx < part->m_SWR.size(); ++swr_idx)
            F.w(&part->m_SWR[swr_idx], sizeof(VIPM_SWR));

        F.close_chunk();
    }
}

void CExportObjectOGF::SSplit::Save(IWriter& F, int& chunk_id)
{
    for (COGFCPIt it = m_Parts.begin(); it != m_Parts.end(); ++it)
    {
        CObjectOGFCollectorPacked* part = *it;
        F.open_chunk(chunk_id);
        SavePart(F, part);
        F.close_chunk();
        ++chunk_id;
    }
}

void CObjectOGFCollectorPacked::MakeProgressive()
{
    Msg("..Make progressive");

    VIPM* pVIPM = xr_new<VIPM>();
    pVIPM->VIPM_Init();

    for (OGFVertIt vert_it = m_Verts.begin(); vert_it != m_Verts.end(); ++vert_it)
        pVIPM->VIPM_AppendVertex(vert_it->P, vert_it->UV);

    for (OGFFaceIt f_it = m_Faces.begin(); f_it != m_Faces.end(); ++f_it)
        pVIPM->VIPM_AppendFace(f_it->v[0], f_it->v[1], f_it->v[2]);

    VIPM_Result* R = pVIPM->VIPM_Convert(u32(-1), 1.f, 1);

    if (R)
    {
        // Permute vertices
        OGFVertVec const temp_list = m_Verts;
        for (u32 i = 0; i < temp_list.size(); ++i)
            m_Verts[R->permute_verts[i]] = temp_list[i];

        // Fill indices
        m_Faces.resize(R->indices.size() / 3);
        for (u32 f_idx = 0; f_idx < m_Faces.size(); ++f_idx)
        {
            SOGFFace& F = m_Faces[f_idx];
            F.v[0]      = R->indices[f_idx * 3 + 0];
            F.v[1]      = R->indices[f_idx * 3 + 1];
            F.v[2]      = R->indices[f_idx * 3 + 2];
        }

        // Fill SWR
        m_SWR.resize(R->swr_records.size());
        for (u32 swr_idx = 0; swr_idx != m_SWR.size(); ++swr_idx)
            m_SWR[swr_idx] = R->swr_records[swr_idx];
    }
    else
    {
        Log("! ..Can't make progressive.");
    }

    // cleanup
    pVIPM->VIPM_Destroy();
    xr_delete(pVIPM);

    Msg("..Progressive end");
}

void CObjectOGFCollectorPacked::MakeStripify()
{
    U16Vec Indices(m_Faces.size() * 3), Remap(m_Verts.size());
    static_assert(sizeof(SOGFFace) == 3 * sizeof(u16));
    CopyMemory(Indices.data(), m_Faces.data(), Indices.size() * sizeof(u16));
    xrStripify(Indices, Remap, 24, 0);
    CopyMemory(m_Faces.data(), Indices.data(), Indices.size() * sizeof(u16));
    OGFVertVec Original = m_Verts;
    for (size_t Index = 0; Index < Remap.size(); ++Index)
        m_Verts[Index] = Original[Remap[Index]];
}

void CObjectOGFCollectorPacked::OptimizeTextureCoordinates()
{
    // Optimize texture coordinates
    // 1. Calc bounds
    Fvector2 Tdelta;
    Fvector2 Tmin, Tmax;
    Tmin.set(flt_max, flt_max);
    Tmax.set(flt_min, flt_min);
    const u32 v_cnt = m_Verts.size();
    {
        for (u32 v_idx = 0; v_idx != v_cnt; v_idx++)
        {
            SOGFVert const& iV = m_Verts[v_idx];
            Tmin.min(iV.UV);
            Tmax.max(iV.UV);
        }
    }
    Tdelta.x = floorf((Tmax.x - Tmin.x) / 2 + Tmin.x);
    Tdelta.y = floorf((Tmax.y - Tmin.y) / 2 + Tmin.y);

    Fvector2 Tsize;
    Tsize.sub(Tmax, Tmin);
    {
        // 2. Recalc UV mapping
        for (u32 v_idx = 0; v_idx != v_cnt; ++v_idx)
        {
            SOGFVert& iV = m_Verts[v_idx];
            iV.UV.sub(Tdelta);
        }
    }
}

void CExportObjectOGF::SSplit::MakeProgressive()
{
    for (COGFCPIt it = m_Parts.begin(); it != m_Parts.end(); ++it)
        (*it)->MakeProgressive();
}

void CExportObjectOGF::SSplit::MakeStripify()
{
    for (COGFCPIt it = m_Parts.begin(); it != m_Parts.end(); ++it)
        (*it)->MakeStripify();
}

CExportObjectOGF::CExportObjectOGF(CEditableObject* object, const xr_vector<CSurface>* Surfaces, bool GameLayout)
    : m_Source(object), Overrides(Surfaces), LevelVertices(GameLayout)
{
}

CExportObjectOGF::~CExportObjectOGF()
{
    for (SplitIt it = m_Splits.begin(); it != m_Splits.end(); ++it)
        xr_delete(*it);
}

CExportObjectOGF::SSplit* CExportObjectOGF::FindSplit(const CSurface* surf, u16 surf_id)
{
    for (SplitIt it = m_Splits.begin(); it != m_Splits.end(); ++it)
        if ((*it)->m_Surf == surf && ((*it)->m_id == surf_id) && (*it)->GetVertexBound())
            return *it;

    return 0;
}

bool CExportObjectOGF::PrepareMESH(CEditableMesh* MESH)
{
    xr_vector<Fvector> Normals;
    MESH->GenerateVNormals(*m_Source, Normals);
    u16 SurfaceIndex = 0;
    for (const auto& Entry : MESH->SurfaceFaces())
    {
        const auto& Faces = Entry.second;
        if (Faces.empty())
            continue;
        const auto* Surface = MESH->GetSurfaceByFaceID(Faces.front(), *m_Source);
        if (Surface && Overrides)
        {
            const size_t Index = size_t(Surface - m_Source->Surfaces().data());
            if (Index >= Overrides->size())
                return false;
            Surface = &(*Overrides)[Index];
        }
        if (!Surface || !Surface->Texture.size() || !Surface->Shader.size())
            return false;
        const u16 ID = m_Source->m_objectFlags.is(CEditableObject::eoOptimizeSurf) ? 0 : SurfaceIndex++;
        auto* Split = FindSplit(Surface, ID);
        if (!Split)
        {
            Fmatrix Scale;
            Scale.scale(m_Source->a_vScale, m_Source->a_vScale, m_Source->a_vScale);
            Fbox Box;
            Box.xform(m_Source->GetBox(), Scale);
            Split = xr_new<SSplit>(Surface, Box, ID);
            Split->LevelVertices = LevelVertices;
            m_Splits.push_back(Split);
        }
        const bool TwoSided = Surface->Flags.is(CSurface::sf2Sided);
        const bool HQ = m_Source->m_objectFlags.is(CEditableObject::eoHQExportPlus);
        u32 Remaining = u32(Faces.size()) * (TwoSided ? 2 : 1);
        auto Add = [&](SOGFVert& A, SOGFVert& B, SOGFVert& C)
        {
            if (!Split->m_CurrentPart || !Split->m_CurrentPart->add_face(A, B, C, HQ))
            {
                const u32 Count = _min(Remaining, 65534u);
                Split->AppendPart(Count, Count);
                if (!Split->m_CurrentPart->add_face(A, B, C, HQ))
                    return false;
            }
            --Remaining;
            return true;
        };
        for (int Index : Faces)
        {
            const auto& Face = MESH->Faces()[Index];
            SOGFVert V[3];
            for (int K = 0; K < 3; ++K)
            {
                const auto& Vertex = Face.pv[K];
                const Fvector2* UV = nullptr;
                for (const auto& Ref : MESH->References()[Vertex.vmref])
                {
                    const auto& Map = MESH->Maps()[Ref.vmap_index];
                    if (Map.type == vmtUV)
                    {
                        UV = &Map.getUV(Ref.index);
                        break;
                    }
                }
                if (!UV)
                    return false;
                Fvector Offset = MESH->Vertices()[Vertex.pindex];
                Offset.mul(m_Source->a_vScale);
                V[K].set(Offset, Normals[Index * 3 + K], *UV);
            }
            if (!Add(V[0], V[1], V[2]))
                return false;
            if (TwoSided)
            {
                for (auto& Vertex : V)
                    Vertex.N.invert();
                if (!Add(V[2], V[1], V[0]))
                    return false;
            }
        }
    }
    return true;
}

bool CExportObjectOGF::Prepare(bool gen_tb, CEditableMesh* mesh)
{
    if (m_Source->a_vScale <= EPS)
        return false;
    if (mesh)
    {
        if (!PrepareMESH(mesh))
            return false;
    }
    else
        for (auto& Item : m_Source->Meshes())
            if (!PrepareMESH(&Item))
                return false;
    if (m_Splits.empty())
        return false;
    std::stable_sort(m_Splits.begin(), m_Splits.end(),
        [](SSplit* A, SSplit* B) { return A->m_sort_id > B->m_sort_id; });
    for (auto* Split : m_Splits)
    {
        for (auto* Part : Split->m_Parts)
            if (Part->m_Faces.empty() || (gen_tb && !Part->CalculateTB()))
                return false;
        if (gen_tb && m_Source->m_objectFlags.is(CEditableObject::eoProgressive))
            Split->MakeProgressive();
        else if (gen_tb && m_Source->m_objectFlags.is(CEditableObject::eoStripify))
            Split->MakeStripify();
    }
    ComputeBounding();
    return true;
}

bool CExportObjectOGF::Export(IWriter& F, bool gen_tb, CEditableMesh* mesh)
{
    if (!Prepare(gen_tb, mesh))
        return false;

    // Saving geometry...
    if ((m_Splits.size() == 1) && (m_Splits[0]->m_Parts.size() == 1))
    {
        // export as single mesh
        Msg("# ..Save as single");
        m_Splits[0]->SavePart(F, m_Splits[0]->m_Parts[0]);
    }
    else
    {
        // export as hierrarhy mesh
        // Header
        ogf_header H;
        H.format_version = xrOGF_FormatVersion;
        H.type           = MT_HIERRARHY;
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
        int chunk = 0;
        for (SplitIt split_it = m_Splits.begin(); split_it != m_Splits.end(); ++split_it)
            (*split_it)->Save(F, chunk);

        F.close_chunk();
    }
    SplitIt split_it;
    F.open_chunk(OGF_COLLISION_VERTICES);
    for (split_it = m_Splits.begin(); split_it != m_Splits.end(); ++split_it)
    {
        SSplit*  split = *split_it;
        COGFCPIt it    = split->m_Parts.begin();
        for (; it != split->m_Parts.end(); ++it)
        {
            CObjectOGFCollectorPacked* part  = *it;
            // vertices
            OGFVertVec&                VERTS = part->getV_Verts();
            OGFVertIt                  v_it  = VERTS.begin();
            for (; v_it != VERTS.end(); ++v_it)
            {
                SOGFVert& V = *v_it;
                F.w(&V.P, sizeof(V.P));
            }
        }   // parts
    }       // splits
    F.close_chunk();

    F.open_chunk(OGF_COLLISION_INDICES);
    u32 v_offs = 0;
    for (split_it = m_Splits.begin(); split_it != m_Splits.end(); ++split_it)
    {
        SSplit*  split = *split_it;
        COGFCPIt it    = split->m_Parts.begin();

        for (; it != split->m_Parts.end(); ++it)
        {
            CObjectOGFCollectorPacked* part  = *it;
            OGFFaceVec&                FACES = part->getV_Faces();
            OGFFaceIt                  f_it  = FACES.begin();
            for (; f_it != FACES.end(); ++f_it)
            {
                SOGFFace& Face = *f_it;
                F.w_u32(v_offs + Face.v[0]);
                F.w_u32(v_offs + Face.v[1]);
                F.w_u32(v_offs + Face.v[2]);
            }
            v_offs += part->getV_Verts().size();
        }   // parts
    }       // splits
    F.close_chunk();

    return true;
}

bool CExportObjectOGF::ExportAsWavefrontOBJ(IWriter& F, LPCSTR fn)
{
    if (!Prepare(false, NULL))
        return false;
    Msg("..Prepare OBJ");

    string_path tmp, tex_path, tex_name;
    string_path name, ext;
    _splitpath(fn, 0, 0, name, ext);
    strcat(name, ext);

    xr_string fn_material = EFS.ChangeFileExt(fn, ".mtl");
    IWriter*  Fm          = FS.w_open(fn_material.c_str());

    if (!Fm)
        return false;
    // write material file
    for (SplitIt split_it = m_Splits.begin(); split_it != m_Splits.end(); ++split_it)
    {
        _splitpath(*(*split_it)->m_Texture, 0, tex_path, tex_name, 0);

        sprintf(tmp, "newmtl %s", tex_name);
        Fm->w_string(tmp);
        Fm->w_string("Ka  0 0 0");
        Fm->w_string("Kd  1 1 1");
        Fm->w_string("Ks  0 0 0");

        Fm->w_string((xr_string("map_Kd ") + *(*split_it)->m_Texture + ".tga").c_str());
    }

    FS.w_close(Fm);

    // writ comment
    F.w_string("# This file uses meters as units for non-parametric coordinates.");

    _splitpath(fn, 0, 0, tex_name, 0);
    sprintf(tmp, "mtllib %s.mtl", tex_name);
    F.w_string(tmp);

    u32 v_offs = 0;
    for (auto split_it = m_Splits.begin(); split_it != m_Splits.end(); ++split_it)
    {
        _splitpath(*(*split_it)->m_Texture, 0, 0, tex_name, 0);
        sprintf(tmp, "g %d", split_it - m_Splits.begin());
        F.w_string(tmp);
        sprintf(tmp, "usemtl %s", tex_name);
        F.w_string(tmp);
        Fvector mV;
        Fmatrix mZ;
        mZ.mirrorZ();
        for (COGFCPIt it = (*split_it)->m_Parts.begin(); it != (*split_it)->m_Parts.end(); ++it)
        {
            CObjectOGFCollectorPacked* part  = *it;
            // vertices
            OGFVertVec&                VERTS = part->getV_Verts();
            OGFVertIt                  v_it;
            for (v_it = VERTS.begin(); v_it != VERTS.end(); v_it++)
            {
                mZ.transform_tiny(mV, v_it->P);
                sprintf(tmp, "v %f %f %f", mV.x, mV.y, mV.z);
                F.w_string(tmp);
            }
            for (v_it = VERTS.begin(); v_it != VERTS.end(); ++v_it)
            {
                sprintf(tmp, "vt %f %f", v_it->UV.x, 1.f - v_it->UV.y);
                F.w_string(tmp);
            }
            for (v_it = VERTS.begin(); v_it != VERTS.end(); ++v_it)
            {
                mZ.transform_dir(mV, v_it->N);
                sprintf(tmp, "vn %f %f %f", mV.x, mV.y, mV.z);
                F.w_string(tmp);
            }

            for (v_it = VERTS.begin(); v_it != VERTS.end(); ++v_it)
            {
                mZ.transform_dir(mV, v_it->T);
                sprintf(tmp, "vg %f %f %f", mV.x, mV.y, mV.z);
                F.w_string(tmp);
            }

            for (v_it = VERTS.begin(); v_it != VERTS.end(); ++v_it)
            {
                mZ.transform_dir(mV, v_it->B);
                sprintf(tmp, "vb %f %f %f", mV.x, mV.y, mV.z);
                F.w_string(tmp);
            }

            // faces
            OGFFaceVec& FACES = part->getV_Faces();
            OGFFaceIt   f_it;
            for (f_it = FACES.begin(); f_it != FACES.end(); ++f_it)
            {
                sprintf(tmp, "f %d/%d/%d %d/%d/%d %d/%d/%d", v_offs + f_it->v[2] + 1, v_offs + f_it->v[2] + 1, v_offs + f_it->v[2] + 1, v_offs + f_it->v[1] + 1, v_offs + f_it->v[1] + 1, v_offs + f_it->v[1] + 1, v_offs + f_it->v[0] + 1, v_offs + f_it->v[0] + 1, v_offs + f_it->v[0] + 1);
                F.w_string(tmp);
            }
            v_offs += VERTS.size();
        }
    }
    return true;
}

bool CEditableObject::PrepareOGF(IWriter& F, u8 infl, bool gen_tb, CEditableMesh* mesh)
{
    return IsSkeleton() ? PrepareSkeletonOGF(F, infl) : PrepareRigidOGF(F, gen_tb, mesh);
}

bool CEditableObject::PrepareRigidOGF(IWriter& F, bool gen_tb, CEditableMesh* mesh, const xr_vector<CSurface>* Overrides, bool GameLayout)
{
    CExportObjectOGF E(this, Overrides, GameLayout);
    float            prev = g_EpsSkelPositionDelta;
    if (m_objectFlags.test(eoHQExport))
        g_EpsSkelPositionDelta = EPS;
    if (m_objectFlags.test(eoHQExportPlus))
        g_EpsSkelPositionDelta = EPS_S;

    bool res               = E.Export(F, gen_tb, mesh);
    g_EpsSkelPositionDelta = prev;

    return res;
}

bool CEditableObject::ExportOGF(LPCSTR fn, u8 infl)
{
    Msg("# ..Export [%s]", fn);
    CMemoryWriter F;

    if (PrepareOGF(F, infl, true, NULL))
    {
        Msg("+ ..File [%s] exported", fn);
        return F.save_to(fn);
    }
    return false;
}

bool CEditableObject::ExportOBJ(LPCSTR fn)
{
    Msg("# ..Export [%s]", fn);
    CExportObjectOGF E(this);
    CMemoryWriter    F;
    if (E.ExportAsWavefrontOBJ(F, fn))
    {
        Msg("+ ..File [%s] exported", fn);
        return F.save_to(fn);
    }
    return false;
}
