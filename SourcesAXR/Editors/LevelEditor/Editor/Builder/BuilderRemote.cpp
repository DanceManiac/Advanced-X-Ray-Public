// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/BuilderRemote.cpp
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../Entry/Sector/sector.h"
#include "../../../xrECore/Editor/EditMesh.h"
#include "../../../xrECore/Editor/ShaderNames.h"
#include "../../../ShaderEditor/SHCompilerTools.h"
#include "Builder.h"
#include "BuilderStat.h"
#include "BuilderLODs.h"
#include "../Tools/Light/ESceneLightTools.h"
#include "../../../xrECore/Editor/ImageManager.h"
#include "../../../../Layers/xrAPI/xrGameManager.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "../Utils/portalutils.h"
#include "../../../xrECore/Engine/xrGameMaterialLibraryInterface.h"
#include "../Entry/Light/ELight.h"
#include "../Entry/Glow/glow.h"
#include "../Entry/Portal/portal.h"
#include "../../../../xrEngine/xrHemisphere.h"

SceneBuilder    Builder;

bool SceneBuilder::SaveBuild()
{
    xr_string fn = MakeLevelPath("build.prj");
    IWriter* F = FS.w_open(fn.c_str());
    if (!F)
        return false;
    WriteBuild(*F, LUI->Scene.m_LevelOp.m_BuildParams, xrGameManager::GetGame() == EGame::SHOC);
    FS.w_close(F);
    return true;
}

void EScene::ExportObj(bool b_selected_only)
{
    Builder.m_save_as_object = true;
    Builder.Compile(b_selected_only);
    Builder.m_save_as_object = false;
}

const Shader_xrLCVec& SceneBuilder::CollisionShaders()
{
    if (CompilerShaders.empty())
    {
        string_path Path;
        CSHCompilerTools Tool(1);
        if (!FS.exist(Path, "$sdk_library$", "shaders_xrlc.xr") || !Tool.Load(Path))
            return CompilerShaders;
        CompilerShaders = Tool.Items();
    }
    return CompilerShaders;
}

const Shader_xrLC* SceneBuilder::CompilerShader(LPCSTR Name)
{
    if (!Name)
        return nullptr;
    for (const auto& Shader : CollisionShaders())
        if (!stricmp(Shader.Name, Name))
            return &Shader;
    return nullptr;
}

bool SceneBuilder::RenumerateSectors()
{
    m_iDefaultSectorNum = -1;

    SPBItem* pb         = UI->ProgressStart(int(LUI->Scene.ListObj(OBJCLASS_SECTOR).size()), "Renumerate sectors...");

    int      sector_num = 0;
    ObjectIt _F         = LUI->Scene.ListObj(OBJCLASS_SECTOR).begin();
    ObjectIt _E         = LUI->Scene.ListObj(OBJCLASS_SECTOR).end();
    for (; _F != _E; _F++, sector_num++)
    {
        CSector* _S      = (CSector*)(*_F);
        _S->m_sector_num = sector_num;
        if (_S->IsDefault())
            m_iDefaultSectorNum = sector_num;
        pb->Inc();
    }

    UI->ProgressEnd(pb);

    if (m_iDefaultSectorNum < 0)
        m_iDefaultSectorNum = int(LUI->Scene.ListObj(OBJCLASS_SECTOR).size());
    return true;
}

int SceneBuilder::CalculateSector(const Fvector& P, float R)
{
    ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_SECTOR).begin();
    ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_SECTOR).end();
    for (; _F != _E; _F++)
    {
        CSector* _S  = (CSector*)(*_F);
        EVisible vis = _S->Intersect(P, R);
        if ((vis == fvPartialInside) || (vis == fvFully))
            if (_S->m_sector_num != m_iDefaultSectorNum)
                return _S->m_sector_num;
    }
    return m_iDefaultSectorNum;   // по умолчанию
}

float CalcArea(const Fvector& v0, const Fvector& v1, const Fvector& v2);

