// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/UI_LevelMain.cpp.
#include "UI_LevelMain.h"
#include "../../xrECore/Editor/UI_ToolsCustom.h"
#include "../../xrECore/Editor/EditorPreferences.h"
#include "../../xrECore/Editor/UIRenderForm.h"
#include "../../xrECore/Editor/EditObject.h"
#include "../../xrECore/Editor/pick_defs.h"
#include "../../../xrCDB/Frustum.h"
#include "../UI/UIMainForm.h"
#include "../Scene/Scene.h"
#include "Utils/Cursor3D.h"
#include "Utils/LevelPreferences.h"
#include "../Scene/SceneSummaryInfo.h"
#include "../../../xrEngine/device.h"
#include "../../../xrSound/Sound.h"
#pragma push_macro("DLL_API")
#undef DLL_API
#define DLL_API
#include "../../../xrEngine/EngineAPI.h"
#pragma pop_macro("DLL_API")
#include "../../../xrEngine/EventAPI.h"
#include "../../../xrEngine/IGame_Level.h"

CLevelMain* LUI = nullptr;

CLevelMain::CLevelMain(EScene& Level) : Scene(Level)
{
    LUI = this;
    m_Cursor = xr_new<C3DCursor>();
    EPrefs = xr_new<CLevelPreferences>();
}

CLevelMain::~CLevelMain()
{
    xr_delete(EPrefs);
    xr_delete(m_Cursor);
    LUI = nullptr;
}

bool CLevelMain::ApplyShortCut(DWORD Key, TShiftState Shift)
{
    if (IsPlayInEditor())
        return true;
    return inherited::ApplyShortCut(Key, Shift);
}

bool CLevelMain::ApplyGlobalShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyGlobalShortCut(Key, Shift);
}

void RetrieveSceneObjPointAndNormal(Fvector& hitpoint, Fvector* hitnormal, const SRayPickInfo& pinf, int bSnap)
{
    if (pinf.e_mesh == 0)
    {
        hitpoint = pinf.pt;
        if (hitnormal && pinf.visual_inf.K)
            *hitnormal = pinf.visual_inf.normal;
        return;
    }
    if (Tools->GetSettings(etfVSnap) && bSnap)
    {
        Fvector pn;
        float   u = pinf.inf.u;
        float   v = pinf.inf.v;
        float   w = 1 - (u + v);
        Fvector verts[3];
        pinf.e_obj->GetFaceWorld(pinf.s_obj->Transform(), pinf.e_mesh, pinf.inf.id, verts);

        if ((w > u) && (w > v))
            pn.set(verts[0]);
        else if ((u > w) && (u > v))
            pn.set(verts[1]);
        else
            pn.set(verts[2]);

        if (pn.distance_to(pinf.pt) < Tools->m_MoveSnap)
            hitpoint.set(pn);
        else
            hitpoint.set(pinf.pt);
    }
    else
    {
        hitpoint.set(pinf.pt);
    }

    if (hitnormal)
    {
        Fvector verts[3];
        pinf.e_obj->GetFaceWorld(pinf.s_obj->Transform(), pinf.e_mesh, pinf.inf.id, verts);
        hitnormal->mknormal(verts[0], verts[1], verts[2]);
    }
}

bool CLevelMain::ScenePickObjectGeometry(Fvector& hitpoint, const Fvector& start, const Fvector& direction, int bSnap, Fvector* hitnormal)
{
    SRayPickInfo pinf;
    float Range = Camera._Zfar();
    if (!Scene.RayPick(Range, start, direction, &pinf))
        return false;
    RetrieveSceneObjPointAndNormal(hitpoint, hitnormal, pinf, bSnap);
    return true;
}

bool PickGrid(Fvector& hitpoint, const Fvector& start, const Fvector& direction, int bSnap, Fvector* hitnormal)
{
    // pick grid
    Fvector normal;
    normal.set(0, 1, 0);
    float clcheck = direction.dotproduct(normal);

    if (fis_zero(clcheck))
        return false;

    float alpha = -start.dotproduct(normal) / clcheck;

    if (alpha <= 0)
        return false;

    hitpoint.x = start.x + direction.x * alpha;
    hitpoint.y = start.y + direction.y * alpha;
    hitpoint.z = start.z + direction.z * alpha;

    if (Tools->GetSettings(etfGSnap) && bSnap)
    {
        hitpoint.x = snapto(hitpoint.x, Tools->m_MoveSnap);
        hitpoint.z = snapto(hitpoint.z, Tools->m_MoveSnap);
        hitpoint.y = 0.f;
    }

    if (hitnormal)
        hitnormal->set(0, 1, 0);
    return true;
}

