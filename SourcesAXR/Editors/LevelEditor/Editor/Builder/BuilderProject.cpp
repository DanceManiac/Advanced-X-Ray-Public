// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/BuilderRemote.cpp
#include "../../../../xrCore/xrCore.h"
#include "../../../../xrEngine/xrLevel.h"
#include "../../Scene/LevelOptions.h"
#include "Builder.h"
#include "BuilderStat.h"
#include "../Entry/Light/LightDefs.h"
#ifndef ECORE_API
#define ECORE_API
#endif
#include "../../../../xrEngine/xrHemisphere.h"

int SceneBuilder::BuildLightControl(LPCSTR name)
{
    if (!name || xr_strlen(name) >= sizeof(string64))
        return -1;
    for (u32 k = 0; k < l_light_control.size(); k++)
    {
        sb_light_control& b = l_light_control[k];
        if (0 == strcmp(b.name, name))
            return k;
    }
    l_light_control.push_back(sb_light_control());
    sb_light_control& b = l_light_control.back();
    xr_strcpy(b.name, name);
    return l_light_control.size() - 1;
}

struct SHemiData
{
    SceneBuilder::BLVec*      dest;
    SceneBuilder::SBuildLight T;
};
void hemi_callback(float x, float y, float z, float E, LPVOID P)
{
    SHemiData* H = (SHemiData*)P;
    H->T.energy  = E;
    H->T.light.direction.set(x, y, z);
    H->dest->push_back(H->T);
}
void SceneBuilder::BuildHemiLights(u8 quality, LPCSTR lcontrol)
{
    if (quality > 3 || !lcontrol || xr_strlen(lcontrol) >= sizeof(string64))
        return;
    BLVec  dest;
    Flight RL{};
    // set def params
    RL.type = ELight::ltDirect;
    RL.diffuse.set(1.f, 1.f, 1.f, 1.f);
    if (quality)
    {
        SHemiData h_data;
        h_data.dest    = &dest;
        h_data.T.light = RL;
        xrHemisphereBuild(quality, 2.f, hemi_callback, &h_data);   //. hack
        int control_ID = BuildLightControl(lcontrol);
        for (BLIt it = dest.begin(); it != dest.end(); it++)
        {
            l_light_static.push_back(b_light_static());
            b_light_static& sl = l_light_static.back();
            sl.controller_ID   = control_ID;
            sl.data            = it->light;
            sl.data.mul(it->energy);
        }
    }
    else
    {
        int control_ID = BuildLightControl(lcontrol);
        l_light_static.push_back(b_light_static());
        b_light_static& sl = l_light_static.back();
        sl.controller_ID   = control_ID;
        sl.data.type       = ELight::ltDirect;
        sl.data.diffuse.set(1.f, 1.f, 1.f, 1.f);
        sl.data.direction.set(0.f, -1.f, 0.f);
    }
}
BOOL SceneBuilder::BuildSun(u8 quality, float dispersion, Fvector2 dir)
{
    if (quality > 5)
        return FALSE;
    int controller_ID = BuildLightControl(LCONTROL_SUN);
    // static
    // soft light
    int samples;
    switch (quality)
    {
        case 0:
            samples = 1;
            break;
        case 1:
            samples = 3;
            break;
        case 2:
            samples = 4;
            break;
        case 3:
            samples = 7;
            break;
        case 4:
            samples = 14;
            break;
        case 5:
            samples = 22;
            break;
        default:
            Msg("! Invalid sun quality: %u", quality);
            return FALSE;
    }

    Fcolor color;
    color.set(1.f, 1.f, 1.f, 1.f);
    float sample_energy = 1.f / float(samples * samples);
    color.mul_rgb(sample_energy);

    if (samples > 1)
    {
        float disp = deg2rad(dispersion);   // dispersion of sun
        float da   = disp / float(samples - 1);
        float mn_x = dir.x - disp / 2;
        float mn_y = dir.y - disp / 2;
        for (int x = 0; x < samples; x++)
        {
            float fx = mn_x + x * da;
            for (int y = 0; y < samples; y++)
            {
                float fy = mn_y + y * da;
                l_light_static.push_back(b_light_static());
                b_light_static& sl = l_light_static.back();
                sl.controller_ID   = controller_ID;
                sl.data.type       = ELight::ltDirect;
                sl.data.position.set(0, 0, 0);
                sl.data.diffuse.set(color);
                sl.data.direction.setHP(fy, fx);
            }
        }
    }
    else
    {
        l_light_static.push_back(b_light_static());
        b_light_static& sl = l_light_static.back();
        sl.controller_ID = controller_ID;
        sl.data.type = ELight::ltDirect;
        sl.data.position.set(0, 0, 0);
        sl.data.diffuse.set(color);
        sl.data.direction.setHP(dir.y, dir.x);
    }

    // dynamic
    {
        l_light_dynamic.push_back(b_light_dynamic());
        b_light_dynamic& dl = l_light_dynamic.back();
        dl.controller_ID    = controller_ID;
        dl.data.type        = ELight::ltDirect;
        dl.data.position.set(0, 0, 0);
        dl.data.diffuse.set(1.f, 1.f, 1.f, 1.f);
        dl.data.direction.setHP(dir.y, dir.x);
    }

    return TRUE;
}