BOOL SceneBuilder::BuildMesh(const Fmatrix& parent, CEditableObject* object, CEditableMesh* mesh, int sect_num, b_vertex* verts, int& vert_cnt, int& vert_it, b_face* faces, int& face_cnt, int& face_it, u32* smgroups, const Fmatrix& real_transform, CSceneObject* obj)
{
    BOOL bResult = TRUE;
    int  point_offs;
    point_offs = vert_it;   // save offset

    // fill vertices
    for (u32 pt_id = 0; pt_id < mesh->Vertices().size(); pt_id++)
    {
        if (vert_it >= vert_cnt) return FALSE;
        parent.transform_tiny(verts[vert_it++], mesh->Vertices()[pt_id]);
    }

    // ParseStaticObjects sends static and multiple-use objects only.
    auto& Materials = LUI->Scene.GetMaterials();
    for (const auto& Entry : mesh->SurfaceFaces())
    {
        const auto& face_lst = Entry.second;
        const auto& Base = object->Surfaces();
        auto Match = std::find_if(Base.begin(), Base.end(),
            [&](const CSurface& Surface) { return !stricmp(*Surface.Name, Entry.first.c_str()); });
        if (Match == Base.end() || size_t(Match - Base.begin()) >= obj->m_Surfaces.size())
            return FALSE;
        auto surf = &obj->m_Surfaces[Match - Base.begin()];
        if (surf->GameMtl == "materials\\occ")
            continue;
        int m_id  = BuildMaterial(surf, sect_num, !object->IsMUStatic());
        int gm_id = surf->GameMtl.size() ? int(Materials.GetMaterialID(*surf->GameMtl)) : -1;
        if (m_id < 0 || m_id > UINT16_MAX)
        {
            bResult = FALSE;
            break;
        }
        if (gm_id < 0 || gm_id > UINT16_MAX)
        {
            ELog.DlgMsg(mtError, "! Surface: '%s' contains bad game material.", *surf->Name);
            bResult = FALSE;
            break;
        }
        SDKMaterial* M = Materials.GetMaterialByID(gm_id);
        if (0 == M)
        {
            ELog.DlgMsg(mtError, "! Surface: '%s' contains undefined game material.", *surf->Name);
            bResult = FALSE;
            break;
        }
        if (M->Flags.is(SDKMaterial::flBreakable))
        {
            ELog.Msg(mtInformation, "~ Surface: '%s' contains breakable game material.", *surf->Name);
            continue;
        }
        if (M->Flags.is(SDKMaterial::flClimable))
        {
            ELog.Msg(mtInformation, "~ Surface: '%s' contains climable game material.", *surf->Name);
            continue;
        }
        if (M->Flags.is(SDKMaterial::flDynamic))
        {
            ELog.DlgMsg(mtError, "! Surface: '%s' contains non-static game material.", *surf->Name);
            bResult = FALSE;
            break;
        }
        u32 dwTexCnt = surf->Channels;
        if (dwTexCnt != 1)
        {
            ELog.DlgMsg(mtError, "! Surface: '%s' contains more than 1 texture refs.", *surf->Name);
            bResult = FALSE;
            break;
        }
        u32 dwInvalidFaces = 0;
        for (auto f_it = face_lst.begin(); f_it != face_lst.end(); ++f_it)
        {
            if (*f_it < 0 || size_t(*f_it) >= mesh->Faces().size())
                return FALSE;
            const auto& face = mesh->Faces()[*f_it];
            for (const auto& Corner : face.pv)
                if (Corner.pindex >= mesh->Vertices().size() || Corner.vmref >= mesh->References().size())
                    return FALSE;
            Fvector  p0, p1, p2;
            real_transform.transform_tiny(p0, mesh->Vertices()[face.pv[0].pindex]);
            real_transform.transform_tiny(p1, mesh->Vertices()[face.pv[1].pindex]);
            real_transform.transform_tiny(p2, mesh->Vertices()[face.pv[2].pindex]);

            float _a = CalcArea(p0, p1, p2);
            if (!_valid(_a) || (_a < EPS_S))
            {
                LTools->m_DebugDraw.AppendWireFace(p0, p1, p2);

                dwInvalidFaces++;
                continue;
            }
            if (face_it >= face_cnt) return FALSE;
            b_face& first_face = faces[face_it];
            {
                smgroups[face_it] = mesh->SmoothGroups().empty() ? 0u : mesh->SmoothGroups()[*f_it];
                smgroups[face_it] &= ~(1 << 3);

                first_face.dwMaterial     = (u16)m_id;
                first_face.dwMaterialGame = gm_id;
                for (int k = 0; k < 3; ++k)
                {
                    const auto& fv = face.pv[k];
                    // vertex index
                    R_ASSERT2((fv.pindex + point_offs) < vert_it, "Index out of range");
                    first_face.v[k] = fv.pindex + point_offs;
                    const auto& Refs = mesh->References()[fv.vmref];
                    auto UV = std::find_if(Refs.begin(), Refs.end(), [&](const st_VMapPt& Ref)
                    {
                        return size_t(Ref.vmap_index) < mesh->Maps().size() && mesh->Maps()[Ref.vmap_index].type == vmtUV;
                    });
                    if (UV == Refs.end())
                        return FALSE;
                    const auto& Map = mesh->Maps()[UV->vmap_index];
                    if (Map.dim != 2 || UV->index < 0 || UV->index >= Map.size())
                        return FALSE;
                    first_face.t[k].set(Map.getUV(UV->index));
                }
                ++face_it;
            }

            if (surf->Flags.is(CSurface::sf2Sided))
            {
                if (face_it >= face_cnt) return FALSE;
                b_face& second_face        = faces[face_it];
                second_face.dwMaterial     = first_face.dwMaterial;
                second_face.dwMaterialGame = first_face.dwMaterialGame;
                smgroups[face_it]          = mesh->SmoothGroups().empty() ? 0u : mesh->SmoothGroups()[*f_it];
                smgroups[face_it] |= (1 << 3);

                for (int k = 0; k < 3; ++k)
                {
                    second_face.v[k] = first_face.v[2 - k];
                    second_face.t[k] = first_face.t[2 - k];
                }
                ++face_it;
            }
        }
        if (dwInvalidFaces)
            Msg("! Object '%s' - '%s' has %d invalid face(s). Removed.", obj->RefName(), *mesh->m_Name, dwInvalidFaces);

        if (!bResult)
            break;
    }
    return bResult;
}

