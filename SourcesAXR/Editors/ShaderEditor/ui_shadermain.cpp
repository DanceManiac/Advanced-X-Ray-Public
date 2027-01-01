// Roman-n/HybridXRay e9e52c53, ShaderEditor/ui_shadermain.cpp
//---------------------------------------------------------------------------
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"
#include "UITopBarForm.h"
#include "UILeftBarForm.h"
#include "UIRightBarForm.h"
#include "UIMainMenuForm.h"
#include "UIMainForm.h"
#include <shellapi.h>


#include "UI_ShaderMain.h"
#include "UI_ShaderTools.h"

//---------------------------------------------------------------------------

CShaderMain::CShaderMain()
{
    EPrefs = xr_new<CCustomPreferences>();
}
//---------------------------------------------------------------------------

void CShaderMain::IR_OnActivate()
{
    inherited::IR_OnActivate();
    if (STools && STools->Current())
        STools->Current()->OnPreviewFocus(true);
}

void CShaderMain::IR_OnDeactivate()
{
    if (STools && STools->Current())
        STools->Current()->OnPreviewFocus(false);
    inherited::IR_OnDeactivate();
}

CShaderMain::~CShaderMain()
{
    xr_delete(EPrefs);
}
//---------------------------------------------------------------------------

CCommandVar CShaderTool::CommandSave(CCommandVar p1, CCommandVar p2)
{
    const bool Saved = Save(0, 0);
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Saved;
}
CCommandVar CShaderTool::CommandSaveBackup(CCommandVar p1, CCommandVar p2)
{
    return ExecCommand(COMMAND_SAVE);
}
CCommandVar CShaderTool::CommandReload(CCommandVar p1, CCommandVar p2)
{
    const bool Reloaded = RequestReload();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Reloaded;
}
CCommandVar CShaderTool::CommandClear(CCommandVar p1, CCommandVar p2)
{
    UI->Camera.Reset();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return TRUE;
}
CCommandVar CShaderTool::CommandUpdateList(CCommandVar p1, CCommandVar p2)
{
    UpdateList();
    return TRUE;
}
static CCommandVar CommandRefreshUIBar(CCommandVar p1, CCommandVar p2)
{
    /* fraTopBar->RefreshBar	();
     fraLeftBar->RefreshBar	();
     fraBottomBar->RefreshBar();*/
    return TRUE;
}
static CCommandVar CommandRestoreUIBar(CCommandVar p1, CCommandVar p2)
{
    /*fraTopBar->fsStorage->RestoreFormPlacement();
    fraLeftBar->fsStorage->RestoreFormPlacement();
    fraBottomBar->fsStorage->RestoreFormPlacement();*/
    return TRUE;
}
static CCommandVar CommandSaveUIBar(CCommandVar p1, CCommandVar p2)
{
    /* fraTopBar->fsStorage->SaveFormPlacement();
     fraLeftBar->fsStorage->SaveFormPlacement();
     fraBottomBar->fsStorage->SaveFormPlacement();*/
    return TRUE;
}
static CCommandVar CommandUpdateToolBar(CCommandVar p1, CCommandVar p2)
{
    // fraLeftBar->UpdateBar();
    return TRUE;
}
static CCommandVar CommandUpdateCaption(CCommandVar p1, CCommandVar p2)
{
    // frmMain->UpdateCaption();
    return TRUE;
}

