// Roman-n/HybridXRay e9e52c53, pDomain.cpp and ParticleEffectActionsImpl.cpp
#include "ParticleEffectActions.h"
#include "../../xrParticles/noise.h"
#include "../../Include/xrRender/DebugRender.h"
#define ECORE_API
#include "../../Include/xrRender/DrawUtils.h"
#undef ECORE_API

using namespace PAPI;

void PDomain::Render(u32 clr, const Fmatrix& parent, const SParticleView& View)
{
    if (!flags.is(flRenderable))
        return;
    u32 clr_s = subst_alpha(clr, 0x60);
    u32 clr_w = subst_alpha(clr, 0xff);
    View.Cache.CacheSetXformWorld(parent);
    switch (type)
    {
        case PDPoint:
            View.Draw.DrawCross(v[0], 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, clr_w);
            break;
        case PDLine:
            View.Draw.DrawCross(v[0], 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, clr_w);
            View.Draw.DrawCross(v[1], 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, clr_w);
            View.Draw.DrawLine(v[0], v[1], clr_w);
            break;
        case PDTriangle:
            View.Draw.DrawFace(v[0], v[1], v[2], clr_s, clr_w, true, true);
            break;
        case PDPlane:
        {
            Fvector2 sz = {100.f, 100.f};
            View.Draw.DrawPlane(v[0], v[1], sz, clr_s, clr_w, true, true, true);
        }
        break;
        case PDBox:
            View.Draw.DrawAABB(v[0], v[1], clr_s, clr_w, true, true);
            break;
        case PDSphere:
            View.Draw.DrawSphere(parent, v[0], f[4], clr_s, clr_w, true, true);
            View.Draw.DrawSphere(parent, v[0], f[3], clr_s, clr_w, true, true);
            break;
        case PDCylinder:
        {
            Fvector c, d;
            float   h = d.sub(v[1], v[0]).magnitude();
            c.add(v[0], v[1]).div(2.f);
            if (!fis_zero(h))
            {
                d.div(h);
                View.Draw.DrawCylinder(parent, c, d, h, f[6], clr_s, clr_w, true, true);
                View.Draw.DrawCylinder(parent, c, d, h, f[7], clr_s, clr_w, true, true);
            }
        }
        break;
        case PDCone:
        {
            Fvector d;
            float   h = d.sub(v[1], v[0]).magnitude();
            if (!fis_zero(h))
            {
                d.div(h);
                View.Draw.DrawCone(parent, v[0], d, h, f[6], clr_s, clr_w, true, true);
                View.Draw.DrawCone(parent, v[0], d, h, f[7], clr_s, clr_w, true, true);
            }
        }
        break;
        case PDBlob:
            View.Draw.DrawCross(v[0], f[3], f[3], f[3], f[3], f[3], f[3], clr);
            break;
        case PDDisc:
            View.Draw.DrawCylinder(parent, v[0], v[1], 0.f, f[6], clr_s, clr_w, true, true);
            View.Draw.DrawCylinder(parent, v[0], v[1], 0.f, f[7], clr_s, clr_w, true, true);
            break;
        case PDRectangle:
            View.Draw.DrawRectangle(v[0], v[1], v[2], clr_s, clr_w, true, true);
            break;
    }
}
void EParticleAction::Render(const Fmatrix& parent, const SParticleView& View)
{
    for (PDomainMapIt it = domains.begin(); it != domains.end(); it++)
        it->second.Render(it->second.clr, parent, View);
}
void EPAJet::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
    View.Cache.CacheSetXformWorld(parent);
    View.Draw.DrawCross(_vector("Center").val, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0x600000ff);
}

void EPAOrbitLine::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
    View.Cache.CacheSetXformWorld(parent);
    Fvector p0, p1;
    p0 = _vector("Position").val;
    p1.add(p0, _vector("Axis").val);
    View.Draw.DrawCross(p0, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0x6000ff00);
    View.Draw.DrawCross(p1, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0x6000ff00);
    View.Draw.DrawLine(p0, p1, 0x6000ff00);
}

