// Roman-n/HybridXRay e9e52c53, LevelEditor/LevelEditor.cpp
#include "Editor/UI_LevelMain.h"
#include "Editor/UI_LevelTools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Engine/xrGameMaterialLibraryEditors.h"
#include "Scene/Scene.h"
#include "UI/UIMainForm.h"
#include "../xrECore/SDKProject.h"
#include "../../xrEngine/device.h"
#include "../../xrSound/Sound.h"
#include "LevelEditor.h"
#ifdef SDK_CHECK_WORKSPACES
#include "UI/UIEditLibrary.h"
#include <optional>
class ScopedCheckPath
{
    FS_Path* Alias;
    LPSTR Previous;

public:
    ScopedCheckPath(LPCSTR Name, LPSTR Folder) : Alias(FS.get_path(Name)), Previous(Alias->m_Path)
    {
        Alias->m_Path = Folder;
    }

    ~ScopedCheckPath()
    {
        Alias->m_Path = Previous;
    }
};

#include "../../xrPhysics/xrPhysics.h"
#include "../../xrPhysics/IPHWorld.h"
#include "Editor/Tools/Base/ESceneCustomMTools.h"
#endif
#include <shellapi.h>
#include <commctrl.h>
#include "../../xrEngine/SDKMode.h"
#pragma comment(lib, "comctl32.lib")

bool OpenActorWorkspace(TUI*, xrGameMaterialLibraryInterface&);
bool OpenParticleWorkspace(TUI*, xrGameMaterialLibraryInterface&);
bool OpenShaderWorkspace(TUI*, xrGameMaterialLibraryEditors&);
void CloseActorWorkspace(TUI*);
void CloseParticleWorkspace(TUI*);
void CloseShaderWorkspace(TUI*);

struct EditorWorkspace
{
    TUI* Controller = nullptr;
    CToolCustom* Tool = nullptr;
    CCustomPreferences* Preferences = nullptr;
    ECommandVec Commands;
    Flags32 SoundFlags = {};

    // Camera, projection, render options and weather settings are per controller in AXR.
    void Store()
    {
        Controller = UI;
        Tool = Tools;
        Preferences = EPrefs;
        SoundFlags = psSoundFlags;
        GetEditorCommands().swap(Commands);
    }

    void Restore()
    {
        Tools = Tool;
        EPrefs = Preferences;
        GetEditorCommands().swap(Commands);
        psSoundFlags = SoundFlags;
    }
};

class EditorSession
{
    xrGameMaterialLibraryEditors Materials;
    EScene Scene;
    EditorWorkspace Workspaces[TUI::WorkspaceCount];
    int Active = TUI::Level;
    xr_string Caption;
    bool FirstFrame = true;
#ifdef SDK_CHECK_WORKSPACES
    const bool Checking = SDKArgument(L"-sdk_check_workspaces");
    u32 CheckFrame = 0;
    u32 ParticleStep = 0;
    u32 ActionCount = 0;
    shared_str CheckedEffect;
    shared_str SavedWeather, SavedCycle, DryCycle, RainCycle;
    Flags32 SavedFlags{};
    BOOL SavedCollision = FALSE, SavedRoof = FALSE;
    decltype(EScene::PickSceneObject) SceneWeatherPick;
    u32 RainRays = 0, RainHits = 0, RoofRays = 0, RoofHits = 0, BeforeRoof = 0;

    bool CheckWeatherPick(float& Range, const Fvector& Start, const Fvector& Direction, SRayPickInfo* Info)
    {
        const bool Roof = Direction.y == -1.f && Direction.x == 0.f && Direction.z == 0.f && Range == 50.f;
        const bool Hit = SceneWeatherPick(Range, Start, Direction, Info);
        if (Roof)
        {
            ++RoofRays;
            RoofHits += Hit;
        }
        else
        {
            ++RainRays;
            RainHits += Hit;
        }
        return Hit;
    }
    float SavedTime = 0, SavedSpeed = 0, RainTime = 0, DryTime = 0;
    u64 PreviewStart = 0;
    xr_vector<u32> WallBackground;
    u32 WallWidth = 0, WallHeight = 0;
    u32 WallMode = 0;
    xr_vector<u8> ExpectedRoutes;
    xr_vector<u8> PublishedSpawn;
    u32 ExpectedPointCount = 0;
    bool WeatherCheckResult = false;
    float DrySky = -1.f;
    SECommand* LevelCommands = nullptr;
    int SavedCount = 0;
    Fvector SavedCamera = {};
    Fvector SavedPosition = {};
    u64 FirstStep = 0, SimulationStart = 0;
    xr_string CheckFolder;
    ULONGLONG WorkerStart = 0;
    bool CleanCheckFolder();
    bool VerifyWorkspaces();
    bool CheckProfileEntities();
    string_path GameCheckImage = {};
    xr_vector<u32> GameCheckPixels;
    xr_vector<CCustomObject*> GameCheckHidden;
    bool CheckGameViewport();
    const bool ExternalPlay = SDKArgument(L"-sdk_check_external_play");
    const bool CheckPlay = ExternalPlay || SDKArgument(L"-sdk_check_level_play");
    xr_string PlayDocument, PlayLevelRoot, PlaySpawnRoot;
    bool CheckLevelPlay();
    bool PreparePlayScene(LPCSTR File, LPCSTR Neighbor = nullptr, bool StartLevel = true);
    bool CheckWorldProject(LPCSTR First, LPCSTR Second);
    bool CheckInstalledLevel(LPCSTR Name);
    bool CheckLevelRoundTrip(LPCSTR Source);
#endif

