// Roman-n/HybridXRay e9e52c53, BuilderRemote.cpp and LEPhysics.cpp.
// Layer material overrides belong to the placement, the reference mesh is shared.
#include "../../../xrCore/xrCore.h"
#include "CFromBuilder.h"
#include "../../xrECore/Editor/EditObject.h"
#include "../../xrECore/Engine/xrGameMaterialLibraryInterface.h"
#include "../../../xrEngine/Shader_xrLC.h"

float CalcArea(const Fvector& v0, const Fvector& v1, const Fvector& v2)
{
    float e1 = v0.distance_to(v1);
    float e2 = v0.distance_to(v2);
    float e3 = v1.distance_to(v2);

    float p  = (e1 + e2 + e3) / 2.f;
    return _sqrt(p * (p - e1) * (p - e2) * (p - e3));
}

BOOL GetStaticCformData(const Fmatrix& parent, const CEditableObject& Model,
    const xr_vector<CSurface>& Surfaces, xrGameMaterialLibraryInterface& Materials,
    const xr_vector<Shader_xrLC>& Shaders, mesh_build_data& Data)
{
    if (!Model.IsStatic() && !Model.IsMUStatic())
        return TRUE;
    auto& vert_it = Data.l_vert_it;
    auto& face_it = Data.l_face_it;
    const int face_cnt = Data.l_face_cnt;
    auto faces = Data.l_faces;
    for (const auto& Mesh : Model.Meshes())
    {
        auto mesh = &Mesh;
        int point_offs = vert_it;
        for (const auto& Point : mesh->Vertices())
        {
            if (vert_it >= Data.l_vert_cnt)
                return FALSE;
            parent.transform_tiny(Data.l_verts[vert_it++], Point);
        }
        for (const auto& Entry : mesh->SurfaceFaces())
        {
            auto Base = std::find_if(Model.Surfaces().begin(), Model.Surfaces().end(),
                [&](const CSurface& Surface) { return !stricmp(*Surface.Name, Entry.first.c_str()); });
            if (Base == Model.Surfaces().end())
                return FALSE;
            const auto Offset = size_t(Base - Model.Surfaces().begin());
            if (!Surfaces.empty() && Offset >= Surfaces.size())
                return FALSE;
            auto surf = Surfaces.empty() ? &*Base : &Surfaces[Offset];
            if (surf->GameMtl.equal("materials\\occ"))
                continue;
            auto Shader = std::find_if(Shaders.begin(), Shaders.end(),
                [&](const auto& Item) { return surf->ShaderXRLC.size() && !stricmp(Item.Name, *surf->ShaderXRLC); });
            if (Shader == Shaders.end())
            {
                Msg("! CFORM: unknown compiler shader on surface %s", *surf->Name);
                return FALSE;
            }
            if (!Shader->flags.bCollision)
                continue;
            if (!surf->GameMtl.size() || Materials.GetMaterialIt(*surf->GameMtl) == Materials.LastMaterial())
            {
                Msg("! CFORM: unknown game material on surface %s", *surf->Name);
                return FALSE;
            }
            const u16 game_material_idx = Materials.GetMaterialIdx(*surf->GameMtl);
            for (int Index : Entry.second)
            {
                if (Index < 0 || size_t(Index) >= mesh->Faces().size())
                    return FALSE;
                const st_Face& face = mesh->Faces()[Index];
                for (auto& Corner : face.pv)
                    if (Corner.pindex >= mesh->Vertices().size())
                        return FALSE;
                float    _a   = CalcArea(mesh->Vertices()[face.pv[0].pindex], mesh->Vertices()[face.pv[1].pindex], mesh->Vertices()[face.pv[2].pindex]);
                if (!_valid(_a) || (_a < EPS))
                {
                    continue;
                }
                if (face_it >= face_cnt) return FALSE;
                CDB::TRI& first_face = faces[face_it];
                {
                    first_face.material = (u16)game_material_idx;
                    first_face.sector   = 0;

                    for (int k = 0; k < 3; ++k)
                    {
                        const st_FaceVert& fv = face.pv[k];
                        // vertex index

                        first_face.verts[k] = fv.pindex + point_offs;
                        // uv maps
                    }
                    ++face_it;
                    if (surf->Flags.is(CSurface::sf2Sided))
                    {
                        if (face_it >= face_cnt) return FALSE;
                        CDB::TRI& second_face = faces[face_it];
                        second_face.material = first_face.material;
                        second_face.sector = 0;
                        for (int k = 0; k < 3; ++k)
                        {
                            const st_FaceVert& fv      = face.pv[2 - k];
                            // vertex index
                            second_face.verts[k] = fv.pindex + point_offs;
                            // uv maps
                        }
                        ++face_it;
                    }
                }
            }
        }
    }
    return TRUE;
}