void CShaderMain::RegisterCommands()
{
    inherited::RegisterCommands();
    REGISTER_CMD_CE(COMMAND_UNDO, "Edit\\Undo", xr_shortcut('Z', false, true, false), STools, CShaderTool::CommandUndo, false);
    REGISTER_CMD_CE(COMMAND_REDO, "Edit\\Redo", xr_shortcut('Y', false, true, false), STools, CShaderTool::CommandRedo, false);
    // tools
    REGISTER_CMD_CE(COMMAND_SAVE, "File\\Save", xr_shortcut(), STools, CShaderTool::CommandSave, true);
    REGISTER_CMD_C(COMMAND_SAVE_BACKUP, STools, CShaderTool::CommandSaveBackup);
    REGISTER_CMD_CE(COMMAND_LOAD, "File\\Reload", xr_shortcut('L', false, true, false), STools, CShaderTool::CommandReload, true);
    REGISTER_CMD_CE(COMMAND_CLEAR, "File\\Clear", xr_shortcut('N', false, true, false), STools, CShaderTool::CommandClear, true);
    REGISTER_CMD_CE(COMMAND_UPDATE_LIST, "Update List", xr_shortcut(), STools, CShaderTool::CommandUpdateList, true);
    REGISTER_CMD_S(COMMAND_REFRESH_UI_BAR, CommandRefreshUIBar);
    REGISTER_CMD_S(COMMAND_RESTORE_UI_BAR, CommandRestoreUIBar);
    REGISTER_CMD_S(COMMAND_SAVE_UI_BAR, CommandSaveUIBar);
    REGISTER_CMD_S(COMMAND_UPDATE_TOOLBAR, CommandUpdateToolBar);
    REGISTER_CMD_S(COMMAND_UPDATE_CAPTION, CommandUpdateCaption);
}

void CShaderMain::OnDrawUI()
{
    TUI::OnDrawUI();
    for (auto& tool: STools->m_Tools)
    {
        tool.second->OnDrawUI();
    }
}

char* CShaderMain::GetCaption()
{
    return (LPSTR)STools->CurrentToolsName();   // "shaders&materials";
}

bool CShaderMain::ApplyShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

bool CShaderMain::ApplyGlobalShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyGlobalShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

void CShaderMain::RealUpdateScene()
{
    inherited::RealUpdateScene();
}
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
// Common
//---------------------------------------------------------------------------
void CShaderMain::ResetStatus()
{
    /*VERIFY(m_bReady);
    if (fraBottomBar->paStatus->Caption!=""){
        fraBottomBar->paStatus->Caption=""; fraBottomBar->paStatus->Repaint();
    }*/
}
void CShaderMain::SetStatus(LPCSTR s, bool bOutLog)
{
    /*	VERIFY(m_bReady);
        if (fraBottomBar->paStatus->Caption!=s){
            fraBottomBar->paStatus->Caption=s; fraBottomBar->paStatus->Repaint();
            if (bOutLog&&s&&s[0]) ELog.Msg(mtInformation,s);
        }*/
}
void CShaderMain::ProgressDraw()
{
    inherited::ProgressDraw();
    // fraBottomBar->RedrawBar();
}
//---------------------------------------------------------------------------
void CShaderMain::OutCameraPos()
{
    /*	VERIFY(m_bReady);
        xr_string s;
        const Fvector& c 	= UI->Camera.GetPosition();
        s.sprintf("C: %3.1f, %3.1f, %3.1f",c.x,c.y,c.z);
    //	const Fvector& hpb 	= UI->Camera.GetHPB();

        fraBottomBar->paCamera->Caption=s; fraBottomBar->paCamera->Repaint();*/
}
//---------------------------------------------------------------------------
void CShaderMain::OutUICursorPos()
{
    /*	VERIFY(fraBottomBar);
        xr_string s; POINT pt;
        GetCursorPos(&pt);
        s.sprintf("Cur: %d, %d",pt.x,pt.y);
        fraBottomBar->paUICursor->Caption=s; fraBottomBar->paUICursor->Repaint();*/
}
//---------------------------------------------------------------------------
void CShaderMain::OutGridSize()
{
    /*VERIFY(fraBottomBar);
    xr_string s;
    s.sprintf("Grid: %1.1f",EPrefs->grid_cell_size);
    fraBottomBar->paGridSquareSize->Caption=s; fraBottomBar->paGridSquareSize->Repaint();*/
}
//---------------------------------------------------------------------------
void CShaderMain::OutInfo()
{
    // fraBottomBar->paSel->Caption = Tools->GetInfo();
}
//---------------------------------------------------------------------------
void CShaderMain::RealQuit()
{
    UI->Quit();
}
//---------------------------------------------------------------------------

HICON CShaderMain::EditorIcon()
{
    const auto Icon = reinterpret_cast<HICON>(SendMessage(Device.m_hWnd, WM_GETICON, ICON_BIG, 0));
    return Icon ? Icon : reinterpret_cast<HICON>(GetClassLongPtr(Device.m_hWnd, GCLP_HICON));
}
