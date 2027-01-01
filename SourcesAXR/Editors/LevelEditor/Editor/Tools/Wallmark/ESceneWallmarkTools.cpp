// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Wallmark/ESceneWallmarkTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "ESceneWallmarkTools.h"
#include "../../Builder/Builder.h"
#include "ESceneWallmarkControls.h"

// chunks
#define WM_VERSION                0x0004

#define WM_CHUNK_VERSION          0x0001
#define WM_CHUNK_FLAGS            0x0002
#define WM_CHUNK_PARAMS           0x0003
#define WM_CHUNK_ITEMS            0x0004
#define WM_CHUNK_ITEMS2           0x0005
//----------------------------------------------------

#define MAX_WALLMARK_COUNT        500
#define MAX_WALLMARK_VERTEX_COUNT 8192
#define COMPILER_SHADER           "def_shaders\\def_vertex_ghost_no_shadow"

ESceneWallmarkTool::ESceneWallmarkTool(): ESceneToolBase(OBJCLASS_WM)
{
    m_MarkWidth  = 1.f;
    m_MarkHeight = 1.f;
    m_MarkRotate = 0.f;
    m_Flags.assign(flDrawWallmark);
    //.    m_ShName		= "effects\\wallmarkblend";
    m_ShName = "effects\\wallmarkmult";
    m_TxName = "";
}

ESceneWallmarkTool::~ESceneWallmarkTool() { Clear(false); }

int ESceneWallmarkTool::RaySelect(int flag, float& distance, const Fvector& start, const Fvector& direction, BOOL bDistanceOnly)
{
    if (!m_Flags.is(flDrawWallmark))
        return 0;

    wallmark* W = 0;
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
        {
            Fvector pt;
            if (Fbox::rpOriginOutside == (*w_it)->bbox.Pick2(start, direction, pt))
            {
                float range = start.distance_to(pt);
                if (range < distance)
                {
                    W        = *w_it;
                    distance = range;
                }
            }
        }
    }
    if (W && !bDistanceOnly)
    {
        if (flag == -1)
            W->flags.invert(wallmark::flSelected);
        W->flags.set(wallmark::flSelected, flag);
        return 1;
    }
    return 0;
}

int ESceneWallmarkTool::FrustumSelect(int flag, const CFrustum& frustum)
{
    if (!m_Flags.is(flDrawWallmark))
        return 0;

    int count = 0;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
    {
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
        {
            wallmark* W    = *m_it;
            u32       mask = 0xffff;
            if (frustum.testSAABB(W->bounds.P, W->bounds.R, W->bbox.data(), mask))
            {
                if (-1 == flag)
                    W->flags.invert(wallmark::flSelected);
                else
                    W->flags.set(wallmark::flSelected, flag);
                count++;
            }
        }
    }
    UI->RedrawScene();
    return count;
}

void ESceneWallmarkTool::SelectObjects(bool flag)
{
    if (!m_Flags.is(flDrawWallmark))
        return;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
    {
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
            (*m_it)->flags.set(wallmark::flSelected, flag);
    }
    UI->RedrawScene();
}

void ESceneWallmarkTool::InvertSelection()
{
    if (!m_Flags.is(flDrawWallmark))
        return;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
    {
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
            (*m_it)->flags.invert(wallmark::flSelected);
    }
    UI->RedrawScene();
}

void ESceneWallmarkTool::RemoveSelection()
{
    if (!m_Flags.is(flDrawWallmark))
        return;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
    {
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end();)
            if ((*m_it)->flags.is(wallmark::flSelected))
            {
                SetChanged(TRUE);
                wm_destroy(*m_it);
                *m_it = (*p_it)->items.back();
                (*p_it)->items.pop_back();
            }
            else
            {
                m_it++;
            }
    }
    UI->RedrawScene();
}

int ESceneWallmarkTool::SelectionCount(bool testflag)
{
    if (!m_Flags.is(flDrawWallmark))
        return 0;
    int count = 0;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
            if ((*m_it)->flags.is(wallmark::flSelected))
                count++;
    return count;
}

