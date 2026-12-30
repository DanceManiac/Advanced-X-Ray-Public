// Roman-n/HybridXRay e9e52c53, DetailManager.cpp
#include "../../LevelEditor/Editor/UI_LevelMain.h"
#include "../../LevelEditor/Scene/Scene.h"
#include "../../../xrEngine/device.h"
#include "../../../Include/xrRender/UIShader.h"
#include "../../../Include/xrRender/UIRender.h"
#include "../../../Include/xrRender/RenderFactory.h"
#include "../../../xrEngine/Render.h"
#include "DetailManager.h"
#include "EDetailModel.h"
#include "EditObject.h"
#include "EditorRenderDevice.h"

static int  magic4x4[4][4] = {{0, 14, 3, 13}, {11, 5, 8, 6}, {12, 2, 15, 1}, {7, 9, 4, 10}};

void        bwdithermap(int levels, int magic[16][16])
{
    /* Get size of each step */
    float N         = 255.0f / (levels - 1);

    /*
     * Expand 4x4 dither pattern to 16x16.  4x4 leaves obvious patterning,
     * and doesn't give us full intensity range (only 17 sublevels).
     *
     * magicfact is (N - 1)/16 so that we get numbers in the matrix from 0 to
     * N - 1: mod N gives numbers in 0 to N - 1, don't ever want all
     * pixels incremented to the next level (this is reserved for the
     * pixel value with mod N == 0 at the next level).
     */

    float magicfact = (N - 1) / 16;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++)
                for (int l = 0; l < 4; l++)
                    magic[4 * k + i][4 * l + j] = (int)(0.5 + magic4x4[i][j] * magicfact + (magic4x4[k][l] / 16.) * magicfact);
}
//--------------------------------------------------- Decompression

void CDetailManager::SSwingValue::lerp(const SSwingValue& A, const SSwingValue& B, float f)
{
    float fi = 1.f - f;
    amp1     = fi * A.amp1 + f * B.amp1;
    amp2     = fi * A.amp2 + f * B.amp2;
    rot1     = fi * A.rot1 + f * B.rot1;
    rot2     = fi * A.rot2 + f * B.rot2;
    speed    = fi * A.speed + f * B.speed;
}
//---------------------------------------------------

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CDetailManager::CDetailManager()
{
    dtFS              = 0;
    dtSlots           = 0;

    m_time_rot_1      = 0;
    m_time_rot_2      = 0;
    m_time_pos        = 0;
    m_global_time_old = 0;
}

CDetailManager::~CDetailManager() {}
/*
 */
void CDetailManager::Unload()
{


    for (DetailIt it = objects.begin(); it != objects.end(); it++)
    {
        (*it)->Unload();
        xr_delete(*it);
    }
    objects.clear();
    m_visibles[0].clear();
    m_visibles[1].clear();
    m_visibles[2].clear();
    FS.r_close(dtFS);
}



