// Roman-n/HybridXRay e9e52c53, EditMeshIO.cpp.
#include "EditMesh.h"

#define EMESH_CURRENT_VERSION  0x0011
//----------------------------------------------------
#define EMESH_CHUNK_VERSION    0x1000
#define EMESH_CHUNK_MESHNAME   0x1001
#define EMESH_CHUNK_FLAGS      0x1002
#define EMESH_CHUNK_NOT_USED_0 0x1003
#define EMESH_CHUNK_BBOX       0x1004
#define EMESH_CHUNK_VERTS      0x1005
#define EMESH_CHUNK_FACES      0x1006
#define EMESH_CHUNK_VMAPS_0    0x1007
#define EMESH_CHUNK_VMREFS     0x1008
#define EMESH_CHUNK_SFACE      0x1009
#define EMESH_CHUNK_BOP        0x1010
#define EMESH_CHUNK_VMAPS_1    0x1011
#define EMESH_CHUNK_VMAPS_2    0x1012
#define EMESH_CHUNK_SG         0x1013
#define EMESH_CHUNK_NORMALS    0x1014

void CEditableMesh::SaveMesh(IWriter& F)
{
    const u32 m_VertCount = u32(m_Vertices.size());
    const u32 m_FaceCount = u32(m_Faces.size());
    F.open_chunk(EMESH_CHUNK_VERSION);
    F.w_u16(EMESH_CURRENT_VERSION);
    F.close_chunk();

    F.open_chunk(EMESH_CHUNK_MESHNAME);
    F.w_stringZ(m_Name);
    F.close_chunk();

    F.w_chunk(EMESH_CHUNK_BBOX, &m_Box, sizeof(m_Box));
    F.w_chunk(EMESH_CHUNK_FLAGS, &m_Flags, 1);
    F.w_chunk(EMESH_CHUNK_BOP, &m_Ops, sizeof(m_Ops));

    F.open_chunk(EMESH_CHUNK_VERTS);
    F.w_u32(m_VertCount);
    F.w(m_Vertices.data(), m_VertCount * sizeof(Fvector));
    if (!VertexTail.empty())
        F.w(VertexTail.data(), u32(VertexTail.size()));

    F.close_chunk();

    F.open_chunk(EMESH_CHUNK_FACES);
    F.w_u32(m_FaceCount);
    F.w(m_Faces.data(), m_FaceCount * sizeof(st_Face));
    F.close_chunk();

    if (!m_SmoothGroups.empty())
    {
        F.open_chunk(EMESH_CHUNK_SG);
        F.w(m_SmoothGroups.data(), m_FaceCount * sizeof(u32));
        F.close_chunk();
    }

    if (!m_Normals.empty())
    {
        F.open_chunk(EMESH_CHUNK_NORMALS);
        F.w(m_Normals.data(), m_FaceCount * 3 * sizeof(Fvector));
        F.close_chunk();
    }

    F.open_chunk(EMESH_CHUNK_VMREFS);
    F.w_u32(m_VMRefs.size());
    for (auto r_it = m_VMRefs.begin(); r_it != m_VMRefs.end(); r_it++)
    {
        int sz = int(r_it->size());
        VERIFY(sz <= 255);
        F.w_u8((u8)sz);
        if (sz) F.w(r_it->data(), sizeof(st_VMapPt) * sz);
    }
    F.close_chunk();

    F.open_chunk(EMESH_CHUNK_SFACE);
    F.w_u16((u16)m_SurfFaces.size()); /* surface polygon count*/
    for (auto plp_it = m_SurfFaces.begin(); plp_it != m_SurfFaces.end(); plp_it++)
    {
        F.w_stringZ(plp_it->first.c_str()); /* surface name*/
        IntVec& pol_lst = plp_it->second;
        F.w_u32(pol_lst.size()); /* surface-polygon indices*/
        F.w(&*pol_lst.begin(), sizeof(int) * pol_lst.size());
    }
    F.close_chunk();

    F.open_chunk(MapChunk);
    F.w_u32(u32(m_VMaps.size()));
    for (auto& Map : m_VMaps)
    {
        F.w_stringZ(Map.name);
        if (MapChunk != EMESH_CHUNK_VMAPS_0)
        {
            F.w_u8(Map.dim);
            if (MapChunk == EMESH_CHUNK_VMAPS_2)
                F.w_u8(Map.polymap);
            F.w_u8(Map.type);
        }
        F.w_u32(Map.size());
        if (!Map.size())
            continue;
        F.w(Map.getVMdata(), Map.VMdatasize());
        if (MapChunk == EMESH_CHUNK_VMAPS_2)
        {
            F.w(Map.getVIdata(), Map.VIdatasize());
            if (Map.polymap)
                F.w(Map.getPIdata(), Map.PIdatasize());
        }
    }
    F.close_chunk();
    if (!Extra.empty())
        F.w(Extra.data(), u32(Extra.size()));
}

void CEditableMesh::Translate(const Fvector& Delta)
{
    m_CFModel.reset();
    m_RenderBuffers.reset();
    for (auto& Vertex : m_Vertices)
        Vertex.add(Delta);
    m_Box.min.add(Delta);
    m_Box.max.add(Delta);
}

