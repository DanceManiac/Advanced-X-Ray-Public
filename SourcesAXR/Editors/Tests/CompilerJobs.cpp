// Integration test with the actual embedded-mode HybridXRay workers.
#include "../LevelEditor/Editor/UI_LevelTools.h"
#include "../LevelEditor/Editor/Tools/AIMap/AIMapPart.h"

static bool WaitWorker(CLevelToolResources& Jobs, DWORD Expected)
{
    const auto Start = GetTickCount64();
    while (Jobs.IsCompilerRunning())
    {
        Jobs.PollCompiler();
        if (GetTickCount64() - Start > 90000)
        {
            Jobs.Terminated();
            return false;
        }
        Sleep(5);
    }
    if (Jobs.BuildResult() != Expected)
    {
        for (const auto& Line : Jobs.LogLines())
            printf("%s\n", Line.c_str());
        printf("Worker exit code %lu, expected %lu\n", Jobs.BuildResult(), Expected);
        return false;
    }
    return true;
}

static bool CheckFont(CLevelToolResources& Jobs, bool Legacy)
{
    char Windows[MAX_PATH];
    if (!GetWindowsDirectoryA(Windows, sizeof(Windows)))
        return false;
    const auto Font = xr_string(Windows) + "\\Fonts\\arial.ttf";
    string_path Folder;
    xr_sprintf(Folder, "%ssdk_font_%lu", Core.ApplicationPath, GetCurrentProcessId());
    if (!CreateDirectoryA(Folder, nullptr))
        return false;
    const auto Output = xr_string(Folder) + "\\font atlas";
    bool Valid = Jobs.GenerateFont(Font.c_str(), Output.c_str(), 24, Legacy) &&
        !Jobs.GenerateFont(Font.c_str(), Output.c_str(), 24, Legacy) && WaitWorker(Jobs, 0);
    for (LPCSTR Size : { "_800", "_1024", "_1600" })
    {
        for (LPCSTR Extension : { ".dds", ".ini" })
        {
            const auto File = Output + Size + Extension;
            WIN32_FILE_ATTRIBUTE_DATA Info{};
            Valid &= GetFileAttributesExA(File.c_str(), GetFileExInfoStandard, &Info) && Info.nFileSizeLow > 128;
            FILE* Stream = nullptr;
            if (fopen_s(&Stream, File.c_str(), "rb") || !Stream)
                Valid = false;
            else
            {
                if (!xr_strcmp(Extension, ".dds"))
                {
                    u32 Header[32]{};
                    Valid &= fread(Header, sizeof(Header), 1, Stream) == 1 && Header[0] == 0x20534444 &&
                        Header[3] == Header[4] && Header[3] >= 128 && Header[7] > 1 &&
                        (Legacy ? Header[21] == 0x35545844 : Header[21] == 0 && Header[22] == 32);
                }
                else
                {
                    string256 Line;
                    u32 Count = 0, Code;
                    float X, Y, Right;
                    while (fgets(Line, sizeof(Line), Stream))
                        if (sscanf(Line, "%u = %f,%f,%f", &Code, &X, &Y, &Right) == 4)
                        {
                            Valid &= Code == Count++;
                            if (Code == 255)
                                Valid &= Right > X && Y >= 0;
                        }
                    Valid &= Count == 256;
                }
                fclose(Stream);
            }
            Valid &= DeleteFileA(File.c_str()) != FALSE;
        }
    }
    return RemoveDirectoryA(Folder) && Valid;
}