    bool Activate(int Index, bool Closing = false)
    {
        if (Index == Active)
            return true;
        if (Index < 0 || Index >= TUI::WorkspaceCount)
            return false;
        if (Active == TUI::Level && LTools)
            LTools->StopWeatherRain();
        EditorWorkspace& Target = Workspaces[Index];
        TUI* Previous = UI;
        if (Closing)
        {
            using CloseFunction = void (*)(TUI*);
            static const CloseFunction Close[] = { nullptr, CloseActorWorkspace, CloseParticleWorkspace, CloseShaderWorkspace };
            VERIFY(Active != TUI::Level && Index == TUI::Level);
            Close[Active](Target.Controller);
            ::ClearCommands();
            Workspaces[Active].Controller = nullptr;
        }
        else
            Workspaces[Active].Store();

        TUI::ActiveWorkspace = TUI::RequestedWorkspace = Index;
        if (Target.Controller)
        {
            Target.Restore();
            if (!Closing)
                Previous->HandOverTo(Target.Controller);
        }
        else
        {
            bool Opened = false;
            switch (Index)
            {
            case TUI::Actor: Opened = OpenActorWorkspace(Previous, Materials); break;
            case TUI::Particles: Opened = OpenParticleWorkspace(Previous, Materials); break;
            case TUI::Shaders: Opened = OpenShaderWorkspace(Previous, Materials); break;
            }
            if (!Opened)
            {
                ::ClearCommands();
                TUI::ActiveWorkspace = TUI::RequestedWorkspace = Active;
                Workspaces[Active].Restore();
                Msg("! Cannot initialize SDK workspace %d", Index);
                return false;
            }
        }
        Active = Index;
        if (!Closing && Index == TUI::Level && !TUI::SavedObjects.empty())
        {
            for (const auto& File : TUI::SavedObjects)
                if (!Scene.ReloadObject(File.c_str()))
                    Msg("! Cannot reload level reference %s", File.c_str());
            Scene.OnObjectsUpdate();
            LTools->OnObjectsUpdate();
            TUI::SavedObjects.clear();
        }
        ExecCommand(COMMAND_UPDATE_GRID);
        ExecCommand(COMMAND_UPDATE_CAPTION);
        UI->RedrawScene();
        Msg("* SDK workspace: %s", UI->EditorName());
        return true;
    }

public:
    EditorSession() : Scene(Materials) {}

    bool Initialize()
    {
        TUI::ActiveWorkspace = TUI::RequestedWorkspace = TUI::Level;
        TUI::SessionClose = TUI::Editing;
        if (!Materials.TryReload())
            return false;
        Tools = LTools = xr_new<CLevelTool>(std::ref(Scene));
        UI = LUI = xr_new<CLevelMain>(std::ref(Scene));
        UI->RegisterCommands();
        MainForm = xr_new<UIMainForm>();
        if (!MainForm->Initialize())
            return false;
        UI->Push(MainForm, false);
        return true;
    }

    bool CanClose()
    {
        // Discard decisions only take effect when every workspace agrees to close.
        TUI::SessionClose = TUI::ConfirmingClose;
        for (int Index = 0; Index < TUI::WorkspaceCount; ++Index)
        {
            if (Index != Active && !Workspaces[Index].Controller)
                continue;
            Activate(Index);
            if (!(Index == 0 ? Scene.IfModified() : Tools->IfModified()))
            {
                TUI::SessionClose = TUI::Editing;
                return false;
            }
        }
        TUI::SessionClose = TUI::Editing;
        LTools->PollCompiler();
        if (LTools->IsCompilerRunning())
        {
            if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Stop the active build and close the editor?") != mrYes)
                return false;
            LTools->Terminated();
            while (LTools->IsCompilerRunning())
            {
                LTools->PollCompiler();
                Sleep(1);
            }
        }
        return true;
    }

