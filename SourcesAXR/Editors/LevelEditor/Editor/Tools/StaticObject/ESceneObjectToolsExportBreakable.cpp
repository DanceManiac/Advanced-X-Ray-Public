// Roman-n/HybridXRay e9e52c53, ESceneObjectToolsExportBreakable.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "ESceneObjectTools.h"
#include "../../../Scene/Scene.h"
#include "../../Utils/GeometryPartExtractor.h"
#include "../../Utils/xrSEFactoryManager.h"
#include "../../Entry/Shape/EShape.h"
#include "../../Entry/Spawn/SpawnPoint.h"
#include "../../Builder/Builder.h"
#include "../../../../xrECore/Engine/xrGameMaterialLibraryInterface.h"
#include "../../../../xrECore/Editor/ShaderNames.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"

static bool s_draw_dbg = false;

static bool SetPartTransform(xrSEFactoryManager& Entity, const SBPart& Part)
{
    const float Position[] = {Part.m_RefOffset.x, Part.m_RefOffset.y, Part.m_RefOffset.z};
    const float Angle[] = {Part.m_RefRotate.x, Part.m_RefRotate.y, Part.m_RefRotate.z};
    return Entity.SetTransform(Position, Angle);
}

IC bool     build_mesh(const Fmatrix& parent, CSceneObject* obj, CEditableMesh* mesh, CGeomPartExtractor* extractor, const xr_map<shared_str, CLASS_ID>& Shaders, u32 game_mtl_mask, BOOL ignore_shader)
{
    bool bResult = true;
    const auto& Surfaces = obj->GetReference()->Surfaces();
    auto& Materials = LUI->Scene.GetMaterials();
    // fill faces
    for (const auto& Entry : mesh->SurfaceFaces())
    {
        const auto& face_lst = Entry.second;
        auto Base = std::find_if(Surfaces.begin(), Surfaces.end(),
            [&](const CSurface& Surface) { return !stricmp(*Surface.Name, Entry.first.c_str()); });
        if (Base == Surfaces.end() || size_t(Base - Surfaces.begin()) >= obj->m_Surfaces.size())
            return false;
        auto surf = &obj->m_Surfaces[Base - Surfaces.begin()];
        int gm_id = surf->GameMtl.size() ? Materials.GetMaterialID(*surf->GameMtl) : GAMEMTL_NONE_ID;
        if (gm_id == GAMEMTL_NONE_ID)
        {
            ELog.DlgMsg(mtError, "! Object '%s', surface '%s' contain invalid game material.", obj->RefName(), *surf->Name);
            bResult = FALSE;
            break;
        }
        SDKMaterial* M = Materials.GetMaterialByID(gm_id);
        if (0 == M)
        {
            ELog.DlgMsg(mtError, "! Object '%s', surface '%s' contain undefined game material.", obj->RefName(), *surf->Name);
            bResult = FALSE;
            break;
        }
        if (!M->Flags.is(game_mtl_mask))
            continue;

        // check engine shader compatibility
        if (!ignore_shader)
        {
            auto B = Shaders.find(surf->Shader);
            if (B == Shaders.end())
            {
                ELog.Msg(mtError, "! Can't find engine shader '%s'. Object '%s', surface '%s'. Export interrupted.", *surf->Shader, obj->RefName(), *surf->Name);
                bResult = FALSE;
                break;
            }
            if (IsLightmappedShader(B->second))
            {
                ELog.Msg(mtError, "! Object '%s', surface '%s' contain static engine shader - '%s'. Export interrupted.", obj->RefName(), *surf->Name, *surf->Shader);
                bResult = FALSE;
                break;
            }
        }

        const auto& faces = mesh->Faces();
        const auto& pts = mesh->Vertices();
        const auto& vn = mesh->Normals();
        for (IntVec::const_iterator f_it = face_lst.begin(); f_it != face_lst.end(); f_it++)
        {
            const st_Face& face = faces[*f_it];
            Fvector        v[3], n[3];
            parent.transform_tiny(v[0], pts[face.pv[0].pindex]);
            parent.transform_tiny(v[1], pts[face.pv[1].pindex]);
            parent.transform_tiny(v[2], pts[face.pv[2].pindex]);
            const Fvector2* uv[3];
            Fvector Normal;
            Normal.mknormal(v[0], v[1], v[2]);
            for (int Index = 0; Index < 3; ++Index)
            {
                if (vn.empty())
                    n[Index] = Normal;
                else
                {
                    parent.transform_dir(n[Index], vn[*f_it * 3 + Index]);
                    n[Index].normalize_safe();
                }
                const auto& Refs = mesh->References()[face.pv[Index].vmref];
                const auto Ref = std::find_if(Refs.begin(), Refs.end(), [&](const st_VMapPt& Point)
                {
                    return mesh->Maps()[Point.vmap_index].type == vmtUV;
                });
                if (Ref == Refs.end())
                    return false;
                uv[Index] = &mesh->Maps()[Ref->vmap_index].getUV(Ref->index);
            }
            extractor->AppendFace(surf, v, n, uv);
        }
        if (!bResult)
            break;
    }
    return bResult;
}