void ESceneWallmarkTool::Clear(bool bOnlyNodes)
{
    inherited::Clear();
    {
        for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
        {
            for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
                wm_destroy(*m_it);
            xr_delete(*p_it);
        }
        marks.clear();
    }
    {
        for (u32 it = 0; it < pool.size(); it++)
            xr_delete(pool[it]);
        pool.clear();
    }
}

bool ESceneWallmarkTool::Valid()
{
    return !marks.empty();
}
bool ESceneWallmarkTool::IsNeedSave()
{
    return marks.size();
}
void ESceneWallmarkTool::OnFrame() {}

struct zero_slot_pred
{
    template<class C> bool operator()(const C x)
    {
        return x == 0;
    }
};
void ESceneWallmarkTool::RefiningSlots()
{
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot*& slot = *slot_it;
        if (slot->items.empty())
            xr_delete(slot);
    }
    WMSVecIt new_end = std::remove_if(marks.begin(), marks.end(), zero_slot_pred());
    marks.erase(new_end, marks.end());
}

extern ECORE_API float r_ssaDISCARD;
const int              MAX_R_VERTEX = 4096;

void ESceneWallmarkTool::OnRender(int priority, bool strictB2F)
{
    if (priority != 1 || strictB2F || !m_Flags.is(flDrawWallmark) || marks.empty())
        return;
    UIRender->CacheSetXformWorld(Fidentity);
    Fmatrix Projection = Device.mProject;
    Projection._43 -= 0.01f;
    Device.m_pRender->SetCacheXform(Device.mView, Projection);
    for (auto Slot : marks)
    {
        if (!Slot->shader || !Slot->shader->inited())
            continue;
        UIRender->SetShader(*Slot->shader);
        for (auto W : Slot->items)
        {
            if (!UI->ViewFrustum.testSphere_dirty(W->bounds.P, W->bounds.R))
                continue;
            UIRender->StartPrimitive(u32(W->verts.size()), IUIRender::ptTriList, IUIRender::pttLIT);
            for (const auto& V : W->verts)
                UIRender->PushPoint(V.p.x, V.p.y, V.p.z, 0xffffffff, V.t.x, V.t.y);
            UIRender->FlushPrimitive();
        }
    }
    Device.m_pRender->SetCacheXform(Device.mView, Device.mProject);
    for (auto Slot : marks)
        for (auto W : Slot->items)
            if (W->flags.is(wallmark::flSelected) && UI->ViewFrustum.testSphere_dirty(W->bounds.P, W->bounds.R))
                DU->DrawSelectionBoxB(W->bbox);
}

struct zero_item_pred
{
    template<class C> bool operator()(const C x)
    {
        return x == 0;
    }
};
bool ESceneWallmarkTool::LoadLTX(CInifile&)
{
    // can_use_inifile() is false. All three SDK editions use a binary .part here.
    return false;
}
void ESceneWallmarkTool::SaveLTX(CInifile&, int)
{
    Msg("! Wallmark data must be saved through SaveStream");
}