bool CLevelMain::PickGround(Fvector& hitpoint, const Fvector& start, const Fvector& direction, int bSnap, Fvector* hitnormal)
{
    VERIFY(m_bReady);

    EEditorState est = GetEState();
    if (est != esEditLibrary && est != esEditScene)
        return false;

    // pick object geometry
    if ((bSnap == -1) || (Tools->GetSettings(etfOSnap) && (bSnap == 1)))
    {
        bool b = est == esEditScene && ScenePickObjectGeometry(hitpoint, start, direction, bSnap, hitnormal);
        if (b)
            return true;
    }

    return PickGrid(hitpoint, start, direction, bSnap, hitnormal);
}

bool CLevelMain::SelectionFrustum(CFrustum& frustum)
{
    VERIFY(m_bReady);
    Fvector  st, d, p[4];
    Ivector2 pt[4];

    float    depth = 0;

    float    x1 = m_StartCp.x, x2 = m_CurrentCp.x;
    float    y1 = m_StartCp.y, y2 = m_CurrentCp.y;

    if (!(x1 != x2 && y1 != y2))
        return false;

    pt[0].set(_min(x1, x2), _min(y1, y2));
    pt[1].set(_max(x1, x2), _min(y1, y2));
    pt[2].set(_max(x1, x2), _max(y1, y2));
    pt[3].set(_min(x1, x2), _max(y1, y2));

    SRayPickInfo pinf;
    for (int i = 0; i < 4; i++)
    {
        Camera.MouseRayFromPoint(st, d, pt[i]);
        if (EPrefs->bp_lim_depth)
        {
            pinf.inf.range = Camera._Zfar();   // max pick range
            if (Scene.RayPick(pinf.inf.range, st, d, &pinf))
                if (pinf.inf.range > depth)
                    depth = pinf.inf.range;
        }
    }
    if (depth < Camera._Znear())
        depth = Camera._Zfar();
    else
        depth += EPrefs->bp_depth_tolerance;

    for (int i = 0; i < 4; i++)
    {
        Camera.MouseRayFromPoint(st, d, pt[i]);
        p[i].mad(st, d, depth);
    }

    Fvector pos = Camera.GetPosition();
    frustum.CreateFromPoints(p, 4, pos);

    Fplane P;
    P.build(p[0], p[1], p[2]);
    if (P.classify(st) > 0)
        P.build(p[2], p[1], p[0]);
    frustum._add(P);

    return true;
}

Ivector2 CLevelMain::GetRenderMousePosition() const
{
    return MainForm->GetRenderForm()->GetMousePos();
}

bool CLevelMain::KeyDown(WORD Key, TShiftState Shift)
{
    return TUI::KeyDown(Key, Shift);
}

char* CLevelMain::GetCaption()
{
    static char Untitled[] = "noname";
    return Tools && !Tools->m_LastFileName.empty() ? &Tools->m_LastFileName[0] : Untitled;
}

void CLevelMain::ResetStatus()
{
    Status.clear();
}

void CLevelMain::SetStatus(LPCSTR Text, bool Log)
{
    if (Status == (Text ? Text : ""))
        return;
    Status = Text ? Text : "";
    if (Log && !Status.empty())
        ELog.Msg(mtInformation, "%s", Status.c_str());
}

void CLevelMain::OutCameraPos()
{
    CameraPosition = Camera.GetPosition();
}

void CLevelMain::OutUICursorPos()
{
    CursorPosition = m_CurrentCp;
}

void CLevelMain::OutGridSize()
{
    GridSize = EPrefs->grid_cell_size;
}

void CLevelMain::OutInfo()
{
    SelectionInfo = Tools->GetInfo();
}

void CLevelMain::OnStats(CGameFont*)
{
    OutCameraPos();
    OutUICursorPos();
    OutGridSize();
    OutInfo();
    Msg("* Level Editor: C: %.1f, %.1f, %.1f; Cur: %d, %d; Grid: %.1f; %s",
        CameraPosition.x, CameraPosition.y, CameraPosition.z, CursorPosition.x, CursorPosition.y,
        GridSize, SelectionInfo.c_str());
}

void CLevelMain::LoadSettings(CInifile* I)
{
    inherited::LoadSettings(I);
    SSceneSummary::Load(I);
}

void CLevelMain::SaveSettings(CInifile* I)
{
    inherited::SaveSettings(I);
    SSceneSummary::Save(I);
}

bool CLevelMain::IsPlayInEditor()
{
    return g_pGameLevel != nullptr;
}

HICON CLevelMain::EditorIcon()
{
    const auto Icon = reinterpret_cast<HICON>(SendMessage(Device.m_hWnd, WM_GETICON, ICON_BIG, 0));
    return Icon ? Icon : reinterpret_cast<HICON>(GetClassLongPtr(Device.m_hWnd, GCLP_HICON));
}