BOOL SceneBuilder::BuildPointLight(b_light* b, const Flags32& usage, svector<WORD, 16>* sectors, FvectorVec* soft_points, const Fmatrix* soft_transform)
{
    if (!b || (usage.is(ELight::flAffectDynamic) && !sectors) ||
        (soft_points && !soft_points->empty() && !soft_transform))
        return FALSE;
    if (usage.is(ELight::flAffectStatic))
    {
        if (soft_points && !soft_points->empty())
        {
            R_ASSERT(soft_transform);
            // make soft light
            Fcolor color = b->data.diffuse;
            color.normalize_rgb(b->data.diffuse);
            float sample_energy = (b->data.diffuse.magnitude_rgb()) / float(soft_points->size());
            color.mul_rgb(sample_energy);

            for (u32 k = 0; k < soft_points->size(); k++)
            {
                l_light_static.push_back(b_light_static());
                b_light_static& sl = l_light_static.back();
                sl.controller_ID   = b->controller_ID;
                sl.data            = b->data;
                sl.data.diffuse.set(color);
                soft_transform->transform_tiny(sl.data.position, (*soft_points)[k]);
            }
        }
        else
        {
            // make single light
            l_light_static.push_back(b_light_static());
            b_light_static& sl = l_light_static.back();
            sl.controller_ID   = b->controller_ID;
            sl.data            = b->data;
        }
    }
    if (usage.is(ELight::flAffectDynamic))
    {
        R_ASSERT(sectors);
        l_light_dynamic.push_back(b_light_dynamic());
        b_light_dynamic& dl = l_light_dynamic.back();
        dl.controller_ID    = b->controller_ID;
        dl.data             = b->data;
        dl.sectors          = *sectors;
    }

    return TRUE;
}



SceneBuilder::SceneBuilder()
{
    m_iDefaultSectorNum = 0;
    l_scene_stat        = 0;
    l_verts             = 0;
    l_faces             = 0;
    l_smgroups          = 0;
    l_vert_cnt          = 0;
    l_face_cnt          = 0;
    l_vert_it           = 0;
    l_face_it           = 0;
    object_for_render   = 0;
    m_save_as_object    = false;
}

SceneBuilder::~SceneBuilder()
{
    Clear();
}

void SceneBuilder::Clear()
{
    object_for_render = 0;
    l_vert_cnt        = 0;
    l_face_cnt        = 0;
    l_vert_it         = 0;
    l_face_it         = 0;
    xr_free(l_verts);
    xr_free(l_faces);
    xr_free(l_smgroups);

    for (int k = 0; k < (int)l_mu_models.size(); k++)
    {
        b_mu_model& m = l_mu_models[k];
        xr_free(m.m_pVertices);
        xr_free(m.m_pFaces);
        xr_free(m.m_smgroups);
    }
    l_mu_models.clear();
    l_mu_refs.clear();
    l_lods.clear();
    l_light_static.clear();
    l_light_dynamic.clear();
    l_light_control.clear();
    l_textures.clear();
    l_shaders.clear();
    l_shaders_xrlc.clear();
    l_materials.clear();
    l_vnormals.clear();
    l_glows.clear();
    l_portals.clear();
    l_light_keys.clear();
    xr_delete(l_scene_stat);
}