bool CheckCompilerJobs()
{
    CLevelToolResources Jobs;
    if (!CheckFont(Jobs, false) || !CheckFont(Jobs, true))
        return false;
    printf("SDK font worker: 2 formats, 6 atlases and 6 coordinate tables\n");

    if (Jobs.Run(CLevelToolResources::VerifyAI, "..\\sdk_check") ||
        Jobs.Run(CLevelToolResources::BuildSpawn, "sdk_check", "-all_levels"))
        return false;

    // Use only a directory created by this check. The reference build and
    // the installed games must never receive editor output.
    string_path Input;
    CAIMapPart AI;
    FS.update_path(Input, "$maps$", "map_test\\ai_map.part");
    if (!AI.Load(Input) || AI.Items().size() != 1840)
        return false;
    const auto Levels = xr_string(FS.get_path("$sdk_root$")->m_Path) + "gamedata\\levels\\";
    const auto Reference = Levels + "sdk_check\\";
    string64 Name;
    xr_sprintf(Name, "sdk_ai_%lu", GetCurrentProcessId());
    const auto DirectoryName = Levels + Name;
    if (!CreateDirectoryA(DirectoryName.c_str(), nullptr))
        return false;
    const auto Base = DirectoryName + "\\";
    const auto Map = Base + "build.aimap";
    const auto Graph = Base + "level.ai";
    bool Valid = AI.Export(Map.c_str());
    auto ReadInput = [](LPCSTR Path, xr_vector<u8>& Bytes)
    {
        HANDLE File = CreateFileA(Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (File == INVALID_HANDLE_VALUE)
            return false;
        DWORD Count = 0;
        const DWORD Size = GetFileSize(File, nullptr);
        if (Size > 0 && Size < 1024 * 1024)
            Bytes.resize(Size);
        const bool Read = !Bytes.empty() && ReadFile(File, Bytes.data(), Size, &Count, nullptr) && Count == Size;
        CloseHandle(File);
        return Read;
    };
    xr_vector<u8> Expected, Actual;
    Valid &= ReadInput((Reference + "build.aimap").c_str(), Expected) &&
        ReadInput(Map.c_str(), Actual) && Expected == Actual;
    if (!Valid)
    {
        printf("SDK AI expected %u bytes, received %u bytes\n", Expected.size(), Actual.size());
        for (size_t Index = 0; Index < Expected.size() && Index < Actual.size(); ++Index)
            if (Expected[Index] != Actual[Index])
            {
                printf("SDK AI first difference at %zu (%u vs %u)\n", Index, Expected[Index], Actual[Index]);
                break;
            }
    }
    printf("SDK AI export: 1840 nodes, binary comparison %s\n", Valid ? "PASS" : "FAIL");
    AI.SelectObjects(false);
    AI.SelectNode(0, true);
    AI.RemoveSelection();
    Valid = Valid && AI.Items().size() == 1839 &&
        !Jobs.BuildNavigation(CLevelToolResources::BuildAI, "..\\sdk_check", AI) &&
        !Jobs.BuildNavigation(CLevelToolResources::BuildAI, Name, AI);
    for (LPCSTR Source : { "build.prj", "build.cform" })
        Valid &= CopyFileA((Reference + Source).c_str(), (Base + Source).c_str(), TRUE) != FALSE;
    Valid = Valid && Jobs.BuildNavigation(CLevelToolResources::BuildAI, Name, AI) && WaitWorker(Jobs, 0);
    WIN32_FILE_ATTRIBUTE_DATA Info{};
    Valid &= GetFileAttributesExA(Graph.c_str(), GetFileExInfoStandard, &Info) && Info.nFileSizeLow == 42353;
    Valid = Valid && Jobs.Run(CLevelToolResources::VerifyAI, Name) && WaitWorker(Jobs, 0) && !Jobs.LogLines().empty();
    if (Valid && Jobs.Run(CLevelToolResources::BuildAI, Name))
    {
        Jobs.Terminated();
        Valid = WaitWorker(Jobs, ERROR_CANCELLED);
    }
    else
        Valid = false;
    for (LPCSTR File : { "build.prj", "build.cform", "build.aimap", "level.ai" })
        if (!DeleteFileA((Base + File).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND)
            Valid = false;
    Valid &= RemoveDirectoryA(DirectoryName.c_str()) != FALSE;
    printf("SDK AI build, verify and cancel: 1839 nodes, %lu bytes, %s\n", Info.nFileSizeLow, Valid ? "PASS" : "FAIL");
    return Valid;
}