BOOL SceneBuilder::BuildObject(CSceneObject* obj)
{
    CEditableObject* O = obj->GetReference();
    string_path temp;
    xr_sprintf(temp, "Building object: %s", obj->GetName());
    UI->SetStatus(temp);

    Fmatrix T  = obj->_Transform();

    Fmatrix cv = Fidentity;

    if (m_save_as_object)
    {
        cv.k.z = -1.f;

        Fmatrix TM;

        TM.mul(Fmatrix().mul(cv, T), cv);
        TM.mulB_44(cv);
        T = TM;
    }

    // parse mesh data
    for (auto& Mesh : O->Meshes())
    {
        auto M = &Mesh;
        CSector* S        = PortalUtils.FindSector(obj, M);
        int      sect_num = S ? S->m_sector_num : m_iDefaultSectorNum;
        if (!BuildMesh(T, O, M, sect_num, l_verts, l_vert_cnt, l_vert_it, l_faces, l_face_cnt, l_face_it, l_smgroups, obj->_Transform(), obj))
            return FALSE;
        // fill DI vertices
        for (u32 pt_id = 0; pt_id < M->Vertices().size(); pt_id++)
        {
            Fvector        v_res1, v_res2;
            const Fvector& v_src = M->Vertices()[pt_id];

            Fvector        tmp;
            cv.transform_tiny(tmp, v_src);
            T.transform_tiny(v_res1, tmp);

            l_scene_stat->add_svert(v_res1);
        }
    }
    return TRUE;
}

static int GetModelIdx(LPCSTR model_name)
{
    int model_idx = -1;

    for (int k = 0; k < (int)Builder.l_mu_models.size(); k++)
    {
        b_mu_model& m = Builder.l_mu_models[k];
        if (0 == strcmp(m.name, model_name))
        {
            model_idx = k;
            break;
        }
    }
    return model_idx;
}

BOOL SceneBuilder::BuildMUObject(CSceneObject* obj)
{
    CEditableObject* O = obj->GetReference();
    string_path temp;
    xr_sprintf(temp, "Building object: %s", obj->GetName());
    UI->SetStatus(temp);

    if (!O || O->Meshes().empty() || obj->GetFaceCount() > INT_MAX / 2)
        return FALSE;
    int model_idx = obj->UsesSurfaceOverrides() ? -1 : GetModelIdx(obj->RefName());

    // detect sector
    CSector* S         = PortalUtils.FindSector(obj, &O->Meshes().front());
    int      sect_num  = S ? S->m_sector_num : m_iDefaultSectorNum;

    // build model
    if (-1 == model_idx || m_save_as_object)
    {
        // build LOD
        int lod_id = BuildObjectLOD(Fidentity, O, sect_num, obj->RefName());
        if (lod_id == -2)
            return FALSE;
        // build model
        model_idx = l_mu_models.size();
        l_mu_models.push_back(b_mu_model());
        b_mu_model& M = l_mu_models.back();
        M.lod_id      = (u16)lod_id;
        int vert_it = 0, face_it = 0;

        M.m_iFaceCount   = obj->GetFaceCount() * 2;
        M.m_iVertexCount = obj->GetVertexCount();
        if (xr_strlen(obj->RefName()) >= sizeof(M.name))
            return FALSE;
        xr_strcpy(M.name, obj->RefName());

        M.m_pFaces    = xr_alloc<b_face>(M.m_iFaceCount);
        M.m_pVertices = xr_alloc<b_vertex>(M.m_iVertexCount);
        M.m_smgroups  = xr_alloc<u32>(M.m_iFaceCount);
        // parse mesh data
        Fmatrix T;
        T.identity();

        if (m_save_as_object)
        {
            T          = obj->_Transform();

            Fmatrix cv = Fidentity;

            cv.k.z     = -1.f;

            Fmatrix TM;

            TM.mul(Fmatrix().mul(cv, T), cv);
            TM.mulB_44(cv);
            T = TM;
        }

        for (auto& Mesh : O->Meshes())
            if (!BuildMesh(T, O, &Mesh, sect_num, M.m_pVertices, M.m_iVertexCount, vert_it, M.m_pFaces, M.m_iFaceCount, face_it, M.m_smgroups, obj->_Transform(), obj))
                return FALSE;

        M.m_iFaceCount   = face_it;
        M.m_iVertexCount = vert_it;
    }

    l_mu_refs.push_back(b_mu_reference());
    b_mu_reference& R = l_mu_refs.back();
    R.model_index     = model_idx;
    R.transform       = obj->_Transform();
    R.flags.zero();
    R.sector      = (u16)sect_num;

    // scene statssm
    b_mu_model& M = l_mu_models[model_idx];

    for (u32 mu_vi = 0; mu_vi < (u32)M.m_iVertexCount; ++mu_vi)
        l_scene_stat->add_muvert(obj->_Transform(), M.m_pVertices[mu_vi]);

    return TRUE;
}

