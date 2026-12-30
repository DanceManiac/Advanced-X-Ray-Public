// Roman-n/HybridXRay e9e52c53, ImageManagerLOD.cpp and ImageManager.cpp
#include "ui_main.h"
#include "EditObject.h"
#include "ImageManager.h"
#include "pick_defs.h"
#include "../Engine/Image.h"
#include "../../LevelEditor/Editor/Builder/BuilderLODs.h"
#include "../../ShaderEditor/SHCompilerTools.h"
#include "../../../xrEngine/xrHemisphere.h"

static void GET(U32Vec& pixels, u32 w, u32 h, u32 x, u32 y, u32 ref, u32& count, u32& r, u32& g, u32& b)
{
    // wrap pixels
    if (x >= w)
        return;
    if (y >= h)
        return;

    // summarize
    u32 pixel = pixels[y * w + x];
    if (color_get_A(pixel) <= ref)
        return;

    r += color_get_R(pixel);
    g += color_get_G(pixel);
    b += color_get_B(pixel);
    count++;
}

static BOOL ExpandBorder(U32Vec& pixels, u32 w, u32 h, u32 ref)
{
    BOOL bNeedContinue = FALSE;

    try
    {
        U32Vec result;
        result.resize(w * h);

        CopyMemory(result.data(), pixels.data(), w * h * 4);
        for (u32 y = 0; y < h; y++)
        {
            for (u32 x = 0; x < w; x++)
            {
                if (color_get_A(pixels[y * w + x]) == 0)
                {
                    u32 C = 0, r = 0, g = 0, b = 0;
                    GET(pixels, w, h, x - 1, y - 1, ref, C, r, g, b);
                    GET(pixels, w, h, x, y - 1, ref, C, r, g, b);
                    GET(pixels, w, h, x + 1, y - 1, ref, C, r, g, b);

                    GET(pixels, w, h, x - 1, y, ref, C, r, g, b);
                    GET(pixels, w, h, x + 1, y, ref, C, r, g, b);

                    GET(pixels, w, h, x - 1, y + 1, ref, C, r, g, b);
                    GET(pixels, w, h, x, y + 1, ref, C, r, g, b);
                    GET(pixels, w, h, x + 1, y + 1, ref, C, r, g, b);

                    if (C)
                    {
                        result[y * w + x] = color_rgba(r / C, g / C, b / C, ref);
                        bNeedContinue     = TRUE;
                    }
                }
            }
        }
        CopyMemory(pixels.data(), result.data(), h * w * 4);
    }
    catch (...)
    {
        Msg("& ERROR: ApplyBorders");
    }
    return bNeedContinue;
}

static void ApplyBorders(U32Vec& tgt_data, u32 w, u32 h)
{
    U32Vec border_pixels = tgt_data;
    for (U32It it = tgt_data.begin(); it != tgt_data.end(); it++)
        *it = (color_get_A(*it) > 200) ? subst_alpha(*it, 0xFF) : subst_alpha(*it, 0x00);
    for (u32 ref = 254; ref > 0; ref--)
        if (!ExpandBorder(tgt_data, w, h, ref))
            break;
    for (int t = 0; t < int(tgt_data.size()); t++)
        tgt_data[t] = subst_alpha(tgt_data[t], color_get_A(border_pixels[t]));
}

struct SLODLight
{
    Fvector Direction;
};
DEFINE_VECTOR(SLODLight, BLVec, BLIt);
static void __stdcall simple_hemi_callback(float x, float y, float z, float, LPVOID P)
{
    static_cast<BLVec*>(P)->emplace_back().Direction.set(x, y, z);
}

