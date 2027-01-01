#ifndef _MESH_MENDER_LAYER_ORDINARY_STATIC_H_
#define _MESH_MENDER_LAYER_ORDINARY_STATIC_H_

#include "../Public/nvMeshMender.h"
#include "../Public/mender_input_output.h"

#include "../xrLCLight/xrFace.h"

IC void set_vertex(MeshMender::Vertex& out_vertex, const Vertex& in_veretex, const Fvector2 Ftc)
{
    out_vertex.pos.set(in_veretex.P);
    out_vertex.normal.set(in_veretex.N);
    out_vertex.s = Ftc.x;
    out_vertex.t = Ftc.y;
    // out_vertex.tangent;
    // out_vertex.binormal;
}

IC void set_face(Face& out_face, const MeshMender::Vertex in_vertices[3])
{
    for (u16 v = 0; v < 3; ++v)
    {
        out_face.tc.front().uv[v].set(in_vertices[v].s, in_vertices[v].t);
        Fvector tangent;
        Fvector binormal;
        out_face.basis_tangent[v].set(tangent.set(in_vertices[v].tangent));
        out_face.basis_binormal[v].set(binormal.set(in_vertices[v].binormal));
    }
}

#endif
