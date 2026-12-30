// Roman-n/HybridXRay e9e52c53, EditMeshPick.cpp and EditObjectEditor.cpp.
// Use the collider provided by AXR directly, without the xrETools forwarding DLL.
#include "EditObject.h"
#include "../../../xrCDB/Frustum.h"
#include "pick_defs.h"
#include "../../../xrEngine/cl_intersect.h"

const CSurface* CEditableMesh::GetSurfaceByFaceID(u32 Face, const CEditableObject& Parent) const
{
    if (Face >= m_Faces.size())
        return nullptr;
    for (const auto& Entry : m_SurfFaces)
    {
        const auto& Faces = Entry.second;
        if (!std::binary_search(Faces.begin(), Faces.end(), int(Face)))
            continue;
        for (const auto& Surface : Parent.Surfaces())
            if (!stricmp(*Surface.Name, Entry.first.c_str()))
                return &Surface;
        break;
    }
    return nullptr;
}

struct CEditableMesh::CForm
{
    std::unique_ptr<CDB::MODEL> Model;
    CDB::RESULT Single = {};
};

void CEditableMesh::GenerateCFModel(const CEditableObject& Parent)
{
    CDB::Collector Collector;
    for (const auto& Entry : m_SurfFaces)
    {
        const auto& Surfaces = Parent.Surfaces();
        const auto Surface = std::find_if(Surfaces.begin(), Surfaces.end(), [&](const CSurface& Item)
        {
            return !stricmp(*Item.Name, Entry.first.c_str());
        });
        if (Surface == Surfaces.end())
            continue;
        for (int Index : Entry.second)
        {
            const st_Face& Face = m_Faces[Index];
            const auto& A = m_Vertices[Face.pv[0].pindex];
            const auto& B = m_Vertices[Face.pv[1].pindex];
            const auto& C = m_Vertices[Face.pv[2].pindex];
            Collector.add_face_D(A, B, C, Index);
            if (Surface->Flags.is(CSurface::sf2Sided))
                Collector.add_face_D(C, B, A, Index);
        }
    }
    if (!Collector.getTS())
        return;
    m_CFModel = std::make_shared<CForm>();
    if (Collector.getTS() == 1)
    {
        // AXR's tree requires at least two triangles.
        auto& Single = m_CFModel->Single;
        Single.dummy = Collector.getT()->dummy;
        for (int Index = 0; Index < 3; ++Index)
            Single.verts[Index] = Collector.getV()[Collector.getT()->verts[Index]];
        return;
    }
    m_CFModel->Model = std::make_unique<CDB::MODEL>();
    // Collector produces native x64 TRI records, not packed game-file TRI_DEPRECATED.
    m_CFModel->Model->build(Collector.getV(), int(Collector.getVS()), Collector.getT(),
        int(Collector.getTS()), nullptr, nullptr, false);
}

bool CEditableMesh::RayPick(float& Distance, const Fvector& Start, const Fvector& Direction,
    const Fmatrix& Inverse, CEditableObject& Parent, SRayPickInfo* Info)
{
    if (!m_Flags.is(flVisible) || !(Distance > 0.f))
        return false;

    Fvector Origin, Ray, Intersection;
    Inverse.transform_tiny(Origin, Start);
    Inverse.transform_dir(Ray, Direction);
    const float Scale = Ray.magnitude();
    if (!(Scale > EPS_S) || !m_Box.Pick2(Origin, Ray, Intersection))
        return false;
    Ray.div(Scale);
    if (!m_CFModel)
        GenerateCFModel(Parent);
    if (!m_CFModel)
        return false;

    CDB::RESULT Hit;
    if (m_CFModel->Model)
    {
        CDB::COLLIDER Collider;
        Collider.ray_options(CDB::OPT_ONLYNEAREST | CDB::OPT_CULL);
        Collider.ray_query(m_CFModel->Model.get(), Origin, Ray, Distance * Scale);
        if (!Collider.r_count())
            return false;
        Hit = *Collider.r_begin();
        Hit.dummy = m_CFModel->Model->get_tris()[Hit.id].dummy;
    }
    else
    {
        Hit = m_CFModel->Single;
        if (!CDB::TestRayTri(Origin, Ray, Hit.verts, Hit.u, Hit.v, Hit.range, true))
            return false;
    }
    Hit.range /= Scale;
    if (!(Hit.range > 0.f && Hit.range < Distance))
        return false;
    Hit.id = int(Hit.dummy);
    Distance = Hit.range;
    if (Info)
    {
        Info->inf = Hit;
        Info->e_obj = &Parent;
        Info->e_mesh = this;
        Info->pt.mad(Start, Direction, Distance);
    }
    return true;
}