bool CImageManager::CreateLODTexture(CEditableObject& Object, LPCSTR Name, int quality)
{
    if (!Name || !*Name || strstr(Name, "..") || strpbrk(Name, ":/") ||
        (quality != 1 && quality != 4) || !Object.IsMUStatic())
        return false;
    CSHCompilerTools Compiler(0);
    string_path Path;
    if (!FS.exist(Path, "$sdk_library$", "shaders_xrlc.xr") || !Compiler.Load(Path))
        return false;
    xr_map<const CSurface*, SSimpleImage> Images;
    for (const auto& Surface : Object.Surfaces())
    {
        const auto& Shaders = Compiler.Items();
        auto Shader = std::find_if(Shaders.begin(), Shaders.end(), [&](const auto& Item)
        {
            return Surface.ShaderXRLC.size() && !stricmp(Item.Name, *Surface.ShaderXRLC);
        });
        if (Shader == Shaders.end() || !Shader->flags.bRendering)
            continue;
        auto& Image = Images[&Surface];
        Image.layers.emplace_back();
        if (!Surface.Texture.size() || !LoadTextureData(*Surface.Texture, Image.layers.back(), Image.w, Image.h, nullptr))
            return false;
    }
    if (Images.empty())
        return false;

    auto GetPointColor = [&](SPickQuery::SResult* R, u32& alpha, u32& color)
    {
        const auto* Surface = R->e_mesh->GetSurfaceByFaceID(R->tag, Object);
        const auto Found = Images.find(Surface);
        if (Found == Images.end())
            return false;
        const auto& Image = Found->second;
        const auto& Face = R->e_mesh->Faces()[R->tag];
        Fvector2 uv = {};
        const float B[3] = {1.f - R->u - R->v, R->u, R->v};
        for (int Corner = 0; Corner < 3; ++Corner)
            for (const auto& Ref : R->e_mesh->References()[Face.pv[Corner].vmref])
            {
                const auto& Map = R->e_mesh->Maps()[Ref.vmap_index];
                if (Map.type != vmtUV)
                    continue;
                const auto& UV = Map.getUV(Ref.index);
                uv.x += UV.x * B[Corner];
                uv.y += UV.y * B[Corner];
                break;
            }
        int U = iFloor(uv.x * Image.w + .5f) % int(Image.w);
        int V = iFloor(uv.y * Image.h + .5f) % int(Image.h);
        if (U < 0)
            U += Image.w;
        if (V < 0)
            V += Image.h;
        color = Image.layers.back()[V * Image.w + U];
        alpha = color_get_A(color);
        return true;
    };
    auto RayQuery = [&](SPickQuery& Query)
    {
        for (auto& Mesh : Object.Meshes())
            Mesh.RayQuery(Fidentity, Fidentity, Object, Query);
    };

    U32Vec lod_pixels, nm_pixels;
    bool Any = false;
    BLVec simple_hemi;
    // fill simple hemi
    simple_hemi.clear();
    xrHemisphereBuild(1, 2.f, simple_hemi_callback, &simple_hemi);

    Fbox bb = Object.GetBox();

    // build lod normals
    lod_pixels.resize(LOD_IMAGE_SIZE * LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, 0);
    nm_pixels.resize(LOD_IMAGE_SIZE * LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, 0);
    U32Vec  hemi_tmp(LOD_IMAGE_SIZE * LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, 0);
    Fvector o_center, o_size;
    Fmatrix M, Mi;
    bb.getradius(o_size);
    bb.getcenter(o_center);
    SPBItem* PB  = UI ? UI->ProgressStart(LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE, Object.GetName()) : nullptr;
    float    dW  = _max(o_size.x, o_size.z) / (LOD_IMAGE_SIZE / 2);
    float    dH  = o_size.y / (LOD_IMAGE_SIZE / 2);
    float    dR  = bb.getradius();
    float    d2R = dR * 2.f;


    float                tN = 0.f, tH = 0.f, tT = 0.f, tR = 0.f;

    float                LOD_CALC_SAMPLES     = quality;
    s32                  LOD_CALC_SAMPLES_LIM = LOD_CALC_SAMPLES / 2;

    // calculate
    for (u32 sample_idx = 0; sample_idx < LOD_SAMPLE_COUNT; sample_idx++)
    {
        float angle = sample_idx * (PI_MUL_2 / LOD_SAMPLE_COUNT);
        M.setXYZ(0, angle, 0);
        M.translate_over(o_center);
        Mi.invert(M);

        for (s32 iH = 0; iH < LOD_IMAGE_SIZE; iH++)
        {
            if (PB)
            {
                if (UI->NeedAbort())
                {
                    UI->ProgressEnd(PB);
                    return false;
                }
                PB->Inc();
            }
            float Y = (iH - (LOD_IMAGE_SIZE - 1) / 2) * dH;

            for (s32 iW = 0; iW < LOD_IMAGE_SIZE; iW++)
            {
                float       X     = (iW - (LOD_IMAGE_SIZE) / 2) * dW;

                u32         pixel = (LOD_IMAGE_SIZE - iH - 1) * LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE + LOD_IMAGE_SIZE * sample_idx + iW;
                u32&        tgt_c = lod_pixels[pixel];
                u32&        tgt_n = nm_pixels[pixel];
                u32&        tgt_h = hemi_tmp[pixel];

                FvectorVec  n_vec;
                xr_vector<Fvector4> sample_pt_vec;
                Fvector     start;
                CTimer      TT, TT1;
                TT.Start();
                SPickQuery PQ;
                float Red = 0.f, Green = 0.f, Blue = 0.f, Coverage = 0.f;

                for (s32 iiH = -LOD_CALC_SAMPLES_LIM; iiH <= LOD_CALC_SAMPLES_LIM; iiH++)
                {
                    float dY = iiH * (dH / LOD_CALC_SAMPLES);

                    for (s32 iiW = -LOD_CALC_SAMPLES_LIM; iiW <= LOD_CALC_SAMPLES_LIM; iiW++)
                    {
                        float dX = iiW * (dW / LOD_CALC_SAMPLES);
                        start.set(X + dX, Y + dY, 0);
                        M.transform_tiny(start);
                        start.mad(M.k, -dR);
                        PQ.prepare_rq(start, M.k, d2R, CDB::OPT_CULL);
                        RayQuery(PQ);

                        if (PQ.r_count())
                        {
                            PQ.r_sort();
                            // Composite back to front on the same rays as the normal pass.
                            float RgbR = 0.f, RgbG = 0.f, RgbB = 0.f, A = 0.f;
                            Fvector N = {0, 0, 0};

                            for (s32 k = PQ.r_count() - 1; k >= 0; k--)
                            {
                                SPickQuery::SResult* R = PQ.r_begin() + k;
                                u32                  uA, uC;
                                if (!GetPointColor(R, uA, uC))
                                    continue;
                                float fA = float(uA) / 255.f;
                                RgbR = RgbR * (1.f - fA) + fA * color_get_R(uC);
                                RgbG = RgbG * (1.f - fA) + fA * color_get_G(uC);
                                RgbB = RgbB * (1.f - fA) + fA * color_get_B(uC);
                                A = A * (1.f - fA) + fA;

                                if (uA)
                                {
                                    Fvector pt;
                                    pt.mad(PQ.m_Start, PQ.m_Direction, R->range - EPS_L);
                                    Fvector4 ptt;
                                    ptt.set(pt.x, pt.y, pt.z, fA);
                                    sample_pt_vec.push_back(ptt);
                                }

                                // normal
                                Fvector Nn;
                                Nn.mknormal(R->verts[0], R->verts[1], R->verts[2]);
                                Nn.mul(fA);

                                N.mul(1.f - fA);
                                N.add(Nn);
                            }

                            Red += RgbR;
                            Green += RgbG;
                            Blue += RgbB;
                            Coverage += A;
                            float n_mag = N.magnitude();

                            if (!fis_zero(n_mag, EPS))
                                n_vec.push_back(N.div(n_mag));
                        }
                    }
                }
                tN += TT.GetElapsed_sec();
                if (Coverage > EPS)
                {
                    const int Samples = 2 * LOD_CALC_SAMPLES_LIM + 1;
                    tgt_c = color_rgba(iFloor(Red / Coverage + .5f), iFloor(Green / Coverage + .5f),
                        iFloor(Blue / Coverage + .5f), iFloor(255.f * Coverage / (Samples * Samples) + .5f));
                    Any = true;
                }
                Fvector N = {0, 0, 0};

                if (!n_vec.empty())
                {
                    for (FvectorIt it = n_vec.begin(); it != n_vec.end(); it++)
                        N.add(*it);
                    N.div(n_vec.size());
                    N.normalize_safe();
                    Mi.transform_dir(N);
                }
                N.mul(0.5f);
                N.add(0.5f);
                N.mul(255.f);
                tgt_n = color_rgba(iFloor(N.x), iFloor(N.y), iFloor(N.z), color_get_A(tgt_c));

                if (0 == color_get_A(tgt_c))
                    continue;
                TT.Start();
                // light points
                float res_transp = 0.f;

                for (auto pt_it = sample_pt_vec.begin(); pt_it != sample_pt_vec.end(); pt_it++)
                {
                    float avg_transp = 0.f;
                    for (BLIt it = simple_hemi.begin(); it != simple_hemi.end(); it++)
                    {
                        TT1.Start();
                        Fvector start;
                        start.mad(Fvector().set(pt_it->x, pt_it->y, pt_it->z), it->Direction, -dR);
                        PQ.prepare_rq(start, it->Direction, dR, CDB::OPT_CULL);
                        RayQuery(PQ);
                        tR += TT1.GetElapsed_sec();
                        float ray_transp = 1.f;
                        if (PQ.r_count())
                        {
                            for (s32 k = 0; k < PQ.r_count(); k++)
                            {
                                u32 a, uC;
                                TT1.Start();
                                if (!GetPointColor(PQ.r_begin() + k, a, uC))
                                    continue;
                                tT += TT1.GetElapsed_sec();
                                ray_transp *= (1.f - float(a) / 255.f);
                                if (fis_zero(ray_transp, EPS_L))
                                    break;
                            }
                        }
                        avg_transp += ray_transp;
                    }
                    avg_transp /= simple_hemi.size();
                    res_transp = res_transp * (1.f - pt_it->w) + avg_transp * pt_it->w;
                }
                tH += TT.GetElapsed_sec();
                u8 h  = (u8)iFloor(res_transp * 255.f);
                tgt_h = color_rgba(h, h, h, color_get_A(tgt_c));
            }
        }
    }

    Msg("Normal: %3.2fsec, Hemi: %3.2f, PC: %3.2f, RP: %3.2f", tN, tH, tT, tR);
    ApplyBorders(lod_pixels, LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, LOD_IMAGE_SIZE);
    ApplyBorders(nm_pixels, LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, LOD_IMAGE_SIZE);
    ApplyBorders(hemi_tmp, LOD_IMAGE_SIZE * LOD_SAMPLE_COUNT, LOD_IMAGE_SIZE);
    // fill alpha to N-channel (HEMI)
    for (int px_idx = 0; px_idx < int(nm_pixels.size()); px_idx++)
        nm_pixels[px_idx] = subst_alpha(nm_pixels[px_idx], color_get_R(hemi_tmp[px_idx]));


    if (PB)
        UI->ProgressEnd(PB);
    if (!Any)
        return false;

    auto Save = [&](LPCSTR Suffix, U32Vec& Pixels)
    {
        constexpr u32 Width = LOD_SAMPLE_COUNT * LOD_IMAGE_SIZE;
        const xr_string Base = xr_string(Name) + Suffix;
        CEditorImage Image;
        Image.Create(Width, LOD_IMAGE_SIZE, Pixels.data());
        FS.update_path(Path, "$sdk_textures$", (Base + ".tga").c_str());
        if (!Image.SaveTGA(Path))
            return false;
        FS.update_path(Path, "$sdk_textures$", (Base + ".dds").c_str());
        return WriteAtlas(Path, Pixels, Width, LOD_IMAGE_SIZE, STextureParams::tfRGBA);
    };
    return Save("", lod_pixels) && Save("_nm", nm_pixels);
}
