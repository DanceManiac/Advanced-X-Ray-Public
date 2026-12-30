// Roman-n/HybridXRay e9e52c53, EditMesh.cpp, GenerateFNormals, GenerateAdjacency and GenerateVNormals.
#include "EditObject.h"
#include "face_smoth_flags.h"
#include "itterate_adjacents.h"
#include "itterate_adjacents_dynamic.h"

void CEditableMesh::GenerateVNormals(const CEditableObject& Parent, xr_vector<Fvector>& Normals) const
{
    if (!m_Normals.empty() && Parent.m_objectFlags.is(CEditableObject::eoNormals))
    {
        Normals = m_Normals;
        return;
    }
    xr_vector<Fvector> FaceNormals(m_Faces.size());
    xr_vector<IntVec> Adjacent(m_Vertices.size());
    for (u32 Index = 0; Index < m_Faces.size(); ++Index)
    {
        const auto& Face = m_Faces[Index];
        FaceNormals[Index].mknormal(m_Vertices[Face.pv[0].pindex], m_Vertices[Face.pv[1].pindex],
            m_Vertices[Face.pv[2].pindex]);
        for (const auto& Vertex : Face.pv)
            Adjacent[Vertex.pindex].push_back(Index);
    }

    Normals.resize(m_Faces.size() * 3);
    const bool SoC = Parent.m_objectFlags.is(CEditableObject::eoSoCSmooth);
    const bool Mask = m_Flags.is(1 << 2); // flSGMask
    for (u32 Index = 0; Index < m_Faces.size(); ++Index)
    {
        for (int Corner = 0; Corner < 3; ++Corner)
        {
            Fvector& N = Normals[Index * 3 + Corner];
            N = FaceNormals[Index];
            const IntVec& List = Adjacent[m_Faces[Index].pv[Corner].pindex];
            if (List.size() == 1 || m_SmoothGroups.empty())
                continue;
            if (!SoC)
            {
                using Iterate = itterate_adjacents<itterate_adjacents_params_dynamic<st_FaceVert>>;
                Iterate::recurse_tri_params Params(N, m_SmoothGroups.data(), FaceNormals.data(), List,
                    m_Faces.data(), u32(m_Faces.size()));
                Iterate::RecurseTri(u32(std::find(List.begin(), List.end(), Index) - List.begin()), Params);
            }
            else
            {
                const u32 Group = m_SmoothGroups[Index];
                if (Mask ? !Group : Group == u32(-1))
                    continue;
                N.set(0, 0, 0);
                for (int Other : List)
                    if (Mask ? (Group & m_SmoothGroups[Other]) != 0 : Group == m_SmoothGroups[Other])
                        N.add(FaceNormals[Other]);
            }
            const float Length = N.magnitude();
            if (Length > EPS_S)
                N.div(Length);
            else
                N = FaceNormals[Index];
        }
    }
}
