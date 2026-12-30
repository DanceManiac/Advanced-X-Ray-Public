// Roman-n/HybridXRay e9e52c53, ELight.h
#pragma once
#define LCONTROL_HEMI   "$hemi"     // hemisphere
#define LCONTROL_SUN    "$sun"      // sun
#define LCONTROL_STATIC "$static"   // all other static lights

struct ELight
{
    enum EFlags
    {
        flAffectStatic  = (1 << 0),
        flAffectDynamic = (1 << 1),
        flProcedural    = (1 << 2),
        flBreaking      = (1 << 3),
        flPointFuzzy    = (1 << 4),
        flCastShadow    = (1 << 5),
    };

    enum EType
    {
        ltPoint  = 1,
        ltSpot   = 2,
        ltDirect = 3,
        ltMaxCount,
        lt_max_type = u32(-1),
    };
};
