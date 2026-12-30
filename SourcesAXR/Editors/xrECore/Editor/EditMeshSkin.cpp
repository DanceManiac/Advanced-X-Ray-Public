// Roman-n/HybridXRay e9e52c53, EditMesh.cpp, EditMesh.h and EditObjectSkin.cpp
#include "EditObject.h"
#include "ExportSkeleton.h"
#include <DirectXCollision.h>

void ComputePartOBB(Fobb& Box, const FvectorVec& Points)
{
    VERIFY(!Points.empty());
    static_assert(sizeof(Fvector) == sizeof(DirectX::XMFLOAT3));
    DirectX::BoundingOrientedBox Bounds;
    DirectX::BoundingOrientedBox::CreateFromPoints(Bounds, Points.size(),
        reinterpret_cast<const DirectX::XMFLOAT3*>(Points.data()), sizeof(Fvector));
    DirectX::XMFLOAT3X3 Axes;
    DirectX::XMStoreFloat3x3(&Axes, DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&Bounds.Orientation)));
    Box.m_rotate.i.set(Axes._11, Axes._12, Axes._13);
    Box.m_rotate.j.set(Axes._21, Axes._22, Axes._23);
    Box.m_rotate.k.set(Axes._31, Axes._32, Axes._33);
    Box.m_translate.set(Bounds.Center.x, Bounds.Center.y, Bounds.Center.z);
    Box.m_halfsize.set(Bounds.Extents.x, Bounds.Extents.y, Bounds.Extents.z);
}

struct st_WB
{
    u16   bone;
    float weight;
    st_WB(): bone(BI_NONE), weight(0.f)
    {
        ;
    }
    st_WB(u16 b, float w): bone(b), weight(w)
    {
        ;
    }
    void set(u16 b, float w)
    {
        bone   = b;
        weight = w;
    }
};
DEFINE_VECTOR(st_WB, WBVec, WBIt);
struct st_VertexWB: public WBVec
{
protected:
    static bool compare_by_weight(const st_WB& a, const st_WB& b)
    {
        return a.weight > b.weight;
    }
    static bool compare_by_bone(const st_WB& a, const st_WB& b)
    {
        return a.bone < b.bone;
    }

public:
    void sort_by_bone()
    {
        std::sort(begin(), end(), compare_by_bone);
    }
    void sort_by_weight()
    {
        std::sort(begin(), end(), compare_by_weight);
    }
    void prepare_weights(u32 max_influence)
    {
        sort_by_weight();
        // delete >max_influence weights
        if (size() > max_influence)
            erase(begin() + max_influence, end());
        // accumulate weights
        float sum_weight = 0;
        WBIt  it;
        for (it = begin(); it != end(); it++)
            sum_weight += it->weight;
        // normalize weights
        for (it = begin(); it != end(); it++)
            it->weight /= sum_weight;
        //		sort_by_bone	(); // need only for export (before add vertex sort_by_bone)
    }
};

bool CEditableMesh::FillRenderBufferSkinned(const CEditableObject& Parent, const xr_vector<st_SVert>& Skin,
    const IntVec& Faces, const CSurface& Surface, st_RenderVertex* Data) const
{
    for (int Index : Faces)
    {
        for (int K = 0; K < 3; ++K)
        {
            const st_SVert& SV = Skin[Index * 3 + K];
            auto& Vertex = Data[K];
            Vertex.Position.set(0.f, 0.f, 0.f);
            Vertex.Normal.set(0.f, 0.f, 0.f);
            Vertex.UV = SV.uv;
            float Total = 0.f;
            for (const auto& Link : SV.bones)
            {
                if (Link.id >= Parent.m_Bones.size())
                    return false;
                const Fmatrix& M = Parent.m_Bones[Link.id]->_RenderTransform();
                Fvector Position, Normal;
                M.transform_tiny(Position, SV.offs);
                M.transform_dir(Normal, SV.norm);
                Vertex.Position.mad(Position, Link.w);
                Vertex.Normal.mad(Normal, Link.w);
                Total += Link.w;
            }
            if (Total <= EPS_S)
                return false;
            Vertex.Position.div(Total);
            Vertex.Normal.normalize_safe();
            const u32 Light = u32(80.f + 155.f * _min(1.f, _abs(Vertex.Normal.y)));
            Vertex.Color = color_rgba(Light, Light, Light, 255);
        }
        if (Surface.Flags.is(CSurface::sf2Sided))
        {
            for (int K = 0; K < 3; ++K)
            {
                Data[3 + K] = Data[2 - K];
                Data[3 + K].Normal.invert();
            }
            Data += 3;
        }
        Data += 3;
    }
    return true;
}