bool ESceneWallmarkTool::LoadStream(IReader& F)
{
    if (!ValidateWallmarkPart(F) || !inherited::LoadStream(F))
        return false;

    u16 version = 0;

    if (!F.r_chunk(WM_CHUNK_VERSION, &version))
        return false;

    if (version != 0x0003 && version != WM_VERSION)
    {
        Msg("& Static Wallmark: Unsupported version.");
        return false;
    }

    if (!F.find_chunk(WM_CHUNK_FLAGS))
        return false;
    F.r(&m_Flags, sizeof(m_Flags));

    if (!F.find_chunk(WM_CHUNK_PARAMS))
        return false;
    m_MarkWidth  = F.r_float();
    m_MarkHeight = F.r_float();
    m_MarkRotate = F.r_float();
    F.r_stringZ(m_ShName);

    if (version == 0x0003)
        m_ShName = "effects\\wallmarkmult";

    F.r_stringZ(m_TxName);

    IReader* OBJ = F.open_chunk(WM_CHUNK_ITEMS);
    if (OBJ)
    {
        IReader* O = OBJ->open_chunk(0);
        for (int count = 1; O; count++)
        {
            u32 item_count = O->r_u32();
            if (item_count)
            {
                shared_str tex_name, sh_name;
                O->r_stringZ(sh_name);
                O->r_stringZ(tex_name);
                wm_slot* slot = AppendSlot(sh_name, tex_name);
                if (slot)
                {
                    slot->items.resize(item_count);
                    for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
                    {
                        *w_it       = wm_allocate();
                        wallmark* W = *w_it;
                        O->r(&W->flags, sizeof(W->flags));
                        O->r(&W->bbox, sizeof(W->bbox));
                        O->r(&W->bounds, sizeof(W->bounds));
                        W->parent = slot;
                        W->w      = 1.f;
                        W->h      = 1.f;
                        W->r      = 1.f;
                        W->verts.resize(O->r_u32());
                        O->r(W->verts.data(), sizeof(LIT) * W->verts.size());
                    }
                }
            }
            O->close();
            O = OBJ->open_chunk(count);
        }
        OBJ->close();
    }
    else
    {
        IReader* OBJ = F.open_chunk(WM_CHUNK_ITEMS2);
        if (OBJ)
        {
            IReader* O = OBJ->open_chunk(0);
            for (int count = 1; O; count++)
            {
                u32 item_count = O->r_u32();
                if (item_count)
                {
                    shared_str tex_name, sh_name;
                    O->r_stringZ(sh_name);
                    O->r_stringZ(tex_name);
                    wm_slot* slot = AppendSlot(sh_name, tex_name);
                    if (slot)
                    {
                        slot->items.resize(item_count);
                        for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
                        {
                            *w_it       = wm_allocate();
                            wallmark* W = *w_it;
                            O->r(&W->flags, sizeof(W->flags));
                            O->r(&W->bbox, sizeof(W->bbox));
                            O->r(&W->bounds, sizeof(W->bounds));
                            W->parent = slot;
                            W->w      = O->r_float();
                            W->h      = O->r_float();
                            W->r      = O->r_float();
                            W->verts.resize(O->r_u32());
                            O->r(W->verts.data(), sizeof(LIT) * W->verts.size());
                        }
                    }
                }
                O->close();
                O = OBJ->open_chunk(count);
            }
            OBJ->close();
        }
    }

    // validate wallmarks
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
        {
            wallmark*& W = *w_it;
            if (W->verts.size() > MAX_WALLMARK_VERTEX_COUNT)
            {
                Msg("! ERROR: Invalid wallmark (Contain more than %d vertices). Removed.", MAX_WALLMARK_VERTEX_COUNT);
                wm_destroy(W);
                W = 0;
            }
        }
        WMVecIt new_end = std::remove_if(slot->items.begin(), slot->items.end(), zero_item_pred());
        slot->items.erase(new_end, slot->items.end());
    }

    return true;
}

void ESceneWallmarkTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.open_chunk(WM_CHUNK_VERSION);
    if (xrGameManager::GetGame() == EGame::SHOC)
        F.w_u16(WM_VERSION - 1);
    else
        F.w_u16(WM_VERSION);
    F.close_chunk();

    F.open_chunk(WM_CHUNK_FLAGS);
    F.w(&m_Flags, sizeof(m_Flags));
    F.close_chunk();

    F.open_chunk(WM_CHUNK_PARAMS);
    F.w_float(m_MarkWidth);
    F.w_float(m_MarkHeight);
    F.w_float(m_MarkRotate);
    F.w_stringZ(m_ShName);
    F.w_stringZ(m_TxName);
    F.close_chunk();

    F.open_chunk(WM_CHUNK_ITEMS2);
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        F.open_chunk(slot_it - marks.begin());
        wm_slot* slot = *slot_it;
        F.w_u32(slot->items.size());
        if (slot->items.size())
        {
            F.w_stringZ(slot->sh_name);
            F.w_stringZ(slot->tx_name);
            for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
            {
                wallmark* W = *w_it;
                F.w(&W->flags, sizeof(W->flags));
                F.w(&W->bbox, sizeof(W->bbox));
                F.w(&W->bounds, sizeof(W->bounds));
                F.w_float(W->w);
                F.w_float(W->h);
                F.w_float(W->r);
                F.w_u32(W->verts.size());
                F.w(W->verts.data(), sizeof(LIT) * W->verts.size());
            }
        }
        F.close_chunk();
    }
    F.close_chunk();
}

bool ESceneWallmarkTool::LoadSelection(IReader& F)
{
    if (!ValidateWallmarkPart(F))
        return false;
    Clear();
    return LoadStream(F);
}

