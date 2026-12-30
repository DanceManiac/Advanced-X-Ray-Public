// Roman-n/HybridXRay e9e52c53, xrETools/ETools.cpp (AI map queries).
#pragma once
#include "../../xrCDB/xrCDB.h"

namespace ETOOLS
{
    inline bool TestRayTriA(const Fvector& C, const Fvector& D, Fvector** p, float& u, float& v, float& range, bool bCull)
    {
        Fvector edge1, edge2, tvec, pvec, qvec;
        float   det, inv_det;
        // find vectors for two edges sharing vert0
        edge1.sub(*p[1], *p[0]);
        edge2.sub(*p[2], *p[0]);
        // begin calculating determinant - also used to calculate U parameter
        pvec.crossproduct(D, edge2);
        // if determinant is near zero, ray lies in plane of triangle
        det = edge1.dotproduct(pvec);
        if (bCull)
        {   // define TEST_CULL if culling is desired
            if (det < EPS)
                return false;
            tvec.sub(C, *p[0]);          // calculate distance from vert0 to ray origin
            u = tvec.dotproduct(pvec);   // calculate U parameter and test bounds
            if (u < 0.0 || u > det)
                return false;
            qvec.crossproduct(tvec, edge1);   // prepare to test V parameter
            v = D.dotproduct(qvec);           // calculate V parameter and test bounds
            if (v < 0.0 || u + v > det)
                return false;
            range   = edge2.dotproduct(qvec);   // calculate t, scale parameters, ray intersects triangle
            inv_det = 1.0f / det;
            range *= inv_det;
            u *= inv_det;
            v *= inv_det;
        }
        else
        {   // the non-culling branch
            if (det > -EPS && det < EPS)
                return false;
            inv_det = 1.0f / det;
            tvec.sub(C, *p[0]);                    // calculate distance from vert0 to ray origin
            u = tvec.dotproduct(pvec) * inv_det;   // calculate U parameter and test bounds
            if (u < 0.0f || u > 1.0f)
                return false;
            qvec.crossproduct(tvec, edge1);     // prepare to test V parameter
            v = D.dotproduct(qvec) * inv_det;   // calculate V parameter and test bounds
            if (v < 0.0f || u + v > 1.0f)
                return false;
            range = edge2.dotproduct(qvec) * inv_det;   // calculate t, ray intersects triangle
        }
        return true;
    }
    inline bool TestRayTri2(const Fvector& C, const Fvector& D, Fvector* p, float& range)
    {
        Fvector edge1, edge2, tvec, pvec, qvec;
        float   det, inv_det, u, v;

        // find vectors for two edges sharing vert0
        edge1.sub(p[1], p[0]);
        edge2.sub(p[2], p[0]);
        // begin calculating determinant - also used to calculate U parameter
        pvec.crossproduct(D, edge2);
        // if determinant is near zero, ray lies in plane of triangle
        det = edge1.dotproduct(pvec);

        if (_abs(det) < EPS_S)
        {
            range = -1;
            return false;
        }
        inv_det = 1.0f / det;
        tvec.sub(C, p[0]);                          // calculate distance from vert0 to ray origin
        u = tvec.dotproduct(pvec) * inv_det;        // calculate U parameter and test bounds
        qvec.crossproduct(tvec, edge1);             // prepare to test V parameter
        range = edge2.dotproduct(qvec) * inv_det;   // calculate t, ray intersects plane
        if (u < 0.0f || u > 1.0f)
            return false;
        v = D.dotproduct(qvec) * inv_det;   // calculate V parameter and test bounds
        if (v < 0.0f || u + v > 1.0f)
            return false;
        return true;
    }
    inline CDB::Collector* create_collector()
    {
        return xr_new<CDB::Collector>();
    }
    inline void collector_add_face_d(CDB::Collector* CL, const Fvector& v0, const Fvector& v1, const Fvector& v2, u32 dummy)
    {
        CL->add_face_D(v0, v1, v2, dummy);
    }
    inline void destroy_collector(CDB::Collector*& M)
    {
        xr_delete(M);
    }
    inline CDB::MODEL* create_model(Fvector* V, int Vcnt, CDB::TRI* T, int Tcnt)
    {
        CDB::MODEL* M = xr_new<CDB::MODEL>();
        M->build(V, Vcnt, T, Tcnt);
        return M;
    }
    inline CDB::MODEL* create_model_cl(CDB::Collector* CL)
    {
        return create_model(CL->getV(), CL->getVS(), CL->getT(), CL->getTS());
    }
    inline void destroy_model(CDB::MODEL*& M)
    {
        xr_delete(M);
    }
}