BOOL SceneBuilder::ParseStaticObjects(ObjectList& lst, LPCSTR prefix, bool b_selected_only)
{
    BOOL     bResult = TRUE;
    SPBItem* pb      = UI->ProgressStart(lst.size(), "Parse static objects...");
    for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
    {
        pb->Inc((*_F)->GetName());
        if (UI->NeedAbort())
        {
            bResult = FALSE;
            break;
        }
        if (b_selected_only && !(*_F)->Selected())
            continue;

        switch ((*_F)->FClassID)
        {
            case OBJCLASS_LIGHT:
                bResult = BuildLight((CLight*)(*_F));
                break;
            case OBJCLASS_GLOW:
                bResult = BuildGlow((CGlow*)(*_F));
                break;
            case OBJCLASS_PORTAL:
                l_portals.push_back(b_portal());
                BuildPortal(&l_portals.back(), (CPortal*)(*_F));
                break;
            case OBJCLASS_SCENEOBJECT:
            {
                CSceneObject* obj = (CSceneObject*)(*_F);
                if (obj->IsStatic())
                    bResult = BuildObject(obj);
                else if (obj->IsMUStatic())
                    bResult = BuildMUObject(obj);
            }
            break;

        }   // end switch
        if (!bResult)
        {
            ELog.DlgMsg(mtError, "! Failed to build object: '%s'", (*_F)->GetName());
            break;
        }
    }
    UI->ProgressEnd(pb);
    return bResult;
}

BOOL SceneBuilder::BuildLight(CLight* e)
{
    if (!e->m_Flags.is_any(ELight::flAffectStatic | ELight::flAffectDynamic))
        return FALSE;

    if (!e->GetLControlName())
    {
        ELog.Msg(mtError, "! Invalid light control name: light '%s'.", e->GetName());
        return FALSE;
    }

    b_light L{};
    L.data.type = e->m_Type;
    L.data.diffuse.mul_rgb(e->m_Color, e->m_Brightness);
    L.data.position.set(e->GetPosition());
    Fvector dir;
    dir.setHP(e->GetRotation().y, e->GetRotation().x);
    L.data.direction.set(dir);
    L.data.range                = e->m_Range;
    L.data.attenuation0         = e->m_Attenuation0;
    L.data.attenuation1         = e->m_Attenuation1;
    L.data.attenuation2         = e->m_Attenuation2;
    L.data.phi                  = e->m_Cone;

    L.controller_ID             = BuildLightControl(e->GetLControlName());   // BuildLightControl(LCONTROL_STATIC);

    if (L.controller_ID == u32(-1))
        return FALSE;
    svector<u16, 16> sectors;
    svector<u16, 16>* lpSectors = nullptr;
    if (e->m_Flags.is(ELight::flAffectDynamic))
    {
        lpSectors     = &sectors;
        Fvector pos   = e->GetPosition();
        float&  range = e->m_Range;
        if (!LUI->Scene.ListObj(OBJCLASS_SECTOR).empty())
        {
            // test fully and partial inside
            ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_SECTOR).begin();
            ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_SECTOR).end();
            for (; _F != _E; _F++)
            {
                if (sectors.size() >= 16)
                    break;
                CSector* _S  = (CSector*)(*_F);
                EVisible vis = _S->Intersect(pos, range);
                if ((vis == fvPartialInside) || (vis == fvFully))
                    sectors.push_back((u16)_S->m_sector_num);
            }
            // test partial outside
            _F = LUI->Scene.ListObj(OBJCLASS_SECTOR).begin();
            for (; _F != _E; _F++)
            {
                if (sectors.size() >= 16)
                    break;
                CSector* _S  = (CSector*)(*_F);
                EVisible vis = _S->Intersect(pos, range);
                if (vis == fvPartialOutside)
                    sectors.push_back((u16)_S->m_sector_num);
            }
            if (sectors.empty())
                return FALSE;
        }
        else
        {
            sectors.push_back((u16)m_iDefaultSectorNum);
        }
    }

    switch (e->m_Type)
    {
        case ELight::ltSpot:
        case ELight::ltPoint:
            return BuildPointLight(&L, e->m_Flags, lpSectors, e->m_FuzzyData ? &e->m_FuzzyData->m_Positions : 0, &e->_Transform());
        default:
            Msg("! Invalid light type: %u", e->m_Type);
            return FALSE;
    }
}

