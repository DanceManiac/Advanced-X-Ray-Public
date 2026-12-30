// Process ownership, handle whitelist and pipe reader from HybridXRay
// e9e52c53, LevelEditor/Editor/UI_LevelTools.cpp, unified editor changes.
#include "UI_LevelTools.h"
#include <process.h>
#include "../../Public/EditorBuildLog.h"
#include "../AI/SpawnBuild.h"
#include "../../xrEProps/stdafx.h"
#include "Tools/AIMap/AIMapPart.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

CLevelToolResources::CLevelToolResources()
{
    m_Props = xr_new<UIPropertiesForm>();
    m_WorldProps = xr_new<UIPropertiesForm>();
}

CLevelToolResources::~CLevelToolResources()
{
    xr_delete(m_Props);
    xr_delete(m_WorldProps);
    if (IsCompilerRunning())
    {
        Terminated();
        if (m_CompilerProcess.hProcess)
        {
            WaitForSingleObject(m_CompilerProcess.hProcess, INFINITE);
            PollCompiler();
        }
    }
}

void CLevelToolResources::Terminated()
{
    if (SpawnBuild)
    {
        SpawnBuild.reset();
        LastBuildResult = ERROR_CANCELLED;
        Msg("~ Spawn build cancelled");
        return;
    }
    if (IsCompilerRunning() && WaitForSingleObject(m_CompilerProcess.hProcess, 0) == WAIT_TIMEOUT)
        TerminateProcess(m_CompilerProcess.hProcess, ERROR_CANCELLED);
}

void CLevelToolResources::QueueLine(xr_string& Line)
{
    std::lock_guard<std::mutex> Guard(OutputLock);
    if (PendingLines.size() >= 1024)
        PendingLines.pop_front();
    PendingLines.emplace_back().swap(Line);
}

unsigned __stdcall CLevelToolResources::ReadCompilerOutput(void* Context)
{
    auto& Job = *static_cast<CLevelToolResources*>(Context);
    char Data[4096];
    xr_string Line;
    for (;;)
    {
        const bool Exited = WaitForSingleObject(Job.m_CompilerProcess.hProcess, 0) == WAIT_OBJECT_0;
        DWORD Available = 0, Count = 0;
        if (!PeekNamedPipe(Job.CompilerOutput, nullptr, 0, nullptr, &Available, nullptr))
            break;
        if (!Available)
        {
            if (Exited)
                break;
            WaitForSingleObject(Job.m_CompilerProcess.hProcess, 10);
            continue;
        }
        if (!ReadFile(Job.CompilerOutput, Data, sizeof(Data), &Count, nullptr) || !Count)
            break;
        for (DWORD Index = 0; Index < Count; ++Index)
        {
            if (Data[Index] != '\n' && Data[Index] != '\r')
                Line += Data[Index];
            if (Data[Index] == '\n' || Line.size() >= 900)
                Job.QueueLine(Line);
        }
    }
    if (!Line.empty())
        Job.QueueLine(Line);
    return 0;
}

