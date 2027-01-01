// Roman-n/HybridXRay e9e52c53, xrECore/Editor/ExportSkeleton
#include "ExportSkeleton.h"
#include "../../Public/NVMeshMender.h"
#include "../../Public/mender_input_output.h"

IC void set_vertex(MeshMender::Vertex& out_vertex, const SSkelVert& in_vertex)
{
    out_vertex.pos.set(in_vertex.offs);
    out_vertex.normal.set(in_vertex.norm);
    out_vertex.s = in_vertex.uv.x;
    out_vertex.t = in_vertex.uv.y;
    // out_vertex.tangent;
    // out_vertex.binormal;
}

IC void set_vertex(SSkelVert& out_vertex, const SSkelVert& in_old_vertex, const MeshMender::Vertex& in_vertex)
{
    out_vertex = in_old_vertex;

    out_vertex.offs.set(in_vertex.pos);      //?
    out_vertex.norm.set(in_vertex.normal);   //?

    out_vertex.uv.x = in_vertex.s;
    out_vertex.uv.y = in_vertex.t;
    out_vertex.tang.set(in_vertex.tangent);
    out_vertex.binorm.set(in_vertex.binormal);
}

IC u16& face_vertex(SSkelFace& F, u32 vertex_index)
{
    VERIFY(vertex_index < 3);
    return F.v[vertex_index];
}

IC const u16& face_vertex(const SSkelFace& F, u32 vertex_index)
{
    VERIFY(vertex_index < 3);
    return F.v[vertex_index];
}

bool CExportSkeletonCustom::SSplit::CalculateTB()
{
    xr_vector<MeshMender::Vertex> mender_in_out_verts;
    xr_vector<unsigned int>       mender_in_out_indices;
    xr_vector<unsigned int>       mender_mapping_out_to_in_vert;

    fill_mender_input(m_Verts, m_Faces, mender_in_out_verts, mender_in_out_indices);

    MeshMender mender;
    if (!mender.Mend(mender_in_out_verts, mender_in_out_indices, mender_mapping_out_to_in_vert, 1, 0.5, 0.5, 0.0f, MeshMender::DONT_CALCULATE_NORMALS, MeshMender::RESPECT_SPLITS, MeshMender::DONT_FIX_CYLINDRICAL))
    {
        return false;
    }

    if (mender_in_out_verts.size() > UINT16_MAX)
        return false;
    retrive_data_from_mender_otput(m_Verts, m_Faces, mender_in_out_verts, mender_in_out_indices, mender_mapping_out_to_in_vert);

    // t_remove_isolated_verts(m_Verts, m_Faces);

    mender_in_out_verts.clear();
    mender_in_out_indices.clear();
    mender_mapping_out_to_in_vert.clear();

    return true;
}
