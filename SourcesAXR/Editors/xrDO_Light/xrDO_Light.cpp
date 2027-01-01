// xrDO_Light.cpp : Defines the entry point for the application.
//

#include "stdafx.h"
#include "../Public/EditorBuildLog.h"
#include "process.h"

#include "../xrlclight/xrlc_light.h"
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

    FS.get_path("$level$")->_set(name);
    xrCompileDO(false);

    Msg("* xrDO_Light completed in %u ms", dwStartupTime.GetElapsed_ms());
    FlushLog();
}

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    if (!strstr(lpCmdLine, "-embedded"))
        return ERROR_INVALID_PARAMETER;
    Debug._initialize(false);
    Core._initialize("xrDO", EditorBuildLog, 1, EditorBuildFileSystem(lpCmdLine));
    Startup(lpCmdLine);
    Core._destroy();

    return 0;
}