//------------------------------------------------------------------------------
// Glow build functions
//------------------------------------------------------------------------------
BOOL SceneBuilder::BuildGlow(CGlow* e)
{
    l_glows.push_back(b_glow());
    b_glow&    b = l_glows.back();
    // material
    b_material mtl;
    ZeroMemory(&mtl, sizeof(mtl));
    int mtl_idx;
    VERIFY(e->m_ShaderName.size());
    mtl.surfidx     = (u16)BuildTexture(*e->m_TexName);
    mtl.shader      = (u16)BuildShader(*e->m_ShaderName);
    mtl.sector      = (u16)CalculateSector(e->GetPosition(), e->m_fRadius);
    mtl.shader_xrlc = -1;
    if ((u16(-1) == mtl.surfidx) || (u16(-1) == mtl.shader))
        return FALSE;

    mtl_idx = FindInMaterials(&mtl);
    if (mtl_idx < 0)
    {
        l_materials.push_back(mtl);
        mtl_idx = l_materials.size() - 1;
    }

    // fill params
    b.P.set(e->GetPosition());
    b.size       = e->m_fRadius;
    b.dwMaterial = mtl_idx;
    b.flags      = e->m_Flags.is(CGlow::gfFixedSize) ? 0x01 : 0x00;   // 0x01 - non scalable
    return TRUE;
}

//------------------------------------------------------------------------------
// Portal build functions
//------------------------------------------------------------------------------
void SceneBuilder::BuildPortal(b_portal* b, CPortal* e)
{
    b->sector_front = (u16)e->m_SectorFront->m_sector_num;
    b->sector_back  = (u16)e->m_SectorBack->m_sector_num;
    b->vertices.resize(e->m_SimplifyVertices.size());
    CopyMemory(b->vertices.begin(), e->m_SimplifyVertices.data(), e->m_SimplifyVertices.size() * sizeof(Fvector));
}

//------------------------------------------------------------------------------
// shader build functions
//------------------------------------------------------------------------------
bool SceneBuilder::SaveBuildAsObject()
{
    string_path tmp, tex_path, tex_name;
    xr_string fn, fn_material;

    if (!EFS.GetSaveName("$import$", fn))
        return false;

    fn          = EFS.ChangeFileExt(fn, ".obj");
    fn_material = EFS.ChangeFileExt(fn, ".mtl");

    IWriter* Fm = FS.w_open(fn_material.c_str());

    if (!Fm)
        return false;
    for (u32 i = 0; i < l_materials.size(); ++i)
    {
        b_material&     m = l_materials[i];
        b_texture_real& t = l_textures[m.surfidx];
        _splitpath(t.name, 0, tex_path, tex_name, 0);

        xr_sprintf(tmp, "newmtl %s", tex_name);
        Fm->w_string(tmp);
        Fm->w_string("Ka  0 0 0");
        Fm->w_string("Kd  1 1 1");
        Fm->w_string("Ks  0 0 0");

        string_path Path;
        FS.update_path(Path, "$sdk_textures$", t.name);
        xr_sprintf(tmp, "map_Kd %s.tga", Path);
        Fm->w_string(tmp);
    }
    FS.w_close(Fm);

    IWriter*      F = FS.w_open(fn.c_str());
    if (!F)
        return false;
    CMemoryWriter tmpFaces;

    // writ comment
    F->w_string("# This file uses meters as units for non-parametric coordinates.");
    _splitpath(fn.c_str(), 0, 0, tex_name, 0);
    xr_sprintf(tmp, "mtllib %s.mtl", tex_name);
    F->w_string(tmp);

    F->w_string("g default");

    // vertices
    u32 idx;
    u32 total_vertices = 0;
    u32 total_tcs      = 0;
    for (idx = 0; idx < l_vert_it; ++idx)
    {
        const b_vertex& it = l_verts[idx];
        xr_sprintf(tmp, "v %f %f %f", it.x * 100.0f, it.y * 100.0f, it.z * 100.0f);
        F->w_string(tmp);
    }

    // TC-s
    for (idx = 0; idx < l_face_it; ++idx)
    {
        const b_face& it = l_faces[idx];
        xr_sprintf(tmp, "vt %f %f", it.t[0].x,  (1.f - it.t[0].y));
        tmpFaces.w_string(tmp);
        xr_sprintf(tmp, "vt %f %f", it.t[1].x,  (1.f - it.t[1].y));
        tmpFaces.w_string(tmp);
        xr_sprintf(tmp, "vt %f %f", it.t[2].x,  (1.f - it.t[2].y));
        tmpFaces.w_string(tmp);
    }
    total_tcs += idx * 3;

    // faces
    b_texture_real* last_texture = NULL;
    for (idx = 0; idx < l_face_it; ++idx)
    {
        const b_face&   it = l_faces[idx];

        b_material&     m  = l_materials[it.dwMaterial];
        b_texture_real& t  = l_textures[m.surfidx];
        if (last_texture != &t)
        {
            _splitpath(t.name, 0, 0, tex_name, 0);
            xr_sprintf(tmp, "usemtl %s", tex_name);
            tmpFaces.w_string(tmp);
            last_texture = &t;
        }

        xr_sprintf(tmp, "f %d/%d %d/%d %d/%d", it.v[0] + 1, idx * 3 + 1, it.v[1] + 1, idx * 3 + 2, it.v[2] + 1, idx * 3 + 3);
        tmpFaces.w_string(tmp);
    }
    total_vertices += l_vert_it;

    for (idx = 0; idx < l_mu_models.size(); ++idx)
    {
        const b_mu_model& m = l_mu_models[idx];

        for (u32 vi = 0; vi < m.m_iVertexCount; ++vi)
        {
            const b_vertex& it = m.m_pVertices[vi];
            xr_sprintf(tmp, "v %f %f %f", it.x * 100.0f, it.y * 100.0f, it.z * 100.0f);
            F->w_string(tmp);
        }
        // TC-s
        for (u32 fi = 0; fi < m.m_iFaceCount; ++fi)
        {
            const b_face& it = m.m_pFaces[fi];
            xr_sprintf(tmp, "vt %f %f", it.t[0].x,  (1.f - it.t[0].y));
            tmpFaces.w_string(tmp);
            xr_sprintf(tmp, "vt %f %f", it.t[1].x,  (1.f - it.t[1].y));
            tmpFaces.w_string(tmp);
            xr_sprintf(tmp, "vt %f %f", it.t[2].x,  (1.f - it.t[2].y));
            tmpFaces.w_string(tmp);
        }
        // faces
        for (int fi = 0; fi < m.m_iFaceCount; ++fi)
        {
            const b_face&   it = m.m_pFaces[fi];

            b_material&     m  = l_materials[it.dwMaterial];
            b_texture_real& t  = l_textures[m.surfidx];
            if (last_texture != &t)
            {
                _splitpath(t.name, 0, 0, tex_name, 0);
                xr_sprintf(tmp, "usemtl %s", tex_name);
                tmpFaces.w_string(tmp);
                last_texture = &t;
            }
            xr_sprintf(tmp, "f %d/%d %d/%d %d/%d", it.v[0] + 1 + total_vertices, fi * 3 + 1 + total_tcs, it.v[1] + 1 + total_vertices, fi * 3 + 2 + total_tcs, it.v[2] + 1 + total_vertices, fi * 3 + 3 + total_tcs);

            tmpFaces.w_string(tmp);
        }
        total_tcs += m.m_iFaceCount * 3;
        total_vertices += m.m_iVertexCount;
    }
    F->w(tmpFaces.pointer(), tmpFaces.size());

    FS.w_close(F);
    return true;
}

