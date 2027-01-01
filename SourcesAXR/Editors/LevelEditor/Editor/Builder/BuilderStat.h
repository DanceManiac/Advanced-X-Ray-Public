// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/BuilderRemote.cpp
#pragma once
#include "../../../xrECore/Engine/Image.h"

class CSceneStat
{
    Fvector bb_min;
    u32     bb_sx, bb_sz;

    u32     max_svert;
    U32Vec  svertices;
    u32&    svertex(u32 ix, u32 iz)
    {
        VERIFY((ix < bb_sx) && (iz < bb_sz));
        return svertices[iz * bb_sx + ix];
    }

    u32    max_muvert;
    U32Vec muvertices;
    u32&   muvertex(u32 ix, u32 iz)
    {
        VERIFY((ix < bb_sx) && (iz < bb_sz));
        return muvertices[iz * bb_sx + ix];
    }

public:
    CSceneStat(const Fbox& bb)
    {
        Fvector sz;
        bb.getsize(sz);
        bb_sx = iFloor(sz.x + 1.f);
        bb_sz = iFloor(sz.z + 1.f);
        bb_min.set(bb.min);
        max_svert = 0;
        svertices.resize(bb_sx * bb_sz, 0);
        max_muvert = 0;
        muvertices.resize(bb_sx * bb_sz, 0);
    }
    void add_svert(const Fvector& p)
    {
        u32  ix = clampr(iFloor(p.x - bb_min.x), 0, int(bb_sx - 1));
        u32  iz = clampr(iFloor(p.z - bb_min.z), 0, int(bb_sz - 1));
        u32& v  = svertex(ix, iz);
        v++;
        if (v > max_svert)
            max_svert = v;
    }
    void add_muvert(const Fmatrix& parent, const Fvector& _p)
    {
        Fvector p;
        parent.transform_tiny(p, _p);
        u32  ix = clampr(iFloor(p.x - bb_min.x), 0, int(bb_sx - 1));
        u32  iz = clampr(iFloor(p.z - bb_min.z), 0, int(bb_sz - 1));
        u32& v  = muvertex(ix, iz);
        v++;
        if (v > max_muvert)
            max_muvert = v;
    }
    bool flush(LPCSTR fn)
    {
        // flush image
        u32    sx = bb_sx, sz = bb_sz;
        U32Vec data(sx * sz);
        // prepare vertex info
        // find max
        u32    ix, iz;
        u32    total_svert  = 0;
        u32    total_muvert = 0;
        for (ix = 0; ix < bb_sx; ix++)
        {
            for (iz = 0; iz < bb_sz; iz++)
            {
                total_svert += svertex(ix, iz);
                total_muvert += muvertex(ix, iz);
                u8 v_s                = (u8)iFloor(float(svertex(ix, iz)) / float(_max(max_svert, 1u)) * 255.f + 0.5f);
                u8 v_mu               = (u8)iFloor(float(muvertex(ix, iz)) / float(_max(max_muvert, 1u)) * 255.f + 0.5f);
                data[iz * bb_sx + ix] = color_rgba(v_s, v_mu, 0, 0);
            }
        }

        xr_string image_name = xr_string(fn) + ".tga";
        CEditorImage*   I          = xr_new<CEditorImage>();
        I->Create(sx, sz, data.data());
        I->Vflip();
        bool Saved = I->SaveTGA(image_name.c_str());
        xr_delete(I);
        if (!Saved)
            return false;

        // flush text
        xr_string txt_name = xr_string(fn) + ".txt";
        IWriter*  F        = FS.w_open(txt_name.c_str());
        if (F)
        {
            string256 Line;
            xr_sprintf(Line, "Map size X x Z:            [%d x %d]", bb_sx, bb_sz);
            F->w_string(Line);
            xr_sprintf(Line, "Max static vertex per m^2: %d", max_svert);
            F->w_string(Line);
            xr_sprintf(Line, "Total static vertices:     %d", total_svert);
            F->w_string(Line);
            xr_sprintf(Line, "Max mu vertex per m^2:     %d", max_muvert);
            F->w_string(Line);
            xr_sprintf(Line, "Total mu vertices:         %d", total_muvert);
            F->w_string(Line);
            FS.w_close(F);
            return true;
        }
        return false;
    }
};