bool ESceneObjectTool::ExportBreakableObjects(SExportStreams* F)
{
    bool                bResult   = true;
    CGeomPartExtractor* extractor = 0;

    Fbox                bb;
    if (m_Objects.empty()) return true;
    if (!GetBox(bb))
        return false;

    xr_map<shared_str, CLASS_ID> Shaders;
    if (!ReadEditorShaderClasses(Shaders)) return false;
    extractor = xr_new<CGeomPartExtractor>();
    extractor->Initialize(bb, EPS_L, 2);

    UI->SetStatus("Export breakable objects...");
    // collect verts&&faces
    {
        SPBItem* pb = UI->ProgressStart(m_Objects.size(), "Prepare geometry...");
        for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); it++)
        {
            pb->Inc();
            CSceneObject* obj = dynamic_cast<CSceneObject*>(*it);
            VERIFY(obj);
            if (obj->IsStatic())
            {
                CEditableObject* O = obj->GetReference();
                const Fmatrix&   T = obj->_Transform();
                for (auto& Mesh : O->Meshes())
                    if (!build_mesh(T, obj, &Mesh, extractor, Shaders, SDKMaterial::flBreakable, FALSE))
                    {
                        bResult = false;
                        break;
                    }
            }
        }
        UI->ProgressEnd(pb);
    }
    if (bResult && !extractor->Process())
        bResult = false;
    // export parts
    if (bResult)
    {
        SBPartVec& parts = extractor->GetParts();
        SPBItem*   pb    = UI->ProgressStart(parts.size(), "Export Parts...");
        for (SBPartVecIt p_it = parts.begin(); p_it != parts.end(); p_it++)
        {
            pb->Inc();
            SBPart* P = *p_it;
            if (P->Valid())
            {
                // export visual
                string_path sn;
                xr_sprintf(sn, "meshes\\brkbl#%d.ogf", int(p_it - parts.begin()));
                xr_string fn = Builder.MakeLevelPath(sn);
                IWriter*  W  = FS.w_open(fn.c_str());
                if (!W) { bResult = false; break; }
                if (!P->Export(*W, 1))
                {
                    FS.w_close(W);
                    ELog.DlgMsg(mtError, "& Invalid breakable object.");
                    bResult = false;
                    break;
                }
                FS.w_close(W);
                // export spawn object
                {
                    xrSEFactoryManager Entity;
                    if (!Entity.CreateEntity("breakable_object") || !Entity.SetName(sn) ||
                        !SetPartTransform(Entity, *P) ||
                        !Entity.SetVisual(sn, nullptr))
                    {
                        bResult = false;
                        break;
                    }

                    if (s_draw_dbg)
                    {
                        Fmatrix MX;
                        MX.setXYZi(P->m_RefRotate);
                        MX.translate_over(P->m_RefOffset);
                        Fvector DR = {0, 0, 1};
                        MX.transform_dir(DR);
                        Tools->m_DebugDraw.AppendLine(P->m_RefOffset, Fvector().mad(P->m_RefOffset, MX.k, 1.f), 0xFF0000FF, false, false);
                    }

                    NET_Packet Packet;
                    if (!Entity.Write(Packet, true)) { bResult = false; break; }

                    F->spawn.stream.open_chunk(F->spawn.chunk++);
                    F->spawn.stream.w(Packet.B.data, Packet.B.count);
                    F->spawn.stream.close_chunk();
                }
            }
            else
            {
                bResult = false;
                ELog.Msg(mtError, "! Can't export invalid part #%d", p_it - parts.begin());
            }
        }
        UI->ProgressEnd(pb);
    }
    // clean up
    xr_delete(extractor);

    return bResult;
}

IC BOOL OrientToNorm(Fvector& local_norm, Fmatrix33& form, Fvector& hs)
{
    Fvector* ax_pointer = (Fvector*)&form;
    int      max_proj = 0, min_size = 0;
    for (u32 k = 1; k < 3; k++)
    {
        if (_abs(local_norm[k]) > _abs(local_norm[max_proj]))
            max_proj = k;
        if (hs[k] < hs[min_size])
            min_size = k;
    }
    if (min_size != max_proj)
        return FALSE;
    if (local_norm[max_proj] < 0.f)
    {
        local_norm.invert();
        ax_pointer[max_proj].invert();
        ax_pointer[(max_proj + 1) % 3].invert();
    }
    return TRUE;
}

