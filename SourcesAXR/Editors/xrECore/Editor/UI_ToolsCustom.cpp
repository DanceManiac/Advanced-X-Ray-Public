// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UI_ToolsCustom.cpp
#include "UI_ToolsCustom.h"
#include "EditorPreferences.h"
#include "EditObject.h"
#include "pick_defs.h"
#include "../../../xrEngine/device.h"
#include "../../../Include/xrRender/DrawUtils.h"

CToolCustom* Tools = 0;

CToolCustom::CToolCustom(xrGameMaterialLibraryInterface& Materials) : MaterialLibrary(Materials)
{
    m_bReady = false;
    m_Action = etaSelect;
    m_Settings.assign(etfNormalAlign | etfGSnap | etfOSnap | etfMTSnap | etfVSnap | etfASnap | etfMSnap | etfScaleFixed);
    m_Axis            = etAxisZX;
    fFogness          = 0.9f;
    dwFogColor        = 0xffffffff;
    m_pAxisMoveObject = NULL;
    m_axis_xform      = Fidentity;
}


CToolCustom::~CToolCustom() { xr_delete(m_pAxisMoveObject); }


bool CToolCustom::OnCreate()
{
    m_bReady = true;

    SetAction(etaSelect);
    return true;
}

void CToolCustom::OnDestroy()
{
    xr_delete(m_pAxisMoveObject);
    VERIFY(m_bReady);
    m_bReady = false;
}


void CToolCustom::SetAction(ETAction action)
{
    switch (action)
    {
        case etaSelect:
            m_bHiddenMode = false;
            break;
        case etaAdd:
        case etaMove:
        case etaRotate:
        case etaScale:
            m_bHiddenMode = true;
            break;
    }
    m_Action = action;
    

    if (m_Action == etaMove)
    {
        if (!m_pAxisMoveObject && EPrefs->tools_show_move_axis)
        {
            string_path Path;
            if (FS.exist(Path, "$objects$", "editor\\axis.object"))
            {
                m_pAxisMoveObject = xr_new<CEditableObject>(std::ref(MaterialLibrary));
                if (m_pAxisMoveObject->Load(Path))
                    m_Axis = etAxisUndefined;
                else
                    xr_delete(m_pAxisMoveObject);
            }
        }
    }
    else
    {
        if (m_pAxisMoveObject)
            xr_delete(m_pAxisMoveObject);
    }

    UI->RedrawScene();
    ExecCommand(COMMAND_REFRESH_UI_BAR);
}

void CToolCustom::SetAxis(ETAxis axis)
{
    m_Axis = axis;
    UI->RedrawScene();
    ExecCommand(COMMAND_REFRESH_UI_BAR);
}

void CToolCustom::SetSettings(u32 mask, BOOL val)
{
    m_Settings.set(mask, val);
    UI->RedrawScene();
    ExecCommand(COMMAND_REFRESH_UI_BAR);
}