BOOL SceneBuilder::CompileStatic(bool b_selected_only)
{
    ObjClassID cls = LTools->CurrentClassID();
    if (cls == OBJCLASS_DUMMY)
        return FALSE;
    ESceneToolBase* pCurrentTool = LUI->Scene.GetTool(cls);

    if (b_selected_only && !pCurrentTool)
        return FALSE;
    const auto& Options = LUI->Scene.m_LevelOp;
    auto lt = dynamic_cast<ESceneLightTool*>(LUI->Scene.GetTool(OBJCLASS_LIGHT));
    auto Hemi = lt ? lt->FindLightControl(lt->m_HemiControl) : nullptr;
    if (!Hemi || !Hemi->name.size() || Hemi->name.size() >= sizeof(string64) ||
        Options.m_LightHemiQuality > 3 || Options.m_LightSunQuality > 5)
        return FALSE;
    BOOL bResult = TRUE;

    Clear();

    auto t_it  = LUI->Scene.FirstTool();
    auto t_end = LUI->Scene.LastTool();

    int objcount = LUI->Scene.ObjCount();
    if (objcount <= 0)
        return FALSE;
    if (b_selected_only)
    {
        if (pCurrentTool)
            pCurrentTool->CompileStaticStart();
    }
    else
    {
        for (; t_it != t_end; ++t_it)
        {
            ESceneToolBase* mt = t_it->second;
            if (mt)
                mt->CompileStaticStart();
        }
    }

    // compute vertex/face count
    l_vert_cnt = 0;
    l_face_cnt = 0;
    l_vert_it  = 0;
    l_face_it  = 0;

    if (b_selected_only)
    {
        if (pCurrentTool)
            pCurrentTool->GetStaticDesc(l_vert_cnt, l_face_cnt, b_selected_only, false);
    }
    else
    {
        t_it  = LUI->Scene.FirstTool();
        t_end = LUI->Scene.LastTool();
        for (; t_it != t_end; ++t_it)
        {
            ESceneToolBase* mt = t_it->second;
            if (mt)
                mt->GetStaticDesc(l_vert_cnt, l_face_cnt, b_selected_only, false);
        }
    }
    if (l_face_cnt < 0 || l_vert_cnt < 0 || l_face_cnt > INT_MAX / 2)
        bResult = FALSE;
    if (bResult)
    {
        // Counts in AXR exclude reversed faces on double-sided surfaces.
        l_face_cnt *= 2;
        l_faces                    = xr_alloc<b_face>(l_face_cnt);
        l_smgroups                 = xr_alloc<u32>(l_face_cnt);
        l_verts                    = xr_alloc<b_vertex>(l_vert_cnt);

        l_scene_stat               = xr_new<CSceneStat>(m_LevelBox);

        // make hemisphere
        LPCSTR h_control = *Hemi->name;
        BuildHemiLights(LUI->Scene.m_LevelOp.m_LightHemiQuality, h_control);
        if (0 != strcmp(LCONTROL_HEMI, h_control))
            BuildHemiLights(LUI->Scene.m_LevelOp.m_LightHemiQuality, LCONTROL_HEMI);
        // make sun
        BuildSun(LUI->Scene.m_LevelOp.m_LightSunQuality, LUI->Scene.m_LevelOp.m_LightSunDispersion, lt->m_SunShadowDir);
        // parse scene
        SPBItem* pb = UI->ProgressStart(LUI->Scene.ObjCount(), "Parse scene objects...");

        if (b_selected_only)
        {
            if (pCurrentTool)
                if (!pCurrentTool->ExportStatic(this, b_selected_only))
                {
                    bResult = FALSE;
                }
        }
        else
        {
            t_it  = LUI->Scene.FirstTool();
            t_end = LUI->Scene.LastTool();
            for (; t_it != t_end; ++t_it)
            {
                ESceneToolBase* mt = t_it->second;
                if (mt)
                    if (!mt->ExportStatic(this, b_selected_only))
                    {
                        bResult = FALSE;
                        break;
                    }
            }
        }
        UI->ProgressEnd(pb);
        // process lods
        if (bResult && !l_lods.empty())
        {
            SPBItem*        pb = UI->ProgressStart(l_lods.size() * 2, "Merge LOD textures...");
            Fvector2Vec     offsets;
            Fvector2Vec     scales;
            boolVec         rotated;
            U32Vec          remap;
            SSimpleImageVec images;
            for (int k = 0; k < (int)l_lods.size(); ++k)
            {
                images.push_back(SSimpleImage());
                SSimpleImage& I = images.back();
                I.name          = l_lods[k].lod_name;
                I.layers.push_back(l_lods[k].data);
                I.layers.push_back(l_lods[k].ndata);
                I.w = LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT;
                I.h = LOD_IMAGE_SIZE;
                pb->Inc();
            }

            SSimpleImage merged_image;
            xr_string    fn_color  = EFS.ChangeFileExt(MakeLevelPath(LEVEL_LODS_TEX_NAME).c_str(), ".dds").c_str();
            xr_string    fn_normal = EFS.ChangeFileExt(MakeLevelPath(LEVEL_LODS_NRM_NAME).c_str(), ".dds").c_str();
            if (1 == ImageLib.CreateMergedTexture(2, images, merged_image, 512, 8192, 64, 8192, offsets, scales, rotated, remap))
            {
                // all right, make texture
                if (!ImageLib.WriteAtlas(fn_color.c_str(), merged_image.layers[0], merged_image.w, merged_image.h, STextureParams::tfRGBA) ||
                    !ImageLib.WriteAtlas(fn_normal.c_str(), merged_image.layers[1], merged_image.w, merged_image.h, STextureParams::tfRGBA))
                    bResult = FALSE;
                for (int k = 0; k < (int)l_lods.size(); k++)
                {
                    e_b_lod& l = l_lods[k];
                    for (u32 f = 0; f < 8; f++)
                    {
                        for (u32 t = 0; t < 4; t++)
                        {
                            Fvector2& uv = l.lod.faces[f].t[t];
                            u32       id = remap[k];
                            ImageLib.MergedTextureRemapUV(uv.x, uv.y, uv.x, uv.y, offsets[id], scales[id], rotated[id]);
                        }
                    }
                    pb->Inc();
                }
            }
            else
            {
                ELog.DlgMsg(mtError, "! Failed to build merged LOD texture. Merged texture more than [8192x8192].");
                bResult = FALSE;
            }
            UI->ProgressEnd(pb);
        }

        // save build
        if (bResult && !UI->NeedAbort())
        {
            if (m_save_as_object)
                bResult = SaveBuildAsObject();
            else
                bResult = SaveBuild();
        }
        else
            bResult = FALSE;
    }

    if (b_selected_only)
    {
        if (pCurrentTool)
            pCurrentTool->CompileStaticEnd();
    }
    else
    {
        t_it  = LUI->Scene.FirstTool();
        t_end = LUI->Scene.LastTool();
        for (; t_it != t_end; ++t_it)
        {
            ESceneToolBase* mt = t_it->second;
            if (mt)
                mt->CompileStaticEnd();
        }
    }
    return bResult;
}