void ESceneWallmarkTool::SaveSelection(IWriter& F)
{
    SaveStream(F);
}

bool ESceneWallmarkTool::Export(LPCSTR path)
{
    RefiningSlots();

    xr_string fn = xr_string(path) + "level.wallmarks";
    IWriter*  F  = FS.w_open(fn.c_str());
    if (!F)
        return false;

    F->open_chunk(1);
    F->w_u32(marks.size());
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        F->w_u32(slot->items.size());
        if (slot->items.size())
        {
            F->w_stringZ(slot->sh_name);
            F->w_stringZ(slot->tx_name);
            for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
            {
                wallmark* W = *w_it;
                F->w(&W->bounds, sizeof(W->bounds));
                F->w_u32(W->verts.size());
                F->w(W->verts.data(), sizeof(LIT) * W->verts.size());
            }
        }
    }
    F->close_chunk();

    FS.w_close(F);

    return true;
}

void ESceneWallmarkTool::wm_slot::CreateShader()
{
    if (shader || !sh_name.size() || !tx_name.size())
        return;
    shader = RenderFactory->CreateUIShader();
    shader->create(*sh_name, *tx_name, true);
}

void ESceneWallmarkTool::wm_slot::ReleaseShader()
{
    if (shader)
        RenderFactory->DestroyUIShader(shader);
    shader = nullptr;
}

void ESceneWallmarkTool::OnDeviceCreate()
{
    for (auto Slot : marks)
        Slot->CreateShader();
}

void ESceneWallmarkTool::OnDeviceDestroy()
{
    for (auto Slot : marks)
        Slot->ReleaseShader();
}

void                          ESceneWallmarkTool::OnSynchronize() {}

// allocate
ESceneWallmarkTool::wallmark* ESceneWallmarkTool::wm_allocate()
{
    wallmark* W = 0;
    if (pool.empty())
        W = xr_new<wallmark>();
    else
    {
        W = pool.back();
        pool.pop_back();
    }

    W->verts.clear();
    return W;
}
// destroy
void ESceneWallmarkTool::wm_destroy(wallmark* W)
{
    pool.push_back(W);
}

struct SWMSlotFindPredicate
{
    shared_str sh_name;
    shared_str tx_name;
    SWMSlotFindPredicate(shared_str sh, shared_str tx): sh_name(sh), tx_name(tx) {}
    bool operator()(const ESceneWallmarkTool::wm_slot* slot) const
    {
        return (slot->tx_name == tx_name) && (slot->sh_name == sh_name);
    }
};
ESceneWallmarkTool::wm_slot* ESceneWallmarkTool::FindSlot(shared_str sh_name, shared_str tx_name)
{
    WMSVecIt it = std::find_if(marks.begin(), marks.end(), SWMSlotFindPredicate(sh_name, tx_name));
    return (it != marks.end()) ? *it : 0;
}
ESceneWallmarkTool::wm_slot* ESceneWallmarkTool::AppendSlot(shared_str sh_name, shared_str tx_name)
{
    wm_slot* slot = xr_new<wm_slot>(sh_name, tx_name);
    if (0 == slot->shader)
        xr_delete(slot);
    else
        marks.push_back(slot);
    return slot;
}