bool CLevelToolResources::BuildNavigation(Task Operation, LPCSTR Level, const CAIMapPart& Map)
{
    if (!EditorBuildLevelName(Level) || (Operation != BuildAI && Operation != DraftAI) ||
        IsCompilerRunning() || !FS.path_exist("$sdk_root$") || !FS.path_exist("$sdk_levels$") ||
        !Map.Available() || Map.Items().empty() || xrGameManager::GetPath() == EGamePath::NONE)
        return false;
    const auto Base = xr_string(FS.get_path("$sdk_levels$")->m_Path) + Level + "\\";
    for (LPCSTR Required : { "build.prj", "build.cform" })
    {
        if (Operation == DraftAI && !xr_strcmp(Required, "build.cform"))
            continue;
        DWORD Attributes = GetFileAttributesA((Base + Required).c_str());
        if (Attributes == INVALID_FILE_ATTRIBUTES || Attributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            Msg("! SDK: missing %s%s", Base.c_str(), Required);
            return false;
        }
    }

    // Never truncate an existing input if the export fails.
    char Pending[MAX_PATH];
    if (!GetTempFileNameA(Base.c_str(), "aim", 0, Pending))
        return false;
    if (!Map.Export(Pending) || !MoveFileExA(Pending, (Base + "build.aimap").c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(Pending);
        return false;
    }
    return Run(Operation, Level);
}

bool CLevelToolResources::Run(Task Operation, LPCSTR Level, LPCSTR Output)
{
    const bool AllLevels = Operation == BuildSpawn && Level && !strcmp(Level, "-all_levels");
    if (!AllLevels && !EditorBuildLevelName(Level))
        return false;
    string512 Arguments;
    LPCSTR Tool = "xrAI.exe";
    switch (Operation)
    {
    case CompileLevel:
    case DetailLighting:
    case BuildAI:
    case DraftAI:
        if (Operation == CompileLevel)
            Tool = "xrLC.exe";
        if (Operation == DetailLighting)
            Tool = "xrDO_Light.exe";
        xr_sprintf(Arguments, "-f %s%s", Level, Operation == DraftAI ? " -draft" : "");
        break;
    case VerifyAI:
        xr_sprintf(Arguments, "-verify %s", Level);
        break;
    case BuildSpawn:
    {
        if (!EditorBuildLevelName(Output) || IsCompilerRunning())
            return false;
        auto Build = std::make_unique<CSDKSpawnBuild>();
        if (!Build->Start(Level, Output, xrGameManager::GetGame() == EGame::SHOC))
            return false;
        SpawnBuild = std::move(Build);
        LastBuildResult = STILL_ACTIVE;
        return true;
    }
    default:
        return false;
    }
    return StartCompiler(Tool, Arguments);
}

bool CLevelToolResources::GenerateFont(LPCSTR Font, LPCSTR Output, int Height, bool Legacy)
{
    if (!Font || !Output || !*Font || !*Output || strchr(Font, '"') || strchr(Output, '"') ||
        xr_strlen(Font) >= MAX_PATH || xr_strlen(Output) >= MAX_PATH || Height < 8 || Height > 128 ||
        GetFileAttributesA(Font) == INVALID_FILE_ATTRIBUTES)
        return false;
    char Arguments[1024];
    xr_sprintf(Arguments, "-height %d %s -output \"%s\" \"%s\"", Height, Legacy ? "-shoc" : "", Output, Font);
    return StartCompiler("xrFontGenerate.exe", Arguments);
}

bool CLevelToolResources::StartCompiler(LPCSTR File, LPCSTR Arguments)
{
    const bool Font = !stricmp(File, "xrFontGenerate.exe");
    if (IsCompilerRunning() || (!Font && (!FS.path_exist("$sdk_root$") ||
        xrGameManager::GetPath() == EGamePath::NONE)))
        return false;
    const auto Root = Font ? nullptr : FS.get_path("$sdk_root$")->m_Path;
    Lines.clear();

    string_path Path;
    auto CoreModule = GetModuleHandleA("xrCore.dll");
    if (!CoreModule)
        return false;
    const DWORD Length = GetModuleFileNameA(CoreModule, Path, sizeof(Path));
    if (!Length || Length >= sizeof(Path))
        return false;
    auto Slash = strrchr(Path, '\\');
    if (!Slash || Slash - Path + 2 + xr_strlen(File) > sizeof(Path))
        return false;
    Slash[1] = 0;
    xr_strcat(Path, File);
    Msg("* SDK compiler path: %s", Path);
    char Command[4096];
    const auto Game = xrGameManager::GetGame();
    const char* Profile = Font ? "" :
        Game == EGame::SHOC ? " -soc" : Game == EGame::CS ? " -cs" : "";
    xr_sprintf(Command, "\"%s\" -embedded %s%s", Path, Arguments, Profile);

    SECURITY_ATTRIBUTES Security = {sizeof(Security), nullptr, TRUE};
    HANDLE Writer = nullptr;
    if (!CreatePipe(&CompilerOutput, &Writer, &Security, 0))
    {
        LastBuildResult = GetLastError();
        Msg("! Compiler pipe error %lu", LastBuildResult);
        return false;
    }
    // Only the output pipe belongs to the worker, never editor file handles.
    STARTUPINFOEXA Startup = {};
    Startup.StartupInfo.cb = sizeof(Startup);
    Startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    Startup.StartupInfo.wShowWindow = SW_HIDE;
    Startup.StartupInfo.hStdOutput = Startup.StartupInfo.hStdError = Writer;
    SIZE_T Size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &Size);
    xr_vector<BYTE> Buffer(Size);
    Startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(Buffer.data());
    const BOOL Ready = InitializeProcThreadAttributeList(Startup.lpAttributeList, 1, 0, &Size);
    const BOOL Started = Ready &&
        UpdateProcThreadAttribute(Startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &Writer, sizeof(Writer), nullptr, nullptr) &&
        CreateProcessA(Path, Command, nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW,
            nullptr, Root, &Startup.StartupInfo, &m_CompilerProcess);
    const DWORD Error = GetLastError();
    if (Ready)
        DeleteProcThreadAttributeList(Startup.lpAttributeList);
    CloseHandle(Writer);
    if (!Started)
    {
        CloseHandle(CompilerOutput);
        CompilerOutput = nullptr;
        LastBuildResult = Error;
        Msg("! Cannot start %s (%lu)", File, Error);
        return false;
    }
    LastBuildResult = STILL_ACTIVE;
    CloseHandle(m_CompilerProcess.hThread);
    m_CompilerProcess.hThread = nullptr;
    OutputThread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, ReadCompilerOutput, this, 0, nullptr));
    if (!OutputThread)
    {
        Terminated();
        WaitForSingleObject(m_CompilerProcess.hProcess, INFINITE);
        CloseHandle(m_CompilerProcess.hProcess);
        CloseHandle(CompilerOutput);
        CompilerOutput = nullptr;
        m_CompilerProcess = {};
        LastBuildResult = ERROR_NO_SYSTEM_RESOURCES;
        Msg("! Cannot read compiler output for %s", File);
        return false;
    }
    Msg("~ %s %s", File, Arguments);
    return true;
}