int SceneBuilder::FindInShaders(b_shader* s)
{
    for (u32 i = 0; i < l_shaders.size(); i++)
        if (strcmp(l_shaders[i].name, s->name) == 0)
            return i;
    return -1;
}

int SceneBuilder::BuildShader(const char* s)
{
    b_shader sh;
    if (!s || !*s || strlen(s) >= sizeof(sh.name))
        return -1;
    xr_strcpy(sh.name, s);
    int sh_id = FindInShaders(&sh);
    if (sh_id < 0)
    {
        if (EngineShaders.empty())
            ReadEditorShaderNames(EngineShaders);
        if (std::find(EngineShaders.begin(), EngineShaders.end(), shared_str(sh.name)) == EngineShaders.end())
        {
            Msg("! Can't find engine shader: %s", sh.name);
            return -1;
        }
        if (l_shaders.size() >= 0xffff)
            return -1;
        l_shaders.push_back(sh);
        return l_shaders.size() - 1;
    }
    return sh_id;
}

int SceneBuilder::FindInShadersXRLC(b_shader* s)
{
    for (u32 i = 0; i < l_shaders_xrlc.size(); i++)
        if (strcmp(l_shaders_xrlc[i].name, s->name) == 0)
            return i;
    return -1;
}

int SceneBuilder::BuildShaderXRLC(const char* s)
{
    b_shader sh;
    if (!s || !*s || strlen(s) >= sizeof(sh.name))
        return -1;
    xr_strcpy(sh.name, s);
    int sh_id = FindInShadersXRLC(&sh);
    if (sh_id < 0)
    {
        if (!CompilerShader(sh.name))
        {
            Msg("! Can't find compiler shader: %s", sh.name);
            return -1;
        }
        if (l_shaders_xrlc.size() >= 0xffff)
            return -1;
        l_shaders_xrlc.push_back(sh);
        return l_shaders_xrlc.size() - 1;
    }
    return sh_id;
}