bool ESceneObjectTool::ExportClimableObjects(SExportStreams* F)
{
    bool                bResult   = true;
    CGeomPartExtractor* extractor = 0;

    Fbox                bb;
    if (m_Objects.empty()) return true;
    if (!GetBox(bb))
        return false;

    xr_map<shared_str, CLASS_ID> Shaders;
    extractor = xr_new<CGeomPartExtractor>();
    extractor->Initialize(bb, EPS_L, INT_MAX);

    UI->SetStatus("Export climable objects...");
    // collect verts&&faces
    {
        SPBItem* pb = UI->ProgressStart(m_Objects.size(), "Prepare geometry...");
        for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); it++)
        {
            pb->Inc();
            CSceneObject* obj = dynamic_cast<CSceneObject*>(*it);
            VERIFY(obj);
            if (obj->IsStatic())
            {
                CEditableObject* O = obj->GetReference();
                const Fmatrix&   T = obj->_Transform();

                for (auto& Mesh : O->Meshes())
                    if (!build_mesh(T, obj, &Mesh, extractor, Shaders, SDKMaterial::flClimable, TRUE))
                    {
                        bResult = false;
                        break;
                    }
            }
        }
        UI->ProgressEnd(pb);
    }
    if (bResult && !extractor->Process())
        bResult = false;

    // export parts
    if (bResult)
    {
        SBPartVec& parts = extractor->GetParts();
        SPBItem*   pb    = UI->ProgressStart(parts.size(), "Export Parts...");
        for (SBPartVecIt p_it = parts.begin(); p_it != parts.end(); p_it++)
        {
            pb->Inc();
            SBPart* P = *p_it;
            if (P->Valid())
            {
                // export visual
                string_path sn;
                xr_sprintf(sn, "clmbl#%d", int(p_it - parts.begin()));

                Fvector   local_normal = {0, 0, 0};

                LPCSTR    mat_name     = NULL;
                for (SBFaceVecIt it = P->m_Faces.begin(); it != P->m_Faces.end(); it++)
                {
                    for (u32 k = 0; k < 3; k++)
                        local_normal.add((*it)->n[k]);

                    mat_name = *(*it)->surf->GameMtl;
                }

                local_normal.normalize_safe();

                // export spawn object
                {
                    xrSEFactoryManager Entity;
                    CShapeData::ShapeVec Shapes(1);
                    auto& shape = Shapes.front();
                    shape.type = CShapeData::cfBox;
                    shape.data.box.scale((P->m_BBox.max.x - P->m_BBox.min.x) * 0.5f, (P->m_BBox.max.y - P->m_BBox.min.y) * 0.5f, (P->m_BBox.max.z - P->m_BBox.min.z) * 0.5f);
                    if (!Entity.CreateEntity("climable_object") || !Entity.SetName(sn) ||
                        !Entity.AssignShapes(Shapes) || (xrGameManager::GetGame() != EGame::SHOC &&
                        !Entity.SetClimbMaterial(mat_name)))
                    {
                        bResult = false;
                        break;
                    }
                    // orientate object
                    if (!OrientToNorm(local_normal, P->m_OBB.m_rotate, P->m_OBB.m_halfsize))
                    {
                        bResult = false;
                        ELog.Msg(mtError, "& Invalid climable object found. [%3.2f, %3.2f, %3.2f]", VPUSH(P->m_RefOffset));
                    }
                    else
                    {
                        Fmatrix M;
                        M.set(P->m_OBB.m_rotate.i, P->m_OBB.m_rotate.j, P->m_OBB.m_rotate.k, P->m_OBB.m_translate);
                        M.getXYZ(P->m_RefRotate);   // не i потому что в движке так
                        if (!SetPartTransform(Entity, *P))
                        {
                            bResult = false;
                            break;
                        }
                        NET_Packet Packet;
                        if (!Entity.Write(Packet, true)) { bResult = false; break; }

                        F->spawn.stream.open_chunk(F->spawn.chunk++);
                        F->spawn.stream.w(Packet.B.data, Packet.B.count);
                        F->spawn.stream.close_chunk();

                        if (s_draw_dbg)
                        {
                            Tools->m_DebugDraw.AppendOBB(P->m_OBB);
                            M.transform_dir(local_normal);
                            Tools->m_DebugDraw.AppendLine(P->m_RefOffset, Fvector().mad(P->m_RefOffset, local_normal, 1.f));
                        }
                    }
                }
            }
            else
            {
                ELog.Msg(mtError, "& Can't export invalid part #%d", p_it - parts.begin());
            }
        }
        UI->ProgressEnd(pb);
    }
    // clean up
    xr_delete(extractor);

    return bResult;
}