void ESceneWallmarkTool::RecurseTri(u32 t, Fmatrix& mView, wallmark& W)
{
    CDB::TRI* T = sml_collector.getT() + t;
    if (T->dummy)
        return;
    T->dummy        = 0xffffffff;

    // Some vars
    u32*     v_ids  = T->verts;
    Fvector* v_data = sml_collector.getV();
    sml_poly_src.clear();
    sml_poly_src.push_back(v_data[v_ids[0]]);
    sml_poly_src.push_back(v_data[v_ids[1]]);
    sml_poly_src.push_back(v_data[v_ids[2]]);
    sml_poly_dest.clear();

    sPoly* P = sml_clipper.ClipPoly(sml_poly_src, sml_poly_dest);

    if (P)
    {
        // Create vertices and triangulate poly (tri-fan style triangulation)
        LIT V0, V1, V2;
        Fvector  UV;

        mView.transform_tiny(UV, (*P)[0]);
        V0.set((*P)[0], 0, (1 + UV.x) * .5f, (1 - UV.y) * .5f);
        mView.transform_tiny(UV, (*P)[1]);
        V1.set((*P)[1], 0, (1 + UV.x) * .5f, (1 - UV.y) * .5f);

        for (u32 i = 2; i < P->size(); i++)
        {
            mView.transform_tiny(UV, (*P)[i]);
            V2.set((*P)[i], 0, (1 + UV.x) * .5f, (1 - UV.y) * .5f);
            W.verts.push_back(V0);
            W.verts.push_back(V1);
            W.verts.push_back(V2);
            V1 = V2;
        }

        // recurse
        for (u32 i = 0; i < 3; i++)
        {
            u32 adj = sml_adjacency[3 * t + i];
            if (0xffffffff == adj)
                continue;
            CDB::TRI* SML = sml_collector.getT() + adj;
            v_ids         = SML->verts;

            Fvector test_normal;
            test_normal.mknormal(v_data[v_ids[0]], v_data[v_ids[1]], v_data[v_ids[2]]);
            float cosa = test_normal.dotproduct(sml_normal);
            if (cosa < EPS)
                continue;
            RecurseTri(adj, mView, W);
        }
    }
}

void ESceneWallmarkTool::BuildMatrix(Fmatrix& mView, float inv_w, float inv_h, float angle, const Fvector& from)
{
    // build projection
    Fmatrix mScale, mRot;
    Fvector at, up, right, y;
    at.sub(from, sml_normal);
    y.set(Device.vCameraTop);

    if (m_Flags.is(flAxisAlign))
    {
        y.set(0, 1, 0);
        if (_abs(sml_normal.y) > 0.99f)
            y.set(1, 0, 0);
    }
    else
    {
        y.set(Device.vCameraTop);
        if (fsimilar(y.dotproduct(sml_normal), 1.f, EPS))
            y.set(Device.vCameraRight);
    }
    right.crossproduct(y, sml_normal);
    up.crossproduct(sml_normal, right);
    mView.build_camera(from, at, up);
    mRot.rotateZ(angle);
    mView.mulA_43(mRot);
    mScale.scale(inv_w, inv_h, _max(inv_w, inv_h));
    mView.mulA_43(mScale);
}

int ESceneWallmarkTool::ObjectCount()
{
    int count = 0;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
        count += (*p_it)->items.size();
    return count;
}

