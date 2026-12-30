#pragma once

inline bool EditorBuildLevelName(LPCSTR Name)
{
    if (!Name || !*Name || xr_strlen(Name) > 120)
        return false;
    for (; *Name; ++Name)
        if (!((*Name >= 'A' && *Name <= 'Z') || (*Name >= 'a' && *Name <= 'z') ||
            (*Name >= '0' && *Name <= '9') || *Name == '_'))
            return false;
    return true;
}

// Standalone builds retain their native dialog. SDK jobs report to the editor.
inline bool IsEditorBuildJob()
{
    return !!strstr(Core.Params, "-embedded");
}

// xrDebug has already sent the assertion and stack to the SDK log at this point.
// A modal dialog in a background compiler would leave the job waiting indefinitely.
inline void EditorBuildError(bool Before)
{
    if (Before)
        ExitProcess(ERROR_INVALID_DATA);
}

inline LPCSTR EditorBuildFileSystem(LPCSTR Arguments)
{
    if (!strstr(Arguments, "-embedded"))
        return nullptr;
    Debug.set_on_dialog(EditorBuildError);
    if (strstr(Arguments, "-soc"))
        return "fs_soc.ltx";
    if (strstr(Arguments, "-cs"))
        return "fs_cs.ltx";
    return "fs.ltx";
}

inline void EditorBuildLog(LPCSTR Text)
{
    DWORD Written;
    HANDLE Output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (Output && Output != INVALID_HANDLE_VALUE)
    {
        WriteFile(Output, Text, (DWORD)strlen(Text), &Written, nullptr);
        WriteFile(Output, "\n", 1, &Written, nullptr);
    }
}