void EPAOrbitPoint::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
    View.Cache.CacheSetXformWorld(parent);
    View.Draw.DrawCross(_vector("Center").val, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0x6000ff00);
}

void EPAScatter::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
    View.Cache.CacheSetXformWorld(parent);
    View.Draw.DrawCross(_vector("Center").val, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f, 0x600000ff);
}

void EPAVortex::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
}
static const int detail = 16;
struct Stp
{
    Fvector p;
    Fcolor  c;
    Stp(const Fvector& _p, const Fcolor& _c): p(_p), c(_c) {}
};

DEFINE_VECTOR(Stp, StpVec, StpVecIt);
void EPATurbulence::Render(const Fmatrix& parent, const SParticleView& View)
{
    EParticleAction::Render(parent, View);
    Fvector vec;
    int     i, j, k;
    int     kb;
    int     ke;
    Fcolor  clr;

    float   draw_area = 1;
    float   csz       = ((draw_area * 2.f) / detail) / 2.f;
    bool    draw_p = true, draw_n = true;
    StpVec pts;
    pts.reserve(detail * detail * detail);

    age += View.Delta;
    // fill
    float nval[detail][detail][detail];
    {
        for (i = 0; i < detail; i++)
        {
            for (j = 0; j < detail; j++)
            {
                for (k = 0; k < detail; k++)
                {
                    Fvector& offs = _vector("Movement").val;
                    vec[0]        = (((float)i / (float)detail) - 0.5) * 2.0 * (float)draw_area + offs.x * age;
                    vec[1]        = (((float)j / (float)detail) - 0.5) * 2.0 * (float)draw_area + offs.y * age;
                    vec[2]        = (((float)k / (float)detail) - 0.5) * 2.0 * (float)draw_area + offs.z * age;
                    nval[i][j][k] = fractalsum3(vec, _float("Frequency").val, _int("Octaves").val);
                }
            }
        }
    }

    for (i = 0; i < detail; i++)
    {
        for (j = 0; j < detail; j++)
        {
            // if(1){
            kb = 0;
            ke = detail;
            // }else{
            // kb = detail/2;
            // ke = detail/2+1;
            // }
            for (k = kb; k < ke; k++)
            {
                vec[0] = (((float)i / (float)detail) - 0.5) * 2.0 * draw_area;
                vec[1] = (((float)j / (float)detail) - 0.5) * 2.0 * draw_area;
                vec[2] = (((float)k / (float)detail) - 0.5) * 2.0 * draw_area;

                clr.set(0, 0, 0, 0);
                if (draw_p && draw_n)
                {
                    if (nval[i][j][k] > 0.0)
                    {
                        clr.r = nval[i][j][k];
                        clr.a = nval[i][j][k];
                    }
                    else
                    {
                        clr.b = fabs(nval[i][j][k]);
                        clr.a = fabs(nval[i][j][k]);
                    }
                }
                else if (draw_p)
                {
                    if (nval[i][j][k] > 0.0)
                        clr.set(nval[i][j][k]);
                }
                else if (draw_n)
                {
                    if (nval[i][j][k] < 0.0)
                        clr.set(fabs(nval[i][j][k]));
                }
                pts.push_back(Stp(vec, clr));
            }
        }
    }
    std::sort(pts.begin(), pts.end(), [&](const Stp& x, const Stp& y)
    {
        return View.Eye.distance_to_sqr(x.p) > View.Eye.distance_to_sqr(y.p);
    });
    View.Cache.CacheSetXformWorld(Fidentity);
    for (StpVecIt it = pts.begin(); it != pts.end(); it++)
        View.Draw.DrawCross(it->p, csz, csz, csz, csz, csz, csz, it->c.get(), false);
}
