// Roman-n/HybridXRay e9e52c53, xrECore/Editor/ExportObjectOGF
#include "ExportObjectOGF.h"
#include "../../Public/NVMeshMender.h"
#include "../../Public/mender_input_output.h"

IC void set_vertex(MeshMender::Vertex& out_vertex, const SOGFVert& in_vertex)
{
    out_vertex.pos.set(in_vertex.P);
    out_vertex.normal.set(in_vertex.N);
    out_vertex.s = in_vertex.UV.x;
    out_vertex.t = in_vertex.UV.y;
    // out_vertex.tangent;
    // out_vertex.binormal;
}

IC void set_vertex(SOGFVert& out_vertex, const SOGFVert& in_old_vertex, const MeshMender::Vertex& in_vertex)
{
    out_vertex = in_old_vertex;

    out_vertex.P.set(in_vertex.pos);      //?
    out_vertex.N.set(in_vertex.normal);   //?

    out_vertex.UV.x = in_vertex.s;
    out_vertex.UV.y = in_vertex.t;
    out_vertex.T.set(in_vertex.tangent);
    out_vertex.B.set(in_vertex.binormal);
}

IC WORD& face_vertex(SOGFFace& F, u32 vertex_index)
{
    VERIFY(vertex_index < 3);
    return F.v[vertex_index];
}

IC const WORD& face_vertex(const SOGFFace& F, u32 vertex_index)
{
    VERIFY(vertex_index < 3);
    return F.v[vertex_index];
}

//--------------------------------------------------------------------------------------------
bool CObjectOGFCollectorPacked::CalculateTB()
{
    xr_vector<MeshMender::Vertex> mender_in_out_verts;
    xr_vector<unsigned int>       mender_in_out_indices;
    xr_vector<unsigned int>       mender_mapping_out_to_in_vert;

    fill_mender_input(m_Verts, m_Faces, mender_in_out_verts, mender_in_out_indices);

    MeshMender mender;
    if (!mender.Mend(mender_in_out_verts, mender_in_out_indices, mender_mapping_out_to_in_vert, 1, 0.5, 0.5, 0.0f, MeshMender::DONT_CALCULATE_NORMALS, MeshMender::RESPECT_SPLITS, MeshMender::DONT_FIX_CYLINDRICAL))
        return false;
    if (mender_in_out_verts.size() >= 0xffff)
        return false;

    retrive_data_from_mender_otput(m_Verts, m_Faces, mender_in_out_verts, mender_in_out_indices, mender_mapping_out_to_in_vert);
    return true;
}