bool CEditableMesh::GenerateSVertices(const CEditableObject& Parent, u32 Influence, xr_vector<st_SVert>& Vertices) const
{
    if (!Parent.IsSkeleton() || !Influence || Influence > 4)
        return false;
    xr_vector<u16> BoneIds(m_VMaps.size(), BI_NONE);
    for (size_t Map = 0; Map < m_VMaps.size(); ++Map)
        if (m_VMaps[Map].type == vmtWeight)
            BoneIds[Map] = Parent.GetBoneIndexByWMap(*m_VMaps[Map].name);

    xr_vector<Fvector> Normals;
    GenerateVNormals(Parent, Normals);
    Vertices.resize(m_Faces.size() * 3);
    st_VertexWB Weights;
    for (size_t Index = 0; Index < m_Faces.size(); ++Index)
    {
        const auto& Face = m_Faces[Index];
        for (int Corner = 0; Corner < 3; ++Corner)
        {
            const auto& Point = Face.pv[Corner];
            auto& SV = Vertices[Index * 3 + Corner];
            SV.offs = m_Vertices[Point.pindex];
            SV.norm = Normals[Index * 3 + Corner];
            SV.uv.set(0.f, 0.f);
            Weights.clear();
            for (const auto& Ref : m_VMRefs[Point.vmref])
            {
                const auto& Map = m_VMaps[Ref.vmap_index];
                if (Map.type == vmtUV)
                    SV.uv.set(Map.getUV(Ref.index));
                if (Map.type != vmtWeight)
                    continue;
                const float Weight = Map.getW(Ref.index);
                if (!_valid(Weight) || Weight < 0.f || BoneIds[Ref.vmap_index] == BI_NONE)
                    return false;
                if (Weight > 0.f)
                    Weights.emplace_back(BoneIds[Ref.vmap_index], Weight);
            }
            if (Weights.empty())
                return false;
            Weights.prepare_weights(Influence);
            SV.bones.resize(Weights.size());
            for (size_t Link = 0; Link < Weights.size(); ++Link)
            {
                SV.bones[Link].id = Weights[Link].bone;
                SV.bones[Link].w = Weights[Link].weight;
            }
        }
    }
    return true;
}

static BOOL SphereValid(FvectorVec& geom, Fsphere& test)
{
    if (!_valid(test.P) || !_valid(test.R))
        return FALSE;

    Fsphere S = test;
    S.R += EPS_L;
    for (FvectorIt I = geom.begin(); I != geom.end(); I++)
        if (!S.contains(*I))
            return FALSE;
    return TRUE;
}
static void ComputeSphere(Fsphere& B, FvectorVec& V)
{
    if (V.size() < 3)
    {
        B.P.set(0, 0, 0);
        B.R = 0.f;
        return;
    }

    // 1: calc first variation
    Fsphere S1;
    Fsphere_compute(S1, V.data(), V.size());
    BOOL    B1 = SphereValid(V, S1);

    // 2: calc ordinary algorithm (2nd)
    Fsphere S2;
    Fbox    bbox;
    bbox.invalidate();
    for (FvectorIt I = V.begin(); I != V.end(); I++)
        bbox.modify(*I);
    bbox.grow(EPS_L);
    bbox.getsphere(S2.P, S2.R);
    S2.R = -1;
    for (auto I = V.begin(); I != V.end(); I++)
    {
        float d = S2.P.distance_to_sqr(*I);
        if (d > S2.R)
            S2.R = d;
    }
    S2.R            = _sqrt(_abs(S2.R));
    BOOL        B2  = SphereValid(V, S2);

    B.set(B1 && (!B2 || S1.R < S2.R) ? S1 : S2);
}