BOOL ESceneWallmarkTool::AddWallmark_internal(const Fvector& start, const Fvector& dir, shared_str sh, shared_str tx, float width, float height, float rotate)
{
    /*
    if (ObjectCount()>=MAX_WALLMARK_COUNT){
        ELog.DlgMsg			(mtError, "& Maximum wallmark per level is reached [Max: %d].",MAX_WALLMARK_COUNT);
        return FALSE;
    }
    */

    if (0 == sh.size())
    {
        Msg("& Select texture before add wallmark.");
        return FALSE;
    }
    if (0 == tx.size())
    {
        Msg("& Select texture before add wallmark.");
        return FALSE;
    }
    // pick contact poly
    Fvector     contact_pt;
    float       dist      = UI->ZFar();
    ObjectList* snap_list = LUI->Scene.GetSnapList(false);
    if (!snap_list)
    {
        Msg("& Fill and activate snap list.");
        return FALSE;
    }
    // pick contact poly
    SPickQuery PQ;
    sml_collector.clear();
    if (LUI->Scene.RayQuery(PQ, start, dir, dist, CDB::OPT_ONLYNEAREST | CDB::OPT_CULL, snap_list))
    {
        contact_pt.mad(PQ.m_Start, PQ.m_Direction, PQ.r_begin()->range);
        sml_normal.mknormal(PQ.r_begin()->verts[0], PQ.r_begin()->verts[1], PQ.r_begin()->verts[2]);
        sml_collector.add_face_packed_D(PQ.r_begin()->verts[0], PQ.r_begin()->verts[1], PQ.r_begin()->verts[2], 0);
    }
    else
        return FALSE;

    // box pick poly
    Fbox bbox;
    bbox.set(contact_pt, contact_pt);
    bbox.grow(_max(height, width) * 2);
    SPickQuery BQ;
    if (LUI->Scene.BoxQuery(BQ, bbox, CDB::OPT_FULL_TEST, snap_list))
    {
        for (u32 k = 0; k < (u32)BQ.r_count(); k++)
        {
            SPickQuery::SResult* R = BQ.r_begin() + k;
            Fvector              test_normal;
            test_normal.mknormal(R->verts[0], R->verts[1], R->verts[2]);
            float cosa = test_normal.dotproduct(sml_normal);
            if (cosa < 0.1)
                continue;
            sml_collector.add_face_packed_D(R->verts[0], R->verts[1], R->verts[2], 0);
        }
    }

    // remove duplicate poly
    sml_collector.remove_duplicate_T();
    // calculate adjacency
    sml_collector.calc_adjacency(sml_adjacency);

    // build 3D ortho-frustum
    Fmatrix mView;
    BuildMatrix(mView, 2 / width, 2 / height, rotate, contact_pt);   // width/2 height/2  (BuildMatrix need radius)
    sml_clipper.CreateFromMatrix(mView, FRUSTUM_P_LRTB);

    // create wallmark
    wallmark* W = wm_allocate();
    W->w        = width;
    W->h        = height;
    W->r        = rotate;

    RecurseTri(0, mView, *W);

    // calc sphere
    if ((W->verts.size() < 3) || (W->verts.size() > MAX_WALLMARK_VERTEX_COUNT))
    {
        Msg("! Invalid wallmark vertex count. [Min: %d. Max: %d].", 3, MAX_WALLMARK_VERTEX_COUNT);
        wm_destroy(W);
        return FALSE;
    }
    else
    {
        W->bbox.invalidate();
        LIT* I = W->verts.data();
        LIT* E = W->verts.data() + W->verts.size();
        for (; I != E; I++)
            W->bbox.modify(I->p);
        W->bbox.getsphere(W->bounds.P, W->bounds.R);
        W->flags.assign(wallmark::flSelected);
        W->bbox.grow(EPS_L);
    }

    // search if similar wallmark exists
    wm_slot* slot = FindSlot(sh, tx);
    if (slot)
    {
        W->parent   = slot;
        WMVecIt it  = slot->items.begin();
        WMVecIt end = slot->items.end();
        for (; it != end; it++)
        {
            wallmark* wm = *it;
            if (wm->bounds.P.similar(W->bounds.P, 0.02f))
            {   // replace
                wm_destroy(wm);
                *it = W;
                SetChanged(TRUE);
                return TRUE;
            }
        }
    }
    else
    {
        slot      = AppendSlot(sh, tx);
        W->parent = slot;
    }

    // no similar - register _new_
    if (!slot)
    {
        wm_destroy(W);
        return FALSE;
    }
    slot->items.push_back(W);
    SetChanged(TRUE);
    return TRUE;
}

BOOL ESceneWallmarkTool::AddWallmark(const Fvector& start, const Fvector& dir)
{
    return AddWallmark_internal(start, dir, m_ShName, m_TxName, m_MarkWidth, m_MarkHeight, m_MarkRotate);
}

BOOL ESceneWallmarkTool::MoveSelectedWallmarkTo(const Fvector& start, const Fvector& dir)
{
    if (!m_Flags.is(flDrawWallmark))
        return 0;
    wallmark* wm = 0;
    for (WMSVecIt p_it = marks.begin(); p_it != marks.end(); p_it++)
    {
        for (WMVecIt m_it = (*p_it)->items.begin(); m_it != (*p_it)->items.end(); m_it++)
        {
            if ((*m_it)->flags.is(wallmark::flSelected))
            {
                if (wm)
                    return FALSE;
                wm = *m_it;
            }
        }
    }
    if ((0 != wm) && AddWallmark_internal(start, dir, wm->parent->sh_name, wm->parent->tx_name, wm->w, wm->h, wm->r))
    {
        // A move within 2 cm has already replaced the old entry in its slot.
        for (auto Slot : marks)
        {
            auto It = std::find(Slot->items.begin(), Slot->items.end(), wm);
            if (It == Slot->items.end())
                continue;
            wm_destroy(wm);
            *It = Slot->items.back();
            Slot->items.pop_back();
            break;
        }
        return TRUE;
    }
    return FALSE;
}

