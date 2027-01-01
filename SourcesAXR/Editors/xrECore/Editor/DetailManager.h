// Roman-n/HybridXRay e9e52c53, DetailManager.h
// DetailManager.h: interface for the CDetailManager class.
//
//////////////////////////////////////////////////////////////////////

#define DetailManagerH
#pragma once

#include "../../../xrCore/xrPool.h"
#include "../../../xrEngine/vis_common.h"
#include "../../../Layers/xrRender/DetailFormat.h"
#include "../../LevelEditor/Editor/Tools/ESceneClassList.h"
#include "DetailModel.h"

const int dm_max_decompress = 14;
const int   dm_size         = 24;                              //!
const int   dm_cache1_count = 4;                               //
const int   dm_cache1_line  = dm_size * 2 / dm_cache1_count;   //! dm_size*2 must be div dm_cache1_count
const int   dm_max_objects  = 512;
const int   dm_obj_in_slot  = 4;
const int   dm_cache_line   = dm_size + 1 + dm_size;
const int   dm_cache_size   = dm_cache_line * dm_cache_line;
const float dm_fade         = float(2 * dm_size) - .5f;
const float dm_slot_size    = DETAIL_SLOT_SIZE;

class CEditorRenderDevice;
class CDetailManager
{
public:
    struct SlotItem
    {
        float   scale;
        float   scale_calculated;
        Fmatrix mRotY;
        u32     vis_ID;
        float   c_hemi;
        float   c_sun;
    };
    DEFINE_VECTOR(SlotItem*, SlotItemVec, SlotItemVecIt);
    struct SlotPart
    {                             //
        u32         id;
        SlotItemVec items;
        SlotItemVec r_items[3];
    };
    enum SlotType
    {
        stReady = 0,   // Ready to use
        stPending,     // Pending for decompression

        stFORCEDWORD = 0xffffffff
    };
    struct Slot
    {
        struct
        {
            u32 empty:1;
            u32 type :1;
            u32 frame:30;
        };
        int      sx, sz;
        vis_data vis;                 //
        SlotPart G[dm_obj_in_slot];   //

        Slot()
        {
            frame = 0;
            empty = 1;
            type  = stReady;
            sx = sz = 0;
            vis.clear();
        }
    };
    struct CacheSlot1
    {
        u32      empty;
        vis_data vis;
        Slot**   slots[dm_cache1_count * dm_cache1_count];
        CacheSlot1()
        {
            empty = 1;
            vis.clear();
        }
    };

    typedef xr_vector<xr_vector<SlotItemVec*>> vis_list;
    typedef svector<CDetail*, dm_max_objects>  DetailVec;
    typedef DetailVec::iterator                DetailIt;
    typedef poolSS<SlotItem, 4096>             PSS;

public:
    int dither[16][16];

public:
    // swing values
    struct SSwingValue
    {
        float rot1;
        float rot2;
        float amp1;
        float amp2;
        float speed;
        void  lerp(const SSwingValue& v1, const SSwingValue& v2, float factor);
    };
    SSwingValue swing_desc[2];
    SSwingValue swing_current;
    float       m_time_rot_1;
    float       m_time_rot_2;
    float       m_time_pos;
    float       m_global_time_old;

public:
    IReader*     dtFS;
    DetailHeader dtH;
    DetailSlot*  dtSlots;   // note: pointer into VFS
    DetailSlot   DS_empty{};

public:
    DetailVec objects;
    vis_list  m_visibles[3];   // 0=still, 1=Wave1, 2=Wave2

    CacheSlot1                    cache_level1[dm_cache1_line][dm_cache1_line];
    Slot*                         cache[dm_cache_line][dm_cache_line];   // grid-cache itself
    svector<Slot*, dm_cache_size> cache_task;                            // non-unpacked slots
    Slot                          cache_pool[dm_cache_size];             // just memory for slots
    int                           cache_cx;
    int                           cache_cz;

    PSS                           poolSI;

    void                          UpdateVisibleM();

public:
    virtual ObjectList* GetSnapList() = 0;

    float Density = 0.3f;
    // get unpacked slot
    DetailSlot& QueryDB(int sx, int sz);

    void        cache_Initialize();
    void        cache_Update(int sx, int sz, Fvector& view, int limit);
    void        cache_Task(int gx, int gz, Slot* D);
    Slot*       cache_Query(int sx, int sz);
    void        cache_Decompress(Slot* D);
    BOOL        cache_Validate();
    // cache grid to world
    int         cg2w_X(int x)
    {
        return cache_cx - dm_size + x;
    }
    int cg2w_Z(int z)
    {
        return cache_cz - dm_size + (dm_cache_line - 1 - z);
    }
    // world to cache grid
    int w2cg_X(int x)
    {
        return x - cache_cx + dm_size;
    }
    int w2cg_Z(int z)
    {
        return cache_cz - dm_size + (dm_cache_line - 1 - z);
    }

    void              Unload();
    bool              Render(CEditorRenderDevice& Graphics);

    CDetailManager();
    virtual ~CDetailManager();
};