bool CToolCustom::MouseStart(TShiftState Shift)
{
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
            if (etAxisY == m_Axis)
            {
                m_MoveXVector.set(0, 0, 0);
                m_MoveYVector.set(0, 1, 0);
            }
            else
            {
                m_MoveXVector.set(UI->Camera.GetRight());
                m_MoveXVector.y = 0;
                m_MoveYVector.set(UI->Camera.GetDirection());
                m_MoveYVector.y = 0;
                m_MoveXVector.normalize_safe();
                m_MoveYVector.normalize_safe();
            }
            m_MoveReminder.set(0, 0, 0);
            m_MovedAmount.set(0, 0, 0);
            break;
        case etaRotate:
            m_RotateCenter.set(0, 0, 0);
            m_RotateVector.set(0, 0, 0);
            if (etAxisX == m_Axis)
                m_RotateVector.set(1, 0, 0);
            else if (etAxisY == m_Axis)
                m_RotateVector.set(0, 1, 0);
            else if (etAxisZ == m_Axis)
                m_RotateVector.set(0, 0, 1);
            m_fRotateSnapValue = 0;
            m_RotateAmount     = 0;
            break;
        case etaScale:
            m_ScaleAmount.set(0, 0, 0);
            m_fScaleFixedValue.set(0, 0, 0);
            break;
    }

    if (m_Action == etaMove && m_pAxisMoveObject)
    {
        Fmatrix inv_parent;
        inv_parent.invert(m_axis_xform);
        Fvector      start_point, start_dir;
        float        dist;
        SRayPickInfo pinfo;

        start_point = UI->m_CurrentRStart;
        start_dir   = UI->m_CurrentRDir;
        dist        = 10000;
        m_pAxisMoveObject->RayPick(dist, start_point, start_dir, inv_parent, &pinfo);
        if (pinfo.e_mesh)
        {
            LPCSTR mn = pinfo.e_mesh->m_Name.c_str();
            if (0 == stricmp(mn, "axis_x"))
                SetAxis(etAxisX);
            else if (0 == stricmp(mn, "axis_y"))
                SetAxis(etAxisY);
            else if (0 == stricmp(mn, "axis_z"))
                SetAxis(etAxisZ);
            else if (0 == stricmp(mn, "center"))
                SetAxis(etAxisZX);
            else
                R_ASSERT2(0, "fix axis name");
        };
    }

    return m_bHiddenMode;
}

bool CToolCustom::MouseEnd(TShiftState Shift)
{
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
            if (EPrefs->tools_show_move_axis)
                m_Axis = etAxisUndefined;
            break;
        case etaRotate:
            break;
        case etaScale:
            break;
    }
    return true;
}

void CToolCustom::MouseMove(TShiftState Shift)
{
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
        {
            m_MovedAmount.mul(m_MoveXVector, UI->m_MouseSM * UI->m_DeltaCpH.x);
            m_MovedAmount.mad(m_MoveYVector, -UI->m_MouseSM * UI->m_DeltaCpH.y);

            if (m_Settings.is(etfMSnap))
            {
                CHECK_SNAP(m_MoveReminder.x, m_MovedAmount.x, m_MoveSnap);
                CHECK_SNAP(m_MoveReminder.y, m_MovedAmount.y, m_MoveSnap);
                CHECK_SNAP(m_MoveReminder.z, m_MovedAmount.z, m_MoveSnap);
            }

            if (!(etAxisX == m_Axis) && !(etAxisZX == m_Axis))
                m_MovedAmount.x = 0.f;
            if (!(etAxisZ == m_Axis) && !(etAxisZX == m_Axis))
                m_MovedAmount.z = 0.f;
            if (!(etAxisY == m_Axis))
                m_MovedAmount.y = 0.f;
        }
        break;
        case etaRotate:
        {
            m_RotateAmount = -UI->m_DeltaCpH.x * UI->m_MouseSR;
            if (m_Settings.is(etfASnap))
                CHECK_SNAP(m_fRotateSnapValue, m_RotateAmount, m_RotateSnapAngle);
        }
        break;
        case etaScale:
        {
            if (m_Settings.is(etfScaleFixed))
            {
                CHECK_SNAP(m_fScaleFixedValue.x, m_ScaleAmount.x, m_ScaleFixed);
                CHECK_SNAP(m_fScaleFixedValue.y, m_ScaleAmount.y, m_ScaleFixed);
                CHECK_SNAP(m_fScaleFixedValue.z, m_ScaleAmount.z, m_ScaleFixed);
            }
            float dy = UI->m_DeltaCpH.x * UI->m_MouseSS;
            if (dy > 1.f)
                dy = 1.f;
            else if (dy < -1.f)
                dy = -1.f;

            m_ScaleAmount.set(dy, dy, dy);

            if (m_Settings.is(etfNUScale))
            {
                if (!(etAxisX == m_Axis) && !(etAxisZX == m_Axis))
                    m_ScaleAmount.x = 0.f;
                if (!(etAxisZ == m_Axis) && !(etAxisZX == m_Axis))
                    m_ScaleAmount.z = 0.f;
                if (!(etAxisY == m_Axis))
                    m_ScaleAmount.y = 0.f;
            }
        }
        break;
    }
}