void                   CDetailManager::UpdateVisibleM()
{
    Fvector  EYE = Device.vCameraPosition;

    CFrustum View;
    View.CreateFromMatrix(Device.mFullTransform, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);

    CFrustum View_old;
    Fmatrix  Viewm_old = Device.mFullTransform;
    View_old.CreateFromMatrix(Viewm_old, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);

    float fade_limit = dm_fade;
    fade_limit       = fade_limit * fade_limit;
    float fade_start = 1.f;
    fade_start       = fade_start * fade_start;
    float fade_range = fade_limit - fade_start;
    const float r_ssaDISCARD = 16.f / float(_max(1u, Device.dwWidth * Device.dwHeight));
    float r_ssaCHEAP = 16 * r_ssaDISCARD;

    // Initialize 'vis' and 'cache'
    // Collect objects for rendering
    for (int _mz = 0; _mz < dm_cache1_line; _mz++)
    {
        for (int _mx = 0; _mx < dm_cache1_line; _mx++)
        {
            CacheSlot1& MS = cache_level1[_mz][_mx];
            if (MS.empty)
            {
                continue;
            }
            u32 mask = 0xff;
            u32 res  = View.testSAABB(MS.vis.sphere.P, MS.vis.sphere.R, MS.vis.box.data(), mask);
            if (fcvNone == res)
            {
                continue;   // invisible-view frustum
            }
            // test slots

            u32 dwCC = dm_cache1_count * dm_cache1_count;

            for (int _i = 0; _i < dwCC; _i++)
            {
                Slot* PS = *MS.slots[_i];
                Slot& S  = *PS;

                //				if ( ( _i + 1 ) < dwCC );
                //					_mm_prefetch( (char *) *MS.slots[ _i + 1 ]  , _MM_HINT_T1 );

                // if slot empty - continue
                if (S.empty)
                {
                    continue;
                }

                // if upper test = fcvPartial - test inner slots
                if (fcvPartial == res)
                {
                    u32 _mask = mask;
                    u32 _res  = View.testSAABB(S.vis.sphere.P, S.vis.sphere.R, S.vis.box.data(), _mask);
                    if (fcvNone == _res)
                    {
                        continue;   // invisible-view frustum
                    }
                }
                // Add to visibility structures
                if (Device.dwFrame > S.frame)
                {
                    // Calc fade factor	(per slot)
                    float dist_sq = EYE.distance_to_sqr(S.vis.sphere.P);
                    if (dist_sq > fade_limit)
                        continue;
                    float alpha       = (dist_sq < fade_start) ? 0.f : (dist_sq - fade_start) / fade_range;
                    float alpha_i     = 1.f - alpha;
                    float dist_sq_rcp = 1.f / _max(EPS_S, dist_sq);

                    S.frame           = Device.dwFrame + Random.randI(15, 30);
                    for (int sp_id = 0; sp_id < dm_obj_in_slot; sp_id++)
                    {
                        SlotPart& sp = S.G[sp_id];
                        if (sp.id == DetailSlot::ID_Empty || sp.id >= objects.size())
                            continue;

                        sp.r_items[0].clear_not_free();
                        sp.r_items[1].clear_not_free();
                        sp.r_items[2].clear_not_free();

                        float      R       = objects[sp.id]->bv_sphere.R;
                        float      Rq_drcp = R * R * dist_sq_rcp;   // reordered expression for 'ssa' calc

                        for (SlotItem* Instance : sp.items)
                        {
                            SlotItem& Item  = *Instance;
                            float     scale = Item.scale_calculated = Item.scale * alpha_i;
                            float     ssa                           = scale * scale * Rq_drcp;
                            if (ssa < r_ssaDISCARD)
                            {
                                continue;
                            }
                            u32 vis_id = 0;
                            if (ssa > r_ssaCHEAP)
                                vis_id = Item.vis_ID;

                            sp.r_items[vis_id].push_back(Instance);

                            // 2							visible[vis_id][sp.id].push_back(&Item);
                        }
                    }
                }
                for (int sp_id = 0; sp_id < dm_obj_in_slot; sp_id++)
                {
                    SlotPart& sp = S.G[sp_id];
                    if (sp.id == DetailSlot::ID_Empty || sp.id >= objects.size())
                        continue;
                    if (!sp.r_items[0].empty())
                    {
                        m_visibles[0][sp.id].push_back(&sp.r_items[0]);
                    }
                    if (!sp.r_items[1].empty())
                    {
                        m_visibles[1][sp.id].push_back(&sp.r_items[1]);
                    }
                    if (!sp.r_items[2].empty())
                    {
                        m_visibles[2][sp.id].push_back(&sp.r_items[2]);
                    }
                }
            }
        }
    }
}

bool CDetailManager::Render(CEditorRenderDevice& Graphics)
{
    Fvector Eye = Device.vCameraPosition;
    cache_Update(iFloor(Eye.x / dm_slot_size + .5f), iFloor(Eye.z / dm_slot_size + .5f), Eye, dm_max_decompress);
    UpdateVisibleM();

    // Keep the donor's selection and fade. Its world shaders cannot consume
    // pttLIT on R4. Reuse the same DX11 mesh buffers as the scene objects.
    bool Complete = true;
    for (u32 Index = 0; Index < objects.size(); ++Index)
    {
        const auto Model = static_cast<EDetail*>(objects[Index])->m_pRefs;
        for (auto& Wave : m_visibles)
        {
            auto& Groups = Wave[Index];
            for (auto Group : Groups)
            {
                for (const SlotItem* Item : *Group)
                {
                    Fmatrix Scale, World;
                    Scale.scale(Item->scale_calculated, Item->scale_calculated, Item->scale_calculated);
                    World.mul_43(Item->mRotY, Scale);
                    if (!Model || !Model->Meshes().front().Render(Graphics, World, *Model))
                        Complete = false;
                }
            }
            Groups.clear();
        }
    }
    return Complete;
}