void CLevelToolResources::PollCompiler()
{
    if (SpawnBuild)
    {
        LastBuildResult = SpawnBuild->Step();
        if (LastBuildResult != STILL_ACTIVE)
        {
            SpawnBuild.reset();
            Msg(LastBuildResult ? "! SDK spawn build failed (%lu)" : "* SDK spawn build completed (%lu)", LastBuildResult);
        }
        return;
    }
    if (!IsCompilerRunning())
        return;

    const bool Done = WaitForSingleObject(m_CompilerProcess.hProcess, 0) == WAIT_OBJECT_0;
    if (Done)
        WaitForSingleObject(OutputThread, INFINITE);
    {
        xr_deque<xr_string> Ready;
        {
            std::lock_guard<std::mutex> Guard(OutputLock);
            Ready.swap(PendingLines);
        }
        for (auto& Line : Ready)
        {
            Msg("%s", Line.c_str());
            if (Lines.size() >= 1024)
                Lines.pop_front();
            Lines.emplace_back().swap(Line);
        }
    }
    if (!Done)
        return;
    CloseHandle(OutputThread);
    OutputThread = nullptr;
    DWORD Result = ERROR_GEN_FAILURE;
    GetExitCodeProcess(m_CompilerProcess.hProcess, &Result);
    CloseHandle(CompilerOutput);
    CloseHandle(m_CompilerProcess.hProcess);
    CompilerOutput = nullptr;
    m_CompilerProcess = {};
    LastBuildResult = Result;
    if (Result == ERROR_CANCELLED)
        Msg("~ Build cancelled");
    else if (Result)
        Msg("! Build failed (%lu)", Result);
    else
        Msg("* Build completed");
}