void CToolCustom::GetCurrentFog(u32& fog_color, float& s_fog, float& e_fog)
{
    s_fog     = UI->ViewFlags.is(rsFog) ? (1.0f - fFogness) * 0.85f * UI->ZFar() : 0.99f * UI->ZFar();
    e_fog     = UI->ViewFlags.is(rsFog) ? 0.91f * UI->ZFar() : UI->ZFar();
    fog_color = dwFogColor;
}

void CToolCustom::RenderEnvironment() {}

void CToolCustom::Clear()
{
    ClearDebugDraw();
}

void CToolCustom::Render()
{

    string64 temp;
    int       cnt = 0;
    for (SDebugDraw::PointIt vit = m_DebugDraw.m_Points.begin(); vit != m_DebugDraw.m_Points.end(); ++vit)
    {
        LPCSTR s = NULL;
        if (vit->i)
        {
            xr_sprintf(temp, "P: %d", cnt++);
            s = temp;
        }

        if (vit->descr.size())
        {
            s = vit->descr.c_str();
        }
        DU->dbgDrawVert(vit->p[0], vit->c, s ? s : "");
    }
    cnt = 0;
    for (SDebugDraw::LineIt eit = m_DebugDraw.m_Lines.begin(); eit != m_DebugDraw.m_Lines.end(); eit++)
    {
        if (eit->i)
            xr_sprintf(temp, "L: %d", cnt++);
        DU->dbgDrawEdge(eit->p[0], eit->p[1], eit->c, eit->i ? temp : "");
    }
    cnt = 0;
    for (SDebugDraw::FaceIt fwit = m_DebugDraw.m_WireFaces.begin(); fwit != m_DebugDraw.m_WireFaces.end(); fwit++)
    {
        if (fwit->i)
            xr_sprintf(temp, "F: %d", cnt++);
        DU->dbgDrawFace(fwit->p[0], fwit->p[1], fwit->p[2], fwit->c, fwit->i ? temp : "");
    }
    cnt = 0;
    if (!m_DebugDraw.m_SolidFaces.empty())
    {

        for (SDebugDraw::FaceIt fsit = m_DebugDraw.m_SolidFaces.begin(); fsit != m_DebugDraw.m_SolidFaces.end(); fsit++)
            DU->DrawFace(fsit->p[0], fsit->p[1], fsit->p[2], fsit->c, fsit->c, TRUE, FALSE);

    }
    cnt = 0;
    for (SDebugDraw::OBBVecIt oit = m_DebugDraw.m_OBB.begin(); oit != m_DebugDraw.m_OBB.end(); oit++)
    {
        xr_sprintf(temp, "OBB: %d", cnt++);
        DU->DrawOBB(Fidentity, *oit, 0x2F00FF00, 0xFF00FF00);
        DU->OutText(oit->m_translate, temp, 0xffff0000, 0x0000000);
    }

    if (m_pAxisMoveObject && GetSelectionPosition(m_axis_xform) &&
        Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
            CEditorRenderDevice::Solid, true, true))
    {
        const auto& Meshes = m_pAxisMoveObject->Meshes();
        for (size_t Index = 0; Index < Meshes.size(); ++Index)
            if (m_Axis == Index || Index == etAxisZX || (m_Axis == etAxisZX && (Index == etAxisX || Index == etAxisZ)) || m_Axis == etAxisUndefined)
                Meshes[Index].Render(Graphics, m_axis_xform, *m_pAxisMoveObject);
        Graphics.End();
    }
}