int SceneBuilder::FindInTextures(const char* name)
{
    for (u32 i = 0; i < l_textures.size(); i++)
        if (stricmp(l_textures[i].name, name) == 0)
            return i;
    return -1;
}

int SceneBuilder::BuildTexture(const char* name)
{
    if (!(name && name[0]))
    {
        Msg("! Invalid texture name found.");
        return -1;
    }
    int tex_idx = FindInTextures(name);
    if (tex_idx < 0)
    {
        b_texture_real tex;
        ZeroMemory(&tex, sizeof(tex));
        if (strlen(name) >= sizeof(tex.name))
            return -1;
        xr_strcpy(tex.name, name);
        if (l_textures.size() >= 0xffff)
            return -1;
        l_textures.push_back(tex);
        tex_idx = l_textures.size() - 1;
    }
    return tex_idx;
}

int SceneBuilder::FindInMaterials(b_material* m)
{
    for (u32 i = 0; i < l_materials.size(); i++)
    {
        if ((l_materials[i].surfidx == m->surfidx) && (l_materials[i].shader == m->shader) && (l_materials[i].shader_xrlc == m->shader_xrlc) && (l_materials[i].sector == m->sector))
            return i;
    }
    return -1;
}

int SceneBuilder::BuildMaterial(CSurface* surf, int sector_num, bool allow_draft)
{
    return BuildMaterial(*surf->Shader, *surf->ShaderXRLC, *surf->Texture, surf->Channels, sector_num, allow_draft);
}

int SceneBuilder::BuildMaterial(LPCSTR esh_name, LPCSTR csh_name, LPCSTR tx_name, u32 tx_cnt, int sector_num, bool allow_draft)
{
    b_material mtl;
    ZeroMemory(&mtl, sizeof(mtl));
    if (sector_num < 0 || sector_num >= 0xffff || !csh_name || !*csh_name)
        return -1;
    int mtl_idx;
    if (tx_cnt != 1)
        return -1;

    if (allow_draft && (LUI->Scene.m_LevelOp.m_BuildParams.m_quality == ebqDraft))
    {
        const Shader_xrLC* c_sh = CompilerShader(csh_name);
        if (!c_sh)
            return -1;
        if (c_sh->flags.bRendering)
        {
            mtl.shader      = (u16)BuildShader("def_shaders\\def_vertex");
            mtl.shader_xrlc = (u16)BuildShaderXRLC("def_shaders\\def_vertex");
        }
        else
        {
            mtl.shader      = (u16)BuildShader(esh_name);
            mtl.shader_xrlc = (u16)BuildShaderXRLC(csh_name);
        }
    }
    else
    {
        mtl.shader      = (u16)BuildShader(esh_name);
        mtl.shader_xrlc = (u16)BuildShaderXRLC(csh_name);
    }
    mtl.sector  = (u16)sector_num;
    mtl.surfidx = (u16)BuildTexture(tx_name);
    if ((u16(-1) == mtl.shader) || (u16(-1) == mtl.shader_xrlc) || (u16(-1) == mtl.surfidx))
        return -1;

    mtl_idx = FindInMaterials(&mtl);
    if (mtl_idx < 0)
    {
        if (l_materials.size() >= 0xffff)
            return -1;
        l_materials.push_back(mtl);
        mtl_idx = l_materials.size() - 1;
    }
    return mtl_idx;
}