bool CEditableMesh::LoadMesh(IReader& F)
{
    m_CFModel.reset();
    m_RenderBuffers.reset();
    if (F.find_chunk(EMESH_CHUNK_VERSION) != 2 || F.r_u16() != EMESH_CURRENT_VERSION ||
        !F.find_chunk(EMESH_CHUNK_MESHNAME))
        return false;
    F.r_stringZ(m_Name);
    if (!F.r_chunk(EMESH_CHUNK_BBOX, &m_Box) || !F.r_chunk(EMESH_CHUNK_FLAGS, &m_Flags))
        return false;
    F.r_chunk(EMESH_CHUNK_BOP, &m_Ops);
    const u32 VertBytes = F.find_chunk(EMESH_CHUNK_VERTS);
    if (VertBytes < 4)
        return false;
    const u32 VertCount = F.r_u32();
    if (VertCount < 3 || VertBytes < 4 + size_t(VertCount) * sizeof(Fvector))
        return false;
    m_Vertices.resize(VertCount);
    const u32 Positions = VertCount * sizeof(Fvector);
    F.r(m_Vertices.data(), Positions);
    // Older objects carry additional data after the position array.
    VertexTail.resize(VertBytes - 4 - Positions);
    if (!VertexTail.empty())
        F.r(VertexTail.data(), u32(VertexTail.size()));

    const u32 FaceBytes = F.find_chunk(EMESH_CHUNK_FACES);
    if (FaceBytes < 4)
        return false;
    const u32 FaceCount = F.r_u32();
    if (!FaceCount || FaceBytes != 4 + size_t(FaceCount) * sizeof(st_Face))
        return false;
    m_Faces.resize(FaceCount);
    F.r(m_Faces.data(), FaceBytes - 4);
    if (const u32 Size = F.find_chunk(EMESH_CHUNK_SG))
    {
        if (Size != FaceCount * sizeof(u32))
            return false;
        m_SmoothGroups.resize(FaceCount);
        F.r(m_SmoothGroups.data(), Size);
    }
    if (const u32 Size = F.find_chunk(EMESH_CHUNK_NORMALS))
    {
        if (Size != FaceCount * 3 * sizeof(Fvector))
            return false;
        m_Normals.resize(FaceCount * 3);
        F.r(m_Normals.data(), Size);
    }
    const u32 RefSize = F.find_chunk(EMESH_CHUNK_VMREFS);
    if (RefSize < 4)
        return false;
    const u32 RefCount = F.r_u32();
    if (RefCount > RefSize - 4)
        return false;
    m_VMRefs.resize(RefCount);
    for (auto& Ref : m_VMRefs)
    {
        Ref.resize(F.r_u8());
        if (!Ref.empty())
            F.r(Ref.data(), u32(sizeof(st_VMapPt) * Ref.size()));
    }
    for (auto& Face : m_Faces)
        for (auto& Point : Face.pv)
            if (u32(Point.pindex) >= VertCount || u32(Point.vmref) >= RefCount)
                return false;
    if (F.find_chunk(EMESH_CHUNK_SFACE) < 2)
        return false;
    const u16 Count = F.r_u16();
    for (u16 Index = 0; Index < Count; ++Index)
    {
        xr_string Name;
        F.r_stringZ(Name);
        auto& Faces = m_SurfFaces[Name];
        const u32 Size = F.r_u32();
        if (!Size || Size > FaceCount || !Faces.empty())
            return false;
        Faces.resize(Size);
        F.r(Faces.data(), Size * sizeof(int));
        if (!std::is_sorted(Faces.begin(), Faces.end()))
            std::sort(Faces.begin(), Faces.end());
        for (int Id : Faces)
            if (u32(Id) >= FaceCount)
                return false;
    }

    for (u32 Id : {EMESH_CHUNK_VMAPS_2, EMESH_CHUNK_VMAPS_1, EMESH_CHUNK_VMAPS_0})
        if (F.find_chunk(Id))
        {
            MapChunk = Id;
            break;
        }
    if (!MapChunk)
        return false;
    const u32 Maps = F.r_u32();
    if (Maps > u32(F.elapsed()) / 5)
        return false;
    m_VMaps.resize(Maps);
    for (auto& Map : m_VMaps)
    {
        F.r_stringZ(Map.name);
        if (MapChunk != EMESH_CHUNK_VMAPS_0)
        {
            Map.dim = F.r_u8();
            if (MapChunk == EMESH_CHUNK_VMAPS_2)
                Map.polymap = F.r_u8();
            Map.type = F.r_u8();
        }
        const u32 Size = F.r_u32();
        if (!Map.dim || Size > u32(F.elapsed()) / (Map.dim * sizeof(float)))
            return false;
        Map.resize(Size);
        if (!Size)
            continue;
        F.r(Map.getVMdata(), Map.VMdatasize());
        if (MapChunk == EMESH_CHUNK_VMAPS_2)
        {
            F.r(Map.getVIdata(), Map.VIdatasize());
            if (Map.polymap)
                F.r(Map.getPIdata(), Map.PIdatasize());
        }
        else
            Map.vindices.clear(); // Early VMAPS store indices only on the face corners.
    }
    // SDK 0.4 models can retain unused VMRef slots after editing. Preserve their
    // bytes on save and validate every reference that a face actually consumes.
    for (const auto& Face : m_Faces)
        for (const auto& Corner : Face.pv)
            for (const auto& Point : m_VMRefs[Corner.vmref])
                if (u32(Point.vmap_index) >= Maps || u32(Point.index) >= u32(m_VMaps[Point.vmap_index].size()))
                    return false;
    F.seek(0);
    while (F.elapsed() >= 8)
    {
        const auto Start = static_cast<const u8*>(F.pointer());
        const u32 Id = F.r_u32();
        const u32 Size = F.r_u32();
        if (Size > u32(F.elapsed()))
            return false;
        if ((Id < EMESH_CHUNK_VERSION || Id > EMESH_CHUNK_SFACE || Id == EMESH_CHUNK_NOT_USED_0) &&
            Id != EMESH_CHUNK_BOP && Id != MapChunk && Id != EMESH_CHUNK_SG && Id != EMESH_CHUNK_NORMALS)
            Extra.insert(Extra.end(), Start, Start + 8 + Size);
        F.advance(Size);
    }
    return F.elapsed() == 0;
}