    void OpenDocument(LPCSTR File)
    {
        const char* Ext = strrchr(File, '.');
        const bool Motion = Ext && (!_stricmp(Ext, ".skl") || !_stricmp(Ext, ".skls"));
        if (!Ext || (!Motion && _stricmp(Ext, ".level") && _stricmp(Ext, ".object")))
            return;
        string_path Path;
        const DWORD Length = GetFullPathNameA(File, sizeof(Path), Path, nullptr);
        if (!Length || Length >= sizeof(Path) || !FS.exist(xr_strlwr(Path)))
        {
            Msg("! Missing document: %s", File);
            return;
        }
        if (!Activate(Motion || !_stricmp(Ext, ".object") ? TUI::Actor : TUI::Level))
            return;
        if (Motion)
        {
            for (auto Cmd : GetEditorCommands())
                if (Cmd && !strcmp(Cmd->Name(), "COMMAND_IMPORT"))
                {
                    if (!ExecCommand(Cmd->idx, xr_string(Path)))
                        Msg("! Cannot append %s to the active skeleton", Path);
                    return;
                }
            return;
        }
        if (_stricmp(Tools->GetEditFileName().c_str(), Path))
        {
            if (!ExecCommand(COMMAND_LOAD, xr_string(Path)))
                Msg("! Cannot open SDK document: %s", Path);
            else if (Active == TUI::Actor)
                ExecCommand(COMMAND_ZOOM_EXTENTS, FALSE);
        }
        FlushLog();
    }

    void OpenArguments()
    {
        int Count = 0;
        LPWSTR* Args = CommandLineToArgvW(GetCommandLineW(), &Count);
        if (!Args)
            return;
        for (int Index = 1; Index < Count; ++Index)
        {
            string_path File;
            if (WideCharToMultiByte(CP_ACP, 0, Args[Index], -1, File, sizeof(File), nullptr, nullptr))
            {
                if (!_stricmp(File, "-actor"))
                    Activate(TUI::Actor);
                else if (!_stricmp(File, "-particles"))
                    Activate(TUI::Particles);
                else if (!_stricmp(File, "-shaders"))
                    Activate(TUI::Shaders);
                else
                    OpenDocument(File);
            }
        }
        LocalFree(Args);
    }


    // Run one native editor frame inside AXR's existing frame loop.
    bool Frame()
    {
        if (FirstFrame)
        {
            FirstFrame = false;
#ifdef SDK_CHECK_WORKSPACES
            SDKArgument(L"-sdk_check_game_image", GameCheckImage, sizeof(GameCheckImage));
            string_path Source;
            if (SDKArgument(L"-sdk_check_installed", Source, sizeof(Source)))
            {
                const bool Passed = CheckInstalledLevel(Source);
                Msg("* SDK installed level: %s", Passed ? "PASS" : "FAILED");
                FlushLog();
                return false;
            }
            if (SDKArgument(L"-sdk_check_world", Source, sizeof(Source)))
            {
                string_path Second;
                const bool Passed = SDKArgument(L"-sdk_next_level", Second, sizeof(Second)) && CheckWorldProject(Source, Second);
                Msg("* SDK world project: %s", Passed ? "PASS" : "FAILED");
                FlushLog();
                return false;
            }
            if (SDKArgument(L"-sdk_prepare_play", Source, sizeof(Source)))
            {
                const bool Passed = PreparePlayScene(Source);
                Msg("* SDK play scene preparation: %s", Passed ? "PASS" : "FAILED");
                FlushLog();
                return false;
            }
            if (SDKArgument(L"-sdk_check_level", Source, sizeof(Source)))
            {
                const bool Passed = CheckLevelRoundTrip(Source);
                Msg("* SDK level acceptance: %s", Passed ? "PASS" : "FAILED");
                FlushLog();
                return false;
            }
            if (SDKArgument(L"-sdk_check_entities"))
            {
                const bool Passed = CheckProfileEntities();
                Msg("* SDK profile entity check: %s", Passed ? "PASS" : "FAILED");
                FlushLog();
                return false;
            }
            if (!Checking)
#endif
                OpenArguments();
        }
        const auto& File = Tools->GetEditFileName();
        const auto Title = make_string("AXR SDK | %s%s%s%s", UI->EditorDesc(),
            File.empty() ? "" : " | ", File.c_str(), Tools->IsModified() ? " *" : "");
        if (Caption != Title.c_str())
        {
            Caption = Title.c_str();
            SetWindowTextA(Device.m_hWnd, Caption.c_str());
        }
        LTools->PollCompiler();
#ifdef SDK_CHECK_WORKSPACES
        // Manual Compile menu check uses the same private fs.ltx as the worker tests.
        string_path MenuRoot;
        std::optional<ScopedCheckPath> MenuPath;
        if (Checking && CheckFrame == 119)
        {
            xr_sprintf(MenuRoot, "%s\\", CheckFolder.c_str());
            MenuPath.emplace("$sdk_root$", MenuRoot);
        }
#endif
        if (!UI->Idle())
        {
            UI->CancelQuit();
            TUI::RequestedWorkspace = Active;
            return !CanClose();
        }
#ifdef SDK_CHECK_WORKSPACES
        if (CheckPlay)
            return CheckLevelPlay();
        if (*GameCheckImage)
            return CheckGameViewport();
        if (Checking)
            return VerifyWorkspaces();
#endif
        Activate(TUI::RequestedWorkspace);
        if (!TUI::ObjectToOpen.empty())
        {
            OpenDocument(TUI::ObjectToOpen.c_str());
            TUI::ObjectToOpen.clear();
        }
        return true;
    }