void SceneBuilder::WriteBuild(IWriter& Stream, const b_params& Options, bool SoC) const
{
    IWriter* F = &Stream;
    F->open_chunk(EB_Version);
    if (SoC)
        F->w_u32(XRCL_CURRENT_VERSION - 1);
    else
        F->w_u32(XRCL_CURRENT_VERSION);
    F->close_chunk();

    F->open_chunk(EB_Parameters);
    F->w(&Options, sizeof(b_params));
    F->close_chunk();

    F->open_chunk(EB_Vertices);
    if (l_vert_it)
        F->w(l_verts, sizeof(b_vertex) * l_vert_it);   //. l_vert_cnt
    F->close_chunk();

    F->open_chunk(EB_Faces);
    if (l_face_it)
        F->w(l_faces, sizeof(b_face) * l_face_it);   //. l_face_cnt
    F->close_chunk();

    if (!SoC)
    {
        F->open_chunk(EB_SmoothGroups);
        if (l_face_it)
            F->w(l_smgroups, sizeof(u32) * l_face_it);   //. l_face_cnt
        F->close_chunk();
    }

    F->open_chunk(EB_Materials);
    if (!l_materials.empty())
        F->w(l_materials.data(), sizeof(b_material) * l_materials.size());
    F->close_chunk();

    F->open_chunk(EB_Shaders_Render);
    if (!l_shaders.empty())
        F->w(l_shaders.data(), sizeof(b_shader) * l_shaders.size());
    F->close_chunk();

    F->open_chunk(EB_Shaders_Compile);
    if (!l_shaders_xrlc.empty())
        F->w(l_shaders_xrlc.data(), sizeof(b_shader) * l_shaders_xrlc.size());
    F->close_chunk();

    F->open_chunk(EB_Textures);
    if (!l_textures.empty())
        F->w(l_textures.data(), sizeof(b_texture_real) * l_textures.size());
    F->close_chunk();

    F->open_chunk(EB_Glows);
    if (!l_glows.empty())
        F->w(l_glows.data(), sizeof(b_glow) * l_glows.size());
    F->close_chunk();

    F->open_chunk(EB_Portals);
    if (!l_portals.empty())
        F->w(l_portals.data(), sizeof(b_portal) * l_portals.size());
    F->close_chunk();

    F->open_chunk(EB_Light_control);
    for (auto lc_it = l_light_control.begin(); lc_it != l_light_control.end(); lc_it++)
    {
        F->w(lc_it->name, sizeof(lc_it->name));
        F->w_u32(lc_it->data.size());
        if (!lc_it->data.empty())
            F->w(lc_it->data.data(), sizeof(u32) * lc_it->data.size());
    }
    F->close_chunk();

    F->open_chunk(EB_Light_static);
    if (!l_light_static.empty())
        F->w(l_light_static.data(), sizeof(b_light_static) * l_light_static.size());
    F->close_chunk();

    F->open_chunk(EB_Light_dynamic);
    if (!l_light_dynamic.empty())
        F->w(l_light_dynamic.data(), sizeof(b_light_dynamic) * l_light_dynamic.size());
    F->close_chunk();

    F->open_chunk(EB_LOD_models);
    for (int k = 0; k < (int)l_lods.size(); ++k)
        F->w(&l_lods[k].lod, sizeof(b_lod));
    F->close_chunk();

    F->open_chunk(EB_MU_models);

    for (int k = 0; k < (int)l_mu_models.size(); ++k)
    {
        const b_mu_model& m = l_mu_models[k];
        // name
        F->w_stringZ(m.name);
        // vertices
        F->w_u32(m.m_iVertexCount);
        F->w(m.m_pVertices, sizeof(b_vertex) * m.m_iVertexCount);
        // faces
        F->w_u32(m.m_iFaceCount);
        F->w(m.m_pFaces, sizeof(b_face) * m.m_iFaceCount);
        // lod_id
        F->w_u16(m.lod_id);

        if (!SoC)
            F->w(m.m_smgroups, sizeof(int) * m.m_iFaceCount);
    }
    F->close_chunk();

    F->open_chunk(EB_MU_refs);
    if (!l_mu_refs.empty())
        F->w(l_mu_refs.data(), sizeof(b_mu_reference) * l_mu_refs.size());
    F->close_chunk();
}

BOOL SceneBuilder::BuildSceneStat()
{
    xr_string dest_name = MakeLevelPath("level_stat");
    return l_scene_stat && l_scene_stat->flush(dest_name.c_str());
}