void CEditableMesh::RayQuery(const Fmatrix& World, const Fmatrix& Inverse, CEditableObject& Parent, SPickQuery& Query)
{
    Fvector Origin, Ray, Point;
    Inverse.transform_tiny(Origin, Query.m_Start);
    Inverse.transform_dir(Ray, Query.m_Direction);
    const float Scale = Ray.magnitude();
    if (!(Scale > EPS_S) || !m_Box.Pick2(Origin, Ray, Point))
        return;
    Ray.div(Scale);
    if (!m_CFModel)
        GenerateCFModel(Parent);
    if (!m_CFModel)
        return;
    const auto Append = [&](CDB::RESULT Hit)
    {
        Hit.range /= Scale;
        if (Hit.range > 0.f && Hit.range <= Query.m_Dist)
            Query.append_mtx(World, &Hit, &Parent, this);
    };
    if (!m_CFModel->Model)
    {
        auto Hit = m_CFModel->Single;
        if (CDB::TestRayTri(Origin, Ray, Hit.verts, Hit.u, Hit.v, Hit.range, Query.m_Flags.is(CDB::OPT_CULL)))
            Append(Hit);
        return;
    }
    CDB::COLLIDER Collider;
    Collider.ray_options(Query.m_Flags.get());
    Collider.ray_query(m_CFModel->Model.get(), Origin, Ray, Query.m_Dist * Scale);
    for (int Index = 0; Index < Collider.r_count(); ++Index)
        Append(Collider.r_begin()[Index]);
}

void CEditableMesh::BoxQuery(const Fmatrix& World, const Fmatrix& Inverse, CEditableObject& Parent, SPickQuery& Query)
{
    Fbox Local;
    Local.xform(Query.m_BB, Inverse);
    if (!m_Box.intersect(Local))
        return;
    if (!m_CFModel)
        GenerateCFModel(Parent);
    if (!m_CFModel)
        return;
    if (!m_CFModel->Model)
    {
        auto Hit = m_CFModel->Single;
        Fbox Box;
        Box.invalidate();
        for (const auto& Vertex : Hit.verts)
            Box.modify(Vertex);
        if (Box.intersect(Local))
            Query.append_mtx(World, &Hit, &Parent, this);
        return;
    }
    Fvector Center, HalfSize;
    Local.getcenter(Center);
    Local.getradius(HalfSize);
    CDB::COLLIDER Collider;
    Collider.box_options(Query.m_Flags.get());
    Collider.box_query(m_CFModel->Model.get(), Center, HalfSize);
    for (int Index = 0; Index < Collider.r_count(); ++Index)
    {
        auto& Hit = Collider.r_begin()[Index];
        Hit.range = Hit.u = Hit.v = 0.f;
        Query.append_mtx(World, &Hit, &Parent, this);
    }
}

bool CEditableMesh::FrustumPick(const CFrustum& Frustum, const Fmatrix& Parent) const
{
    if (!m_Flags.is(1 << 0)) // flVisible
        return false;

    Fvector Points[3];
    for (const auto& Face : m_Faces)
    {
        for (int Corner = 0; Corner < 3; ++Corner)
            Parent.transform_tiny(Points[Corner], m_Vertices[Face.pv[Corner].pindex]);
        if (Frustum.testPolyInside(Points, 3))
            return true;
    }
    return false;
}

bool CEditableObject::FrustumPick(const CFrustum& Frustum, const Fmatrix& Parent) const
{
    for (const auto& Mesh : m_Meshes)
        if (Mesh.FrustumPick(Frustum, Parent))
            return true;
    return false;
}

Fbox CEditableObject::GetBox() const
{
    Fbox Box;
    Box.invalidate();
    for (const auto& Mesh : m_Meshes)
        Box.merge(Mesh.Box());
    return Box;
}

int CEditableObject::GetFaceCount() const
{
    int Count = 0;
    for (const auto& Mesh : m_Meshes)
        Count += int(Mesh.Faces().size());
    return Count;
}

int CEditableObject::GetSurfFaceCount(LPCSTR Name) const
{
    int Count = 0;
    for (const auto& Mesh : m_Meshes)
        for (const auto& Entry : Mesh.SurfaceFaces())
            if (!stricmp(Name, Entry.first.c_str()))
                Count += int(Entry.second.size());
    return Count;
}

int CEditableObject::GetVertexCount() const
{
    int Count = 0;
    for (const auto& Mesh : m_Meshes)
        Count += int(Mesh.Vertices().size());
    return Count;
}

void CEditableObject::GetFaceWorld(const Fmatrix& Parent, const CEditableMesh* Mesh, int Index, Fvector* Vertices) const
{
    const auto& Face = Mesh->Faces()[Index];
    for (int Corner = 0; Corner < 3; ++Corner)
        Parent.transform_tiny(Vertices[Corner], Mesh->Vertices()[Face.pv[Corner].pindex]);
}

bool CEditableObject::RayPick(float& Distance, const Fvector& Start, const Fvector& Direction,
    const Fmatrix& Inverse, SRayPickInfo* Info)
{
    bool Hit = false;
    for (auto& Mesh : m_Meshes)
        if (Mesh.RayPick(Distance, Start, Direction, Inverse, *this, Info))
            Hit = true;
    return Hit;
}
