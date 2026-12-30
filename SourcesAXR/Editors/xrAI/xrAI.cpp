// Roman-n/HybridXRay e9e52c53, xrAI.cpp, embedded compiler commands.
#include "stdafx.h"
#include "../Public/EditorBuildLog.h"

void xrCompiler(LPCSTR name, bool draft_mode, bool pure_covers, LPCSTR out_name);
bool verify_level_graph(LPCSTR name, bool verbose);

static int Startup(LPCSTR Command)
{
    const auto Verify = strstr(Command, "-verify ");
    const auto Compile = strstr(Command, "-f ");
    string256 Name = {};
    if (!!Verify == !!Compile || sscanf(Verify ? Verify + 8 : Compile + 3, "%120s", Name) != 1 || !EditorBuildLevelName(Name))
        return ERROR_INVALID_PARAMETER;
    xr_strcat(Name, "\\");
    string_path Path;
    FS.update_path(Path, "$game_levels$", Name);
    if (Verify)
        return verify_level_graph(Path, !strstr(Command, "-noverbose")) ? 0 : ERROR_INVALID_DATA;
    xrCompiler(Path, !!strstr(Command, "-draft"), !!strstr(Command, "-pure_covers"), "level.ai");
    return 0;
}

int APIENTRY WinMain(HINSTANCE, HINSTANCE, LPSTR Arguments, int)
{
    if (!strstr(Arguments, "-embedded"))
        return ERROR_INVALID_PARAMETER;
    Debug._initialize(false);
    Core._initialize("xrai", EditorBuildLog, 1, EditorBuildFileSystem(Arguments));
    const int Result = Startup(Arguments);
    FlushLog();
    Core._destroy();
    return Result;
}