void ESceneWallmarkTool::FillPropObjects(LPCSTR pref, PropItemVec& items)
{
    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Draw Wallmarks"), &m_Flags, flDrawWallmark);
    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Alignment"), &m_Flags, flAxisAlign, "By Camera", "By World Axis");
    PHelper().CreateFloat(items, PrepareKey(pref, "Common\\Width"), &m_MarkWidth, 0.01f, 10.f);
    PHelper().CreateFloat(items, PrepareKey(pref, "Common\\Height"), &m_MarkHeight, 0.01f, 10.f);
    PHelper().CreateAngle(items, PrepareKey(pref, "Common\\Rotate"), &m_MarkRotate);
    PHelper().CreateChoose(items, PrepareKey(pref, "Common\\Shader"), &m_ShName, smEShader);
    PHelper().CreateChoose(items, PrepareKey(pref, "Common\\Texture"), &m_TxName, smTexture);
}

bool ESceneWallmarkTool::Validate(bool)
{
    bool bRes = true;

    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        if (slot->items.size())
        {
            if (!slot->shader || !slot->shader->inited())
            {
                Msg("& Wallmarks: Invalid or missing shader '%s'.", *slot->sh_name);
                bRes = false;
            }
        }
    }

    return bRes;
}

void ESceneWallmarkTool::GetStaticDesc(int& v_cnt, int& f_cnt, bool b_selected_only, bool b_cform)
{
    if (b_cform)
        return;
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
        {
            wallmark* W = *w_it;

            if (b_selected_only && !W->flags.test(wallmark::flSelected))
                continue;

            v_cnt += W->verts.size();
            f_cnt += W->verts.size() / 3;
        }
    }
}



bool ESceneWallmarkTool::ExportStatic(SceneBuilder* B, bool b_selected_only)
{
    for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
    {
        wm_slot* slot = *slot_it;
        for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
        {
            wallmark* W        = *w_it;
            if (b_selected_only && !W->flags.is(wallmark::flSelected))
                continue;
            int       sect_num = B->CalculateSector(W->bounds.P, W->bounds.R);
            int       m_id     = B->BuildMaterial(*slot->sh_name, COMPILER_SHADER, *slot->tx_name, 1, sect_num, false);
            if (m_id < 0 || m_id >= int(u16(-1)))
                return false;
            u32       f_cnt    = W->verts.size() / 3;
            for (u32 f_it = 0; f_it < f_cnt; f_it++, B->l_face_it++)
            {
                if (B->l_face_it >= B->l_face_cnt || B->l_vert_it > B->l_vert_cnt - 3)
                    return false;
                b_face& dst_f = B->l_faces[B->l_face_it];
                dst_f.dwMaterialGame = 0;
                for (u32 k = 0; k < 3; k++, B->l_vert_it++)
                {
                    LIT& src   = W->verts[f_it * 3 + k];
                    Fvector&  dst_v = B->l_verts[B->l_vert_it];
                    dst_v.set(src.p);
                    dst_f.v[k] = B->l_vert_it;
                    dst_f.t[k].set(src.t);
                    dst_f.dwMaterial = (u16)m_id;
                }
            }
        }
    }
    return true;
}

void ESceneWallmarkTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    // node tools
    AddControl(xr_new<TUI_ControlWallmarkAdd>(0, etaAdd, this));
    AddControl(xr_new<TUI_ControlWallmarkMove>(0, etaMove, this));
}

void ESceneWallmarkTool::RemoveControls()
{
    inherited::RemoveControls();
}

void ESceneWallmarkTool::GetBBox(Fbox& bb, bool bSelOnly)
{
    if (bSelOnly)
    {
        for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
        {
            wm_slot* slot = *slot_it;
            for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
            {
                wallmark* W = *w_it;
                if (W->flags.is(wallmark::flSelected))
                    bb.merge(W->bbox);
            }
        }
    }
    else
    {
        for (WMSVecIt slot_it = marks.begin(); slot_it != marks.end(); slot_it++)
        {
            wm_slot* slot = *slot_it;
            for (WMVecIt w_it = slot->items.begin(); w_it != slot->items.end(); w_it++)
                bb.merge((*w_it)->bbox);
        }
    }
}
