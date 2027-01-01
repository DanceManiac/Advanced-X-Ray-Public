#ifndef _XRLC_LIGHT_H_
#define _XRLC_LIGHT_H_
#pragma once

#include "../../xrCore/xrCore.h"
#ifdef XRLC_LIGHT_EXPORTS
#define XRLC_LIGHT_API __declspec(dllexport)
#else
#define XRLC_LIGHT_API __declspec(dllimport)
#endif

#pragma warning(disable:4995)
#include <commctrl.h>
#include <io.h>
#include <fcntl.h>
#include <sys\stat.h>
// #pragma warning(default:4995)

// #include "cl_log.h"
#include "../LevelEditor/Engine/communicate.h"
#include "../LevelEditor/Scene/LevelOptions.h"
#include "BuildSurface.h"
#include "../../xrEngine/Shader_xrLC.h"

// Roman-n/HybridXRay Public/Shader_xrLC.h, using the AXR library and file layout.
IC void post_process_materials(Shader_xrLC_LIB& Shaders, const xr_vector<b_shader>& Names, xr_vector<b_material>& Materials)
{
    for (auto& Material : Materials)
    {
        Material.reserved = u16(-1);
        if (Material.shader_xrlc == u16(-1))
            continue;
        R_ASSERT(Material.shader_xrlc < Names.size());
        const auto Name = Names[Material.shader_xrlc].name;
        const auto Index = Shaders.GetID(Name);
        R_ASSERT2(Index < u16(-1), Name);
        Material.reserved = u16(Index);
    }
}

IC const Shader_xrLC& shader(u16 Index, Shader_xrLC_LIB& Shaders, const xr_vector<b_material>& Materials)
{
    R_ASSERT(Index < Materials.size() && Materials[Index].reserved < Shaders.Library().size());
    return *Shaders.Get(int(Materials[Index].reserved));
}
// #include "Etextureparams.h"

static const int                                       edge2idx3[3][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}};
static const int                                       edge2idx[3][2]  = {{0, 1}, {1, 2}, {2, 0}};
static const int                                       idx2edge[3][3]  = {{-1, 0, 2}, {0, -1, 1}, {2, 1, -1}};
extern XRLC_LIGHT_API bool                             g_using_smooth_groups;
extern XRLC_LIGHT_API bool                             g_smooth_groups_by_faces;

extern XRLC_LIGHT_API xr_pure_interface XRLC_LIGHT_API i_lc_log
{
    virtual void clMsg(LPCSTR msg)        = 0;
    virtual void clLog(LPCSTR msg)        = 0;
    virtual void Status(LPCSTR msg)       = 0;
    virtual void Progress(const float F)  = 0;
    virtual void Phase(LPCSTR phase_name) = 0;
}
*lc_log;

XRLC_LIGHT_API void                 xrCompileDO(bool net);
extern "C" XRLC_LIGHT_API b_params& g_params();

IC u8                               u8_clr(float a)
{
    s32 _a = iFloor(a * 255.f);
    clamp(_a, 0, 255);
    return u8(_a);
};

#ifndef NDEBUG
#define X_TRY
#define X_CATCH if (0)
#else
#define X_TRY   try
#define X_CATCH catch (...)
#endif

#endif