static void ComputeCylinder(Fcylinder& C, Fobb& B, FvectorVec& V)
{
    if (V.size() < 3)
    {
        C.invalidate();
        return;
    }
    // pow(area,(3/2))/volume
    // 2*Pi*R*H+2*Pi*R*R

    //	Fvector axis;
    float    max_hI = -FLT_MAX;
    float    min_hI = FLT_MAX;
    float    max_rI = -FLT_MAX;
    float    max_hJ = -FLT_MAX;
    float    min_hJ = FLT_MAX;
    float    max_rJ = -FLT_MAX;
    float    max_hK = -FLT_MAX;
    float    min_hK = FLT_MAX;
    float    max_rK = -FLT_MAX;
    Fvector  axisJ  = B.m_rotate.j;
    Fvector  axisI  = B.m_rotate.i;
    Fvector  axisK  = B.m_rotate.k;
    Fvector& c      = B.m_translate;
    for (FvectorIt I = V.begin(); I != V.end(); I++)
    {
        Fvector tmp;
        Fvector pt = *I;
        Fvector pt_c;
        pt_c.sub(pt, c);

        float pI = axisI.dotproduct(pt);
        min_hI   = _min(min_hI, pI);
        max_hI   = _max(max_hI, pI);
        tmp.mad(c, axisI, axisI.dotproduct(pt_c));
        max_rI   = _max(max_rI, tmp.distance_to(pt));

        float pJ = axisJ.dotproduct(pt);
        min_hJ   = _min(min_hJ, pJ);
        max_hJ   = _max(max_hJ, pJ);
        tmp.mad(c, axisJ, axisJ.dotproduct(pt_c));
        max_rJ   = _max(max_rJ, tmp.distance_to(pt));

        float pK = axisK.dotproduct(pt);
        min_hK   = _min(min_hK, pK);
        max_hK   = _max(max_hK, pK);
        tmp.mad(c, axisK, axisK.dotproduct(pt_c));
        max_rK = _max(max_rK, tmp.distance_to(pt));
    }

    float hI = (max_hI - min_hI);
    float hJ = (max_hJ - min_hJ);
    float hK = (max_hK - min_hK);
    float vI = hI * M_PI * _sqr(max_rI);
    float vJ = hJ * M_PI * _sqr(max_rJ);
    float vK = hK * M_PI * _sqr(max_rK);
    //    vI					= pow(2*M_PI*max_rI*hI+2*M_PI*_sqr(max_rI),3/2)/vI;
    //    vJ					= pow(2*M_PI*max_rJ*hJ+2*M_PI*_sqr(max_rJ),3/2)/vJ;
    //    vK					= pow(2*M_PI*max_rK*hK+2*M_PI*_sqr(max_rK),3/2)/vK;
    // pow(area,(3/2))/volume
    // 2*Pi*R*H+2*Pi*R*R

    if (vI < vJ)
    {
        if (vI < vK)
        {
            // vI;
            C.m_direction.set(axisI);
            C.m_height = hI;
            C.m_radius = max_rI;
        }
        else
        {
            // vK
            C.m_direction.set(axisK);
            C.m_height = hK;
            C.m_radius = max_rK;
        }
    }
    else
    {
        // vJ < vI
        if (vJ < vK)
        {
            // vJ
            C.m_direction.set(axisJ);
            C.m_height = hJ;
            C.m_radius = max_rJ;
        }
        else
        {
            // vK
            C.m_direction.set(axisK);
            C.m_height = hK;
            C.m_radius = max_rK;
        }
    }

    C.m_center.set(B.m_translate);

}

bool CEditableObject::GenerateBoneShape(bool bSelOnly)
{
    if (!IsSkeleton())
        return false;
    xr_vector<FvectorVec> bone_points(m_Bones.size());
    for (const auto& Mesh : m_Meshes)
    {
        xr_vector<st_SVert> Vertices;
        if (!Mesh.GenerateSVertices(*this, 1, Vertices))
            return false;
        xr_vector<u8> Used(Mesh.Vertices().size(), 0);
        for (size_t Index = 0; Index < Vertices.size(); ++Index)
        {
            const auto Id = Mesh.Faces()[Index / 3].pv[Index % 3].pindex;
            if (Used[Id])
                continue;
            Used[Id] = true;
            const auto& SV = Vertices[Index];
            const u16 Bone = SV.bones[0].id;
            Fvector Point;
            m_Bones[Bone]->_RITransform().transform_tiny(Point, SV.offs);
            bone_points[Bone].push_back(Point);
        }
    }
    bool Changed = false;
    for (size_t Index = 0; Index < m_Bones.size(); ++Index)
    {
        auto Bone = m_Bones[Index];
        auto& Points = bone_points[Index];
        if ((bSelOnly && !Bone->Selected()) || Points.size() < 3)
            continue;
        ComputePartOBB(Bone->shape.box, Points);
        ComputeSphere(Bone->shape.sphere, Points);
        ComputeCylinder(Bone->shape.cylinder, Bone->shape.box, Points);
        Bone->center_of_mass.set(Bone->shape.sphere.P);
        Changed = true;
    }
    return Changed;
}