    ~EditorSession()
    {
        if (!MainForm)
            return;
        TUI::SessionClose = TUI::ShuttingDown;
        Activate(TUI::Level);
        for (int Index = TUI::WorkspaceCount - 1; Index > 0; --Index)
        {
            if (!Workspaces[Index].Controller)
                continue;
            Activate(Index);
            Activate(TUI::Level, true);
        }
        xr_delete(MainForm);
        ::ClearCommands();
        xr_delete(LTools);
#ifdef SDK_CHECK_WORKSPACES
        if (Checking)
            Msg("* SDK check physics released at shutdown: %s", physics_world() ? "FAILED" : "OK");
        CleanCheckFolder();
#endif
        Tools = nullptr;
        xr_delete(LUI);
        UI = nullptr;
        TUI::SavedObjects.clear();
        TUI::ObjectToOpen.clear();
    }
};

#ifdef SDK_CHECK_WORKSPACES
#include "WorkspaceChecks.inl"
#endif

static EditorSession* Session = nullptr;

static LRESULT CALLBACK EditorWindowProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam,
    UINT_PTR SubclassId, DWORD_PTR)
{
    if (Session && UI && !UI->IsPlayInEditor())
    {
        if (Message == WM_CLOSE)
        {
            UI->Quit();
            return 0;
        }
        if (Message == WM_ACTIVATE)
        {
            if (LOWORD(WParam) == WA_INACTIVE || HIWORD(WParam))
                UI->OnAppDeactivate();
            else
                UI->OnAppActivate();
        }
        if (auto Result = UI->WndProcHandler(Window, Message, WParam, LParam))
            return Result;
        // HybridXRay xrECore/Editor/device.cpp: shortcuts and tool input
        // are separate. Always release a modifier if focus enters a text box.
        switch (Message)
        {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (!ImGui::GetIO().WantTextInput && !(LParam & (1LL << 30)))
                UI->KeyDown(WORD(WParam), UI->GetShiftState());
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            UI->KeyUp(WORD(WParam), UI->GetShiftState());
            break;
        case WM_SYSCOMMAND:
            if ((WParam & 0xfff0) == SC_KEYMENU)
                return 0;
            break;
        }
    }
    return DefSubclassProc(Window, Message, WParam, LParam);
}

bool InitializeUnifiedEditor(LPCSTR ProjectDirectory)
{
    if (Session || !SDKProject::Mount(ProjectDirectory))
        return false;
    Session = xr_new<EditorSession>();
    if (Session->Initialize() && SetWindowSubclass(Device.m_hWnd, EditorWindowProc, 1, 0))
    {
        while (ShowCursor(TRUE) < 0) {}
        return true;
    }
    xr_delete(Session);
    return false;
}

bool FrameUnifiedEditor()
{
    return Session && Session->Frame();
}

bool CanCloseUnifiedEditor()
{
    return !Session || Session->CanClose();
}

void DestroyUnifiedEditor()
{
    RemoveWindowSubclass(Device.m_hWnd, EditorWindowProc, 1);
    xr_delete(Session);
}
