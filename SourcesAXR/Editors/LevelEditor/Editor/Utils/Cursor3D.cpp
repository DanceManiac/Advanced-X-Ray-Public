#include "../UI_LevelMain.h"
#include "../../Scene/Scene.h"
#include "../../../xrECore/Editor/EditObject.h"
#include "../../../xrECore/Editor/pick_defs.h"
#include "../../../../Include/xrRender/DrawUtils.h"
#include "../../../../Include/xrAPI/xrAPI.h"
#include "Cursor3D.h"



C3DCursor::C3DCursor()
{
    m_Visible      = false;
    dwColor        = 0xffffffff;
    brush_radius   = 1.f;
    brush_up_depth = 1.f;
    brush_dn_depth = 20.f;
    SetBrushSegment();
    eStyle = csLasso;
}

C3DCursor::~C3DCursor()
{
    m_RenderBuffer.clear();
}

void C3DCursor::SetBrushSegment(float segment)
{
    m_RenderBuffer.resize(segment);
    d_angle = float(PI_MUL_2) / float(segment);
}

void C3DCursor::SetColor(Fcolor& c)
{
    dwColor = c.get();
}

void C3DCursor::GetPickPoint(Fvector& src, Fvector& dst, Fvector* N)
{
    Fvector      start;
    SRayPickInfo pinf;
    start.set(src);
    start.y += brush_up_depth;
    pinf.inf.range = brush_up_depth + brush_dn_depth;
    pinf.pt.set(src);
    Fvector pick_dir;
    pick_dir.set(0, -1, 0);
    if (LUI->Scene.RayPick(pinf.inf.range, start, pick_dir, &pinf))
    {
        dst.set(pinf.pt);
        if (N)
        {
            Fvector verts[3];
            pinf.e_obj->GetFaceWorld(pinf.s_obj->Transform(), pinf.e_mesh, pinf.inf.id, verts);
            N->mknormal(verts[0], verts[1], verts[2]);
        }
    }
    else
    {
        dst.set(src);
        if (N)
            N->set(0, 1, 0);
    }
}

void C3DCursor::Render()
{
    if (m_Visible && !LUI->Camera.IsMoving())
    {
        SRayPickInfo pinf;
        Fvector      start, dir, N, D;
        Ivector2     pt;
        // start_pt=UI->GetD3DWindow()->ScreenToClient(start_pt);
        pt = LUI->GetRenderMousePosition();
        LUI->Camera.MouseRayFromPoint(start, dir, pt);
        if (LUI->PickGround(pinf.pt, start, dir, -1))
        {
            N.set(0, 1, 0);
            D.set(0, 0, 1);

            switch (eStyle)
            {
                case csLasso:
                {
                    Fmatrix m_ViewMat;
                    Fvector at;
                    at.sub(pinf.pt, N);
                    m_ViewMat.build_camera(pinf.pt, at, D);
                    m_ViewMat.invert();
                    Fvector p;
                    float   s_a = 0;
                    for (u32 idx = 0; idx < m_RenderBuffer.size(); s_a += d_angle, idx++)
                    {
                        p.set(cosf(s_a) * brush_radius, sinf(s_a) * brush_radius, 0);
                        m_ViewMat.transform(p);
                        GetPickPoint(p, m_RenderBuffer[idx], NULL);
                    }

                    //                UI->D3D_RenderNearer(0.0001);
                    for (size_t Index = 0; Index < m_RenderBuffer.size(); ++Index)
                        DU->DrawLine(m_RenderBuffer[Index], m_RenderBuffer[(Index + 1) % m_RenderBuffer.size()], dwColor);
                    //                UI->D3D_ResetNearer();
                }
                break;
                case csPoint:
                {
                    const float Depth = start.distance_to(pinf.pt);
                    const float Pixel = 2.f * Depth * tanf(deg2rad(LUI->Camera.FOV()) * 0.5f) / LUI->GetRenderHeight();
                    DU->DrawCross(pinf.pt, Pixel, dwColor);
                }
                break;
            }
        }
    }
}

bool C3DCursor::PrepareBrush()
{
    SRayPickInfo pinf;
    bool         bPickObject, bPickGround = false;
    Fvector      N, D;
    const Ivector2 pt = LUI->GetRenderMousePosition();
    pinf.inf.range = LUI->ZFar();
    LUI->Camera.MouseRayFromPoint(brush_start, brush_dir, pt);
    bPickObject = !!LUI->Scene.RayPick(pinf.inf.range, brush_start, brush_dir, &pinf);
    if (!bPickObject)
        bPickGround = LUI->PickGround(pinf.pt, brush_start, brush_dir);
    if (bPickObject || bPickGround)
    {
        N.set(0, 1, 0);
        D.set(0, 0, 1);
        Fvector at;
        at.sub(pinf.pt, N);
        brush_mat.build_camera(pinf.pt, at, D);
        brush_mat.invert();
        return true;
    }
    return false;
}

void C3DCursor::GetRandomBrushPos(Fvector& pos, Fvector& norm)
{
    Fvector      p, start, dir;
    SRayPickInfo pinf;
    float        s_a  = Random.randF(PI_MUL_2);
    float        dist = sqrtf(Random.randF()) * brush_radius;
    p.set(cosf(s_a) * dist, sinf(s_a) * dist, 0);
    brush_mat.transform(p);
    GetPickPoint(p, pos, &norm);
}
