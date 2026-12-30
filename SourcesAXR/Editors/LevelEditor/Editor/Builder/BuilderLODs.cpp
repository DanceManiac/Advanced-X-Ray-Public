// Roman-n/HybridXRay e9e52c53, BuilderLODs.cpp and EditObjectEditor.cpp
#include "../UI_LevelMain.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "../../../xrECore/Editor/ImageManager.h"
#include "Builder.h"
#include "BuilderLODs.h"

const float     tex_w      = LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE;
const float     tex_h      = 1 * LOD_IMAGE_SIZE;
const float     half_p_x   = 0.5f * (1.f / tex_w);
const float     half_p_y   = 0.5f * (1.f / tex_h);
const float     offs_x     = 1.f / tex_w;
const float     offs_y     = 1.f / tex_h;

static Fvector  LOD_pos[4] = {{-1.0f + offs_x, 1.0f - offs_y, 0.0f}, {1.0f - offs_x, 1.0f - offs_y, 0.0f}, {1.0f - offs_x, -1.0f + offs_y, 0.0f}, {-1.0f + offs_x, -1.0f + offs_y, 0.0f}};
IC static void CalculateLODTC(int frame, int w_cnt, int h_cnt, Fvector2& lt, Fvector2& rb)
{
    Fvector2 ts;
    ts.set(1.f / (float)w_cnt, 1.f / (float)h_cnt);
    lt.x = (frame % w_cnt + 0) * ts.x + half_p_x;
    lt.y = (frame / w_cnt + 0) * ts.y + half_p_y;
    rb.x = (frame % w_cnt + 1) * ts.x - half_p_x;
    rb.y = (frame / w_cnt + 1) * ts.y - half_p_y;
}

static void GetLODFrame(const CEditableObject& Object, int frame, Fvector p[4], Fvector2 t[4], const Fmatrix* parent)
{
    R_ASSERT(Object.HasFlag(CEditableObject::eoUsingLOD));
    Fvector P, S;
    Object.GetBox().get_CD(P, S);
    float   r = _max(S.x, S.z);   // sqrtf(S.x*S.x+S.z*S.z);
    Fmatrix T, matrix, rot;
    T.scale(r, S.y, r);
    T.translate_over(P);
    if (parent)
        T.mulA_43(*parent);

    float angle = frame * (PI_MUL_2 / float(LOD_SAMPLE_COUNT));
    rot.rotateY(-angle);
    matrix.mul(T, rot);
    Fvector2 lt, rb;
    CalculateLODTC(frame, LOD_SAMPLE_COUNT, 1, lt, rb);
    t[0].set(lt);
    t[1].set(rb.x, lt.y);
    t[2].set(rb);
    t[3].set(lt.x, rb.y);
    matrix.transform_tiny(p[0], LOD_pos[0]);
    matrix.transform_tiny(p[1], LOD_pos[1]);
    matrix.transform_tiny(p[2], LOD_pos[2]);
    matrix.transform_tiny(p[3], LOD_pos[3]);
}

static xr_string GetLODTextureName(LPCSTR Name)
{
    string512 nm;
    xr_strcpy(nm, Name);
    std::replace(nm, nm + xr_strlen(nm), '\\', '_');
    xr_string l_name;
    l_name = xr_string("lod_") + nm;
    return EFS.AppendFolderToName(l_name, 1, TRUE);
}

int SceneBuilder::BuildObjectLOD(const Fmatrix& parent, CEditableObject* E, int sector_num, LPCSTR Name)
{
    if (!E->HasFlag(CEditableObject::eoUsingLOD))
        return -1;
    xr_string  lod_name = GetLODTextureName(Name);

    b_material mtl{};
    mtl.surfidx     = (u16)BuildTexture(LEVEL_LODS_TEX_NAME);
    mtl.shader      = (u16)BuildShader("details\\lod");
    mtl.sector      = (u16)sector_num;
    mtl.shader_xrlc = -1;
    if ((u16(-1) == mtl.surfidx) || (u16(-1) == mtl.shader))
        return -2;

    int mtl_idx = FindInMaterials(&mtl);
    if (mtl_idx < 0)
    {
        if (l_materials.size() >= 0xffff)
            return -2;
        l_materials.push_back(mtl);
        mtl_idx = l_materials.size() - 1;
    }

    if (l_lods.size() >= 0xffff)
        return -2;
    l_lods.push_back(e_b_lod());
    e_b_lod& b = l_lods.back();
    Fvector  p[4];
    Fvector2 t[4];
    for (int frame = 0; frame < LOD_SAMPLE_COUNT; frame++)
    {
        GetLODFrame(*E, frame, p, t, &parent);
        for (int k = 0; k < 4; k++)
        {
            b.lod.faces[frame].v[k].set(p[k]);
            b.lod.faces[frame].t[k].set(t[k]);
        }
    }
    b.lod.dwMaterial = mtl_idx;
    b.lod_name       = lod_name.c_str();
    xr_string l_name = lod_name.c_str();
    u32       w, h;
    int       age;
    if (!ImageLib.LoadTextureData(l_name.c_str(), b.data, w, h, &age) ||
        w != LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE || h != LOD_IMAGE_SIZE)
    {
        Msg("! Missing or invalid LOD texture: '%s'", l_name.c_str());
        return -2;
    }
    
    l_name += "_nm";
    if (!ImageLib.LoadTextureData(l_name.c_str(), b.ndata, w, h, &age) ||
        w != LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE || h != LOD_IMAGE_SIZE)
    {
        Msg("! Missing or invalid LOD texture: '%s'", l_name.c_str());
        return -2;
    }

    return l_lods.size() - 1;
}
