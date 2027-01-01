// Roman-n/HybridXRay e9e52c53, ParticleEditor/UI_ParticleMain.cpp
//---------------------------------------------------------------------------
#include "UI_ParticleTools.h"
#include "UI_ParticleMain.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../../xrEngine/device.h"
#include <commdlg.h>

CParticleMain* PUI = nullptr;
//---------------------------------------------------------------------------

CParticleMain::CParticleMain()
{
    EPrefs = xr_new<CCustomPreferences>();
}
//---------------------------------------------------------------------------

CParticleMain::~CParticleMain()
{
    xr_delete(EPrefs);
}
//---------------------------------------------------------------------------

CCommandVar CParticleTool::CommandSelectPreviewObj(CCommandVar p1, CCommandVar p2)
{
    SelectPreviewObject(p1);
    return TRUE;
}
CCommandVar CParticleTool::CommandEditPreviewProps(CCommandVar p1, CCommandVar p2)
{
    return TRUE;
}

CCommandVar CParticleTool::CommandSaveXR(CCommandVar p1, CCommandVar p2)
{
    const xr_string Output = p1.IsInteger() ? xr_string() : xr_string(p1);
    const bool Saved = Save(true, Output.empty() ? nullptr : Output.c_str());
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Saved;
}

CCommandVar CParticleTool::CommandLoadXR(CCommandVar p1, CCommandVar p2)
{
    xr_string temp_fn = p1.IsInteger() ? xr_string() : xr_string(p1);
    if (temp_fn.empty())
    {
        string_path File = {}, Folder;
        FS.update_path(Folder, "$sdk_library$", "");
        OPENFILENAMEA Dialog = { sizeof(Dialog) };
        Dialog.hwndOwner = Device.m_hWnd;
        Dialog.lpstrInitialDir = Folder;
        Dialog.lpstrFilter = "Particle libraries (*.xr)\0*.xr\0";
        Dialog.lpstrFile = File;
        Dialog.nMaxFile = sizeof(File);
        Dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameA(&Dialog))
            return FALSE;
        temp_fn = File;
    }
    {
        if (!IfModified())
            return FALSE;
        DetachPreview();
        if (!Library.Load(temp_fn.c_str()))
        {
            UpdateProperties(true);
            return FALSE;
        }
        CaptureHistory(true);
        UpdateProperties(true);
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        ExecCommand(COMMAND_UPDATE_CAPTION);
    }
    return TRUE;
}

CCommandVar CParticleTool::CommandSave(CCommandVar p1, CCommandVar p2)
{
    const bool Saved = Save(false);
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Saved;
}
CCommandVar CParticleTool::CommandSaveBackup(CCommandVar p1, CCommandVar p2)
{
    ExecCommand(COMMAND_SAVE);
    return TRUE;
}
CCommandVar CParticleTool::CommandReload(CCommandVar p1, CCommandVar p2)
{
    if (!IfModified())
        return FALSE;
    const bool Loaded = ReloadLibrary();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Loaded;
}
CCommandVar CParticleTool::CommandValidate(CCommandVar p1, CCommandVar p2)
{
    Validate(true);
    return TRUE;
}
CCommandVar CParticleTool::CommandClear(CCommandVar p1, CCommandVar p2)
{
    UI->Camera.Reset();
    ResetPreviewObject();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return TRUE;
}
CCommandVar CParticleTool::CommandPlayCurrent(CCommandVar p1, CCommandVar p2)
{
    PlayCurrent();
    return TRUE;
}
CCommandVar CParticleTool::CommandStopCurrent(CCommandVar p1, CCommandVar p2)
{
    StopCurrent(p1);
    return TRUE;
}

static CCommandVar CommandRefreshUIBar(CCommandVar p1, CCommandVar p2)
{

    return TRUE;
}
static CCommandVar CommandRestoreUIBar(CCommandVar p1, CCommandVar p2)
{

    return TRUE;
}
static CCommandVar CommandSaveUIBar(CCommandVar p1, CCommandVar p2)
{

    return TRUE;
}
static CCommandVar CommandUpdateToolBar(CCommandVar p1, CCommandVar p2)
{

    return TRUE;
}
static CCommandVar CommandUpdateCaption(CCommandVar p1, CCommandVar p2)
{

    return TRUE;
}

static CCommandVar CommandJumpToItem(CCommandVar p1, CCommandVar p2)
{
    PTools->CommandJumpToItem();
    return TRUE;
}

