// xrLC.cpp : Defines the entry point for the application.
//
#include "stdafx.h"
#include "../Public/EditorBuildLog.h"
#include "math.h"
#include "build.h"
#include "../xrLCLight/xrLC_GlobalData.h"

CBuild* pBuild = nullptr;
u32 version = 0;

static void Startup(LPSTR cmd)
{
    string256 name = {};
    const auto Input = strstr(cmd, "-f ");
    if (!Input || sscanf(Input + 3, "%120s", name) != 1 || !EditorBuildLevelName(name))
        ExitProcess(ERROR_INVALID_PARAMETER);
    if (strstr(cmd, "-net"))
        ExitProcess(ERROR_NOT_SUPPORTED);
    CTimer dwStartupTime;
    dwStartupTime.Start();

    create_global_data();
    if (strstr(cmd, "-gi"))
        g_build_options.b_radiosity = TRUE;
    if (strstr(cmd, "-noise"))
        g_build_options.b_noise = TRUE;
    lc_global_data()->b_nosun_set(!!strstr(cmd, "-nosun"));

    string_path prjName;
    FS.update_path(prjName, "$game_levels$", strconcat(sizeof(prjName), prjName, name, "\\build.prj"));
    string256 phaseName;
    Phase(strconcat(sizeof(phaseName), phaseName, "Reading project [", name, "]..."));

    IReader*  F = FS.r_open(prjName);
    if (NULL == F)
    {
        clMsg("Cannot find level '%s'", name);
        ExitProcess(ERROR_FILE_NOT_FOUND);
    }

    // Version
    F->r_chunk(EB_Version, &version);
    clMsg("version: %d", version);
    R_ASSERT(version == XRCL_CURRENT_VERSION - (strstr(cmd, "-soc") ? 1 : 0));

    // Header
    b_params Params;
    F->r_chunk(EB_Parameters, &Params);

    // Conversion
    Phase("Converting data structures...");
    pBuild = xr_new<CBuild>();
    pBuild->Load(Params, *F);
    FS.r_close(F);

    // Call for builder
    string_path lfn;
    FS.update_path(lfn, _game_levels_, name);
    pBuild->Run(lfn);
    xr_delete(pBuild);

    Msg("* xrLC completed in %u ms", dwStartupTime.GetElapsed_ms());
    FlushLog();
}

int APIENTRY WinMain(HINSTANCE hInst, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    if (!strstr(lpCmdLine, "-embedded"))
        return ERROR_INVALID_PARAMETER;
    Debug._initialize(false);
    Core._initialize("xrLC", EditorBuildLog, 1, EditorBuildFileSystem(lpCmdLine));

    if (strstr(Core.Params, "-nosmg"))
        g_using_smooth_groups = false;

    Startup(lpCmdLine);
    Core._destroy();

    return 0;
}