void CParticleMain::RegisterCommands()
{
    inherited::RegisterCommands();
    REGISTER_CMD_CE(COMMAND_UNDO, "Edit\\Undo", xr_shortcut('Z', false, true, false), PTools, CParticleTool::CommandUndo, false);
    REGISTER_CMD_CE(COMMAND_REDO, "Edit\\Redo", xr_shortcut('Y', false, true, false), PTools, CParticleTool::CommandRedo, false);
    // tools
    // REGISTER_CMD_CE	(COMMAND_SELECT_PREVIEW_OBJ,"Select Preview
    // Object",PTools,CParticleTool::CommandSelectPreviewObj, true); REGISTER_CMD_CE
    // (COMMAND_EDIT_PREVIEW_PROPS,"Select Preview Props",	PTools,CParticleTool::CommandEditPreviewProps, true);
    REGISTER_CMD_CE(COMMAND_SAVE, "File\\Save", xr_shortcut(), PTools, CParticleTool::CommandSave, true);
    REGISTER_CMD_C(COMMAND_SAVE_BACKUP, PTools, CParticleTool::CommandSaveBackup);
    REGISTER_CMD_CE(COMMAND_LOAD, "File\\Reload", xr_shortcut('L', false, true, false), PTools, CParticleTool::CommandReload, true);
    REGISTER_CMD_C(COMMAND_VALIDATE, PTools, CParticleTool::CommandValidate);
    REGISTER_CMD_CE(COMMAND_CLEAR, "File\\Clear", xr_shortcut('N', false, true, false), PTools, CParticleTool::CommandClear, true);
    REGISTER_CMD_CE(COMMAND_PLAY_CURRENT, "Particles\\Play", xr_shortcut(), PTools, CParticleTool::CommandPlayCurrent, true);
    REGISTER_SUB_CMD_CE(COMMAND_STOP_CURRENT, "Particles", PTools, CParticleTool::CommandStopCurrent, true);
    APPEND_SUB_CMD("Stop Immediate", xr_shortcut(), 0, 0);
    APPEND_SUB_CMD("Stop Deffered", xr_shortcut(), 1, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_S(COMMAND_REFRESH_UI_BAR, CommandRefreshUIBar);
    REGISTER_CMD_S(COMMAND_RESTORE_UI_BAR, CommandRestoreUIBar);
    REGISTER_CMD_S(COMMAND_SAVE_UI_BAR, CommandSaveUIBar);
    REGISTER_CMD_S(COMMAND_UPDATE_TOOLBAR, CommandUpdateToolBar);
    REGISTER_CMD_S(COMMAND_UPDATE_CAPTION, CommandUpdateCaption);
    REGISTER_CMD_S(COMMAND_JUMP_TO_ITEM, CommandJumpToItem);
    REGISTER_CMD_C(COMMAND_SAVE_XR, PTools, CParticleTool::CommandSaveXR);
    REGISTER_CMD_C(COMMAND_LOAD_XR, PTools, CParticleTool::CommandLoadXR);
    REGISTER_CMD_C(COMMAND_COMPACT_PARTICLES, PTools, CParticleTool::Compact);
    REGISTER_CMD_CE(COMMAND_CREATE_GROUP_FROM_SELECTED, "Particles\\CreateGroupFromEffect", xr_shortcut(), PTools, CParticleTool::CreateGroupFromSelected, true);
}

void CParticleMain::OnDrawUI()
{
    inherited::OnDrawUI();
    PTools->OnDrawUI();
}

char* CParticleMain::GetCaption()
{
    static char Caption[] = "particles";
    return Caption;
}

bool CParticleMain::ApplyShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

bool CParticleMain::ApplyGlobalShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyGlobalShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

void CParticleMain::RealUpdateScene()
{
    inherited::RealUpdateScene();
}
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
// Common
//---------------------------------------------------------------------------
void CParticleMain::ResetStatus()
{

}
void CParticleMain::SetStatus(LPCSTR s, bool bOutLog)
{

}
void CParticleMain::ProgressDraw()
{
    inherited::ProgressDraw();

}
//---------------------------------------------------------------------------
void CParticleMain::OutCameraPos()
{
    VERIFY(m_bReady);

}
//---------------------------------------------------------------------------
void CParticleMain::OutUICursorPos()
{
    VERIFY(m_bReady);

}
//---------------------------------------------------------------------------
void CParticleMain::OutGridSize()
{

}
//---------------------------------------------------------------------------
void CParticleMain::OutInfo()
{

}
//---------------------------------------------------------------------------
void CParticleMain::RealQuit()
{
    inherited::Quit();
}
//---------------------------------------------------------------------------

HICON CParticleMain::EditorIcon()
{
    const auto Icon = reinterpret_cast<HICON>(SendMessage(Device.m_hWnd, WM_GETICON, ICON_BIG, 0));
    return Icon ? Icon : reinterpret_cast<HICON>(GetClassLongPtr(Device.m_hWnd, GCLP_HICON));
}
