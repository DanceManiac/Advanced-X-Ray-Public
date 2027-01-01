// Roman-n/HybridXRay e9e52c53, ActorEditor/UI_ActorMain.cpp
//---------------------------------------------------------------------------
#include "stdafx.h"
#pragma hdrstop

#include "UI_ActorMain.h"


//---------------------------------------------------------------------------
CActorMain* AUI = nullptr;
//---------------------------------------------------------------------------
/*
CActorMain::CActorMain()
{
    EPrefs			= xr_new<CAEPreferences>();
}
//---------------------------------------------------------------------------

CActorMain::~CActorMain()
{
    xr_delete		(EPrefs);
}
//---------------------------------------------------------------------------
*/
//---------------------------------------------------------------------------
// actor commands
//---------------------------------------------------------------------------

CCommandVar CActorTools::CommandSaveBackup(CCommandVar p1, CCommandVar p2)
{
    string_path fn;
    strconcat(sizeof(fn), fn, Core.UserName, "_backup.object");
    FS.update_path(fn, "$objects$", fn);
    ExecCommand(COMMAND_SAVE, xr_string(fn));
    return TRUE;
}
CCommandVar CActorTools::CommandSave(CCommandVar p1, CCommandVar p2)
{
    if (p2 == 1)
    {
        xr_string temp_fn = ATools->m_LastFileName.c_str();
        if (EFS.GetSaveName(_objects_, temp_fn))
        {
            temp_fn = EFS.ChangeFileExt(temp_fn, ".object");
            return ExecCommand(COMMAND_SAVE, temp_fn, 0);
        }
    }
    else
    {
        if (p1.IsInteger())
            return ExecCommand(COMMAND_SAVE, xr_string(ATools->m_LastFileName.c_str()), 0);
        xr_string temp_fn = xr_string(p1);
        if (temp_fn.empty())
        {
            return ExecCommand(COMMAND_SAVE, temp_fn, 1);
        }
        else
        {
            xr_strlwr(temp_fn);
            CTimer T;
            T.Start();
            CCommandVar res;
            if (Tools->Save(temp_fn.c_str()))
            {
                ELog.Msg(mtInformation, "Object '%s' successfully saved. Saving time - %3.2f(s).", m_LastFileName.c_str(), T.GetElapsed_sec());
                m_LastFileName = temp_fn.c_str();
                TUI::SavedObjects.insert(temp_fn);
                EPrefs->AppendRecentFile(m_LastFileName.c_str());
                ExecCommand(COMMAND_UPDATE_CAPTION);
                res = TRUE;
            }
            else
            {
                res = FALSE;
            }
            return res;
        }
    }
    return FALSE;
}
CCommandVar CActorTools::CommandImport(CCommandVar p1, CCommandVar p2)
{
    xr_string temp_fn = p1.IsString() ? xr_string(p1) : xr_string("");
    LPCSTR Ext = strext(temp_fn.c_str());
    if (Ext && (!stricmp(Ext, ".skl") || !stricmp(Ext, ".skls")))
    {
        if (!m_pEditObject || !m_pEditObject->IsSkeleton() || !m_pEditObject->m_SMotionRefs.empty() ||
            m_Flags.is(flReadOnlyMode) || !FS.exist(temp_fn.c_str()))
            return FALSE;
        const int Before = m_pEditObject->SMotionCount();
        const bool Imported = AppendMotion(temp_fn.c_str());
        if (m_pEditObject->SMotionCount() == Before)
            return FALSE;
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        OnMotionKeysModified();
        return Imported;
    }
    if (p1.IsString() || EFS.GetOpenName(_import_, temp_fn))
    {
        FS_Path* pp = FS.get_path(_import_);

        if (temp_fn.npos != temp_fn.find(pp->m_Path))
        {
            xr_strlwr(temp_fn);
            if (!Tools->IfModified())
                return FALSE;

            ExecCommand(COMMAND_CLEAR);
            CTimer T;
            T.Start();
            if (!ATools->Import(NULL, temp_fn.c_str()))
                return FALSE;

            m_LastFileName = temp_fn.c_str();
            ELog.Msg(mtInformation, "Object '%s' successfully imported. Loading time - %3.2f(s).", m_LastFileName.c_str(), T.GetElapsed_sec());
            if (ExecCommand(COMMAND_SAVE, temp_fn, 1))
            {
                xr_string mfn;
                mfn = temp_fn;
                EFS.MarkFile(mfn.c_str(), true);
            }
            else
            {
                ExecCommand(COMMAND_CLEAR);
            }
            return TRUE;
        }
        else
        {
            ELog.Msg(mtError, "! Invalid file path. ");
        }
    }
    return FALSE;
}
CCommandVar CActorTools::CommandExportDM(CCommandVar p1, CCommandVar p2)
{
    CCommandVar res = FALSE;
    xr_string   fn  = p1.IsString() ? xr_string(p1) : xr_string("");
    if (p1.IsString() || EFS.GetSaveName("$game_dm$", fn))
    {
        if (0 != (res = ExportDM(fn.c_str())))
            ELog.Msg(mtInformation, "+ Export complete."), ELog.Msg(mtInformation, "+        %s", fn.c_str());
        else
            ELog.Msg(mtError, "! Export failed."), ELog.Msg(mtError, "!        %s", fn.c_str());
    }
    return res;
}
CCommandVar CActorTools::CommandExportOBJ(CCommandVar p1, CCommandVar p2)
{
    CCommandVar res = FALSE;
    xr_string   fn  = p1.IsString() ? xr_string(p1) : xr_string("");

    if (p1.IsString() || EFS.GetSaveName("$import$", fn, 0, 5))
    {
        if (0 != (res = ExportOBJ(fn.c_str())))
            ELog.Msg(mtInformation, "+ Export complete."), ELog.Msg(mtInformation, "+        %s", fn.c_str());
        else
            ELog.Msg(mtError, "! Export failed."), ELog.Msg(mtError, "!        %s", fn.c_str());
    }
    return res;
}
CCommandVar CActorTools::CommandExportOGF(CCommandVar p1, CCommandVar p2)
{
    CCommandVar res = FALSE;
    xr_string   fn  = p1.IsString() ? xr_string(p1) : xr_string("");
    if (p1.IsString() || EFS.GetSaveName("$sdk_meshes$", fn, 0, 0))
    {
        if (0 != (res = ATools->ExportOGF(fn.c_str())))
            ELog.Msg(mtInformation, "+ Export complete."), ELog.Msg(mtInformation, "+        %s", fn.c_str());
        else
            ELog.Msg(mtError, "! Export failed."), ELog.Msg(mtError, "!        %s", fn.c_str());
    }
    return res;
}
CCommandVar CActorTools::CommandExportOMF(CCommandVar p1, CCommandVar p2)
{
    CCommandVar res = FALSE;
    xr_string   fn  = p1.IsString() ? xr_string(p1) : xr_string("");

    if (p1.IsString() || EFS.GetSaveName("$sdk_meshes$", fn, 0, 1))
    {
        if (0 != (res = ExportOMF(fn.c_str())))
            ELog.Msg(mtInformation, "+ Export complete."), ELog.Msg(mtInformation, "+        %s", fn.c_str());
        else
            ELog.Msg(mtError, "! Export failed."), ELog.Msg(mtError, "!        %s", fn.c_str());
    }
    return res;
}
CCommandVar CActorTools::CommandExportCPP(CCommandVar p1, CCommandVar p2)
{
    CCommandVar res = FALSE;
    xr_string   fn  = p1.IsString() ? xr_string(p1) : xr_string("");
    if (p1.IsString() || EFS.GetSaveName(_import_, fn, 0, 7))
    {
        if (0 != (res = ExportCPP(fn.c_str())))
            ELog.Msg(mtInformation, "+ Export complete."), ELog.Msg(mtInformation, "+        %s", fn.c_str());
        else
            ELog.Msg(mtError, "! Export failed."), ELog.Msg(mtError, "!        %s", fn.c_str());
    }
    return res;
}

CCommandVar CActorTools::CommandUndo(CCommandVar p1, CCommandVar p2)
{
    if (!Undo())
        ELog.Msg(mtInformation, "# Undo buffer empty");
    else
        return ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);

    return FALSE;
}
CCommandVar CActorTools::CommandRedo(CCommandVar p1, CCommandVar p2)
{
    if (!Redo())
        ELog.Msg(mtInformation, "# Redo buffer empty");
    else
        return ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);

    return FALSE;
}
CCommandVar CActorTools::CommandOptimizeMotions(CCommandVar p1, CCommandVar p2)
{
    OptimizeMotions();
    return TRUE;
}
CCommandVar CActorTools::CommandMakeThumbnail(CCommandVar p1, CCommandVar p2)
{
    MakeThumbnail();
    return TRUE;
}
CCommandVar CActorTools::CommandBatchConvert(CCommandVar p1, CCommandVar p2)
{
    xr_string File = p1.IsString() ? xr_string(p1) : xr_string();
    if (File.empty() && !EFS.GetOpenName("$import$", File, false, nullptr, 6))
        return FALSE;
    if (!FS.exist(File.c_str()))
        return FALSE;
    UI->ResetBreak();
    const bool Converted = BatchConvert(File.c_str(), 1, 1.f);
    Msg(Converted ? "+ Convert complete." : "! Convert failed.");
    return Converted;
}

char* CActorMain::GetCaption()
{
    return ATools->GetEditFileName().empty() ? "noname" : ATools->GetEditFileName().c_str();
}

bool CActorMain::ApplyShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

bool CActorMain::ApplyGlobalShortCut(DWORD Key, TShiftState Shift)
{
    return inherited::ApplyGlobalShortCut(Key, Shift);
}
//---------------------------------------------------------------------------

void CActorMain::RealUpdateScene()
{
    inherited::RealUpdateScene();
}
//---------------------------------------------------------------------------

void CActorMain::ResetStatus()
{
    VERIFY(m_bReady);

    /* if (fraBottomBar->paStatus->Caption!=""){
         fraBottomBar->paStatus->Caption=""; fraBottomBar->paStatus->Repaint();
     }*/
}
void CActorMain::SetStatus(LPCSTR s, bool bOutLog)
{
    VERIFY(m_bReady);

    /*if (fraBottomBar->paStatus->Caption!=s)
    {
        fraBottomBar->paStatus->Caption=s; fraBottomBar->paStatus->Repaint();
        if (bOutLog&&s&&s[0]) ELog.Msg(mtInformation,s);
    }*/
}

void CActorMain::ProgressDraw()
{
    inherited::ProgressDraw();
    /*fraBottomBar->RedrawBar();*/
}
//---------------------------------------------------------------------------
void CActorMain::OutCameraPos()
{
    VERIFY(m_bReady);

    /* AnsiString s;
     const Fvector& c 	= UI->Camera.GetPosition();
     s.sprintf("C: %3.1f, %3.1f, %3.1f",c.x,c.y,c.z);
 //	const Fvector& hpb 	= UI->Camera.GetHPB();

     fraBottomBar->paCamera->Caption=s; fraBottomBar->paCamera->Repaint();*/
}
//---------------------------------------------------------------------------
void CActorMain::OutUICursorPos()
{
    /*	VERIFY(fraBottomBar);
        AnsiString s; POINT pt;
        GetCursorPos(&pt);
        s.sprintf("Cur: %d, %d",pt.x,pt.y);
        fraBottomBar->paUICursor->Caption=s; fraBottomBar->paUICursor->Repaint();*/
}
//---------------------------------------------------------------------------
void CActorMain::OutGridSize()
{
    /*VERIFY(fraBottomBar);
    AnsiString s;
    s.sprintf("Grid: %1.1f",EPrefs->grid_cell_size);
    fraBottomBar->paGridSquareSize->Caption=s; fraBottomBar->paGridSquareSize->Repaint();*/
}
//---------------------------------------------------------------------------
void CActorMain::OutInfo()
{
    // fraBottomBar->paSel->Caption = Tools->GetInfo();
}
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void CAEPreferences::Load(CInifile* I)
{
    inherited::Load(I);

    bAlwaysShowKeyBar12 = R_BOOL_SAFE("ae_prefs", "always_show_keybar12", bAlwaysShowKeyBar12);
    bAlwaysShowKeyBar34 = R_BOOL_SAFE("ae_prefs", "always_show_keybar34", bAlwaysShowKeyBar34);
}

void CAEPreferences::Save(CInifile* I)
{
    inherited::Save(I);

    I->w_bool("ae_prefs", "always_show_keybar12", bAlwaysShowKeyBar12);
    I->w_bool("ae_prefs", "always_show_keybar34", bAlwaysShowKeyBar34);
}

void CAEPreferences::FillProp(PropItemVec& props)
{
    inherited::FillProp(props);

    PHelper().CreateBOOL(props, "Keybar\\show footsteps 12", &bAlwaysShowKeyBar12);
    PHelper().CreateBOOL(props, "Keybar\\show footsteps 34", &bAlwaysShowKeyBar34);
}

CActorMain::CActorMain()
{
    EPrefs = xr_new<CAEPreferences>();
}

CActorMain::~CActorMain()
{
    xr_delete(EPrefs);
}

//---------------------------------------------------------------------------
// Common command
//---------------------------------------------------------------------------
static CCommandVar CommandShowClipMaker(CCommandVar p1, CCommandVar p2)
{
    ATools->ShowClipMaker();
    return TRUE;
}
static CCommandVar CommandMakePreview(CCommandVar p1, CCommandVar p2)
{
    ATools->MakePreview();
    return TRUE;
}
static CCommandVar CommandPreviewObjPref(CCommandVar p1, CCommandVar p2)
{
    ATools->SetPreviewObjectPrefs();
    return TRUE;
}
static CCommandVar CommandSelectPreviewObj(CCommandVar p1, CCommandVar p2)
{
    ATools->SelectPreviewObject(p1);
    return TRUE;
}
static CCommandVar CommandLoadFirstRecent(CCommandVar p1, CCommandVar p2)
{
    if (EPrefs->FirstRecentFile())
        return ExecCommand(COMMAND_LOAD, xr_string(EPrefs->FirstRecentFile()));

    return FALSE;
}
static CCommandVar CommandFileMenu(CCommandVar p1, CCommandVar p2)
{
    //  FHelper.ShowPPMenu(fraLeftBar->pmSceneFile, 0);
    return TRUE;
}
static CCommandVar CommandRefreshUIBar(CCommandVar p1, CCommandVar p2)
{
    // not_implemented();
    /*  fraTopBar->RefreshBar();
      fraLeftBar->RefreshBar();
      fraBottomBar->RefreshBar();*/
    return TRUE;
}
static CCommandVar CommandRestoreUIBar(CCommandVar p1, CCommandVar p2)
{
    // not_implemented();
    /*  fraTopBar->fsStorage->RestoreFormPlacement();
      fraLeftBar->fsStorage->RestoreFormPlacement();
      fraBottomBar->fsStorage->RestoreFormPlacement();*/
    return TRUE;
}
static CCommandVar CommandSaveUIBar(CCommandVar p1, CCommandVar p2)
{
    return TRUE;
}
static CCommandVar CommandUpdateToolBar(CCommandVar p1, CCommandVar p2)
{
    // not_implemented();
    //  fraLeftBar->UpdateBar();
    return TRUE;
}
static CCommandVar CommandUpdateCaption(CCommandVar p1, CCommandVar p2)
{
    // not_implemented();
    // frmMain->UpdateCaption();
    return TRUE;
}

static CCommandVar CommandChangeTarget(CCommandVar p1, CCommandVar p2)
{
    if (p1.IsString())
    {
        ATools->SelectListItem(xr_string(p1).c_str(), 0, true, false, true);
    }
    else
    {
        switch (p1)
        {
            case 0:
                ATools->SelectListItem(BONES_PREFIX, 0, true, false, true);
                break;
            case 1:
                ATools->SelectListItem(MOTIONS_PREFIX, 0, true, false, true);
                break;
            case 2:
                ATools->SelectListItem(OBJECT_PREFIX, 0, true, false, true);
                break;
            case 3:
                ATools->SelectListItem(SURFACES_PREFIX, 0, true, false, true);
                break;
        }
    }
    return TRUE;
}
CCommandVar CActorTools::CommandClear(CCommandVar p1, CCommandVar p2)
{
    if (!IfModified())
        return FALSE;

    m_LastFileName = "";
    UI->Camera.Reset();
    Clear();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    UndoClear();
    return TRUE;
}

CCommandVar CActorTools::CommandLoad(CCommandVar p1, CCommandVar p2)
{
    xr_string temp_fn = p1.IsString() ? xr_string(p1) : xr_string("");
    if (!p1.IsString())
    {
        temp_fn = EFS.ChangeFileExt(m_LastFileName.c_str(), "");
        if (!EFS.GetOpenName(_objects_, temp_fn))
            return FALSE;
    }
    if (temp_fn.size())
    {
        xr_strlwr(temp_fn);
        if (!IfModified())
            return FALSE;

        if (!FS.exist(temp_fn.c_str()))
        {
            Msg("! Can't load file: %s", temp_fn.c_str());
            return FALSE;
        }

        ExecCommand(COMMAND_CLEAR);

        BOOL bReadOnly = !FS.can_modify_file(temp_fn.c_str());
        m_Flags.set(flReadOnlyMode, bReadOnly);

        // set enable ...
        // m_Props->SetReadOnly(bReadOnly);

        // fraLeftBar->SetReadOnly(bReadOnly);

        CTimer T;
        T.Start();
        if (!Load(temp_fn.c_str()))
        {
            return FALSE;
        }
        m_LastFileName = temp_fn.c_str();
        ELog.Msg(mtInformation, "Object '%s' successfully loaded. Loading time - %3.2f(s).", m_LastFileName.c_str(), T.GetElapsed_sec());
        EPrefs->AppendRecentFile(m_LastFileName.c_str());
        ExecCommand(COMMAND_UPDATE_CAPTION);
        ExecCommand(COMMAND_UPDATE_PROPERTIES);

        UndoClear();
        UndoSave();
    }
    return TRUE;
}

void CActorMain::RegisterCommands()
{
    inherited::RegisterCommands();
    // tools
    REGISTER_CMD_CE(COMMAND_CLEAR, "File\\Clear Scene", xr_shortcut('N', false, true, false), ATools, CActorTools::CommandClear, true);
    REGISTER_CMD_CE(COMMAND_LOAD, "File\\Load", xr_shortcut('L', false, true, false), ATools, CActorTools::CommandLoad, true);
    REGISTER_CMD_C(COMMAND_SAVE_BACKUP, ATools, CActorTools::CommandSaveBackup);
    REGISTER_SUB_CMD_CE(COMMAND_SAVE, "File", ATools, CActorTools::CommandSave, true);
    APPEND_SUB_CMD("Save", xr_shortcut('S', false, true, false), 0, 0);
    APPEND_SUB_CMD("Save As", xr_shortcut('S', false, true, true), 0, 1);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_CE(COMMAND_IMPORT, "File\\Import", xr_shortcut(), ATools, CActorTools::CommandImport, true);
    REGISTER_CMD_CE(COMMAND_EXPORT_DM, "File\\Export DM", xr_shortcut(), ATools, CActorTools::CommandExportDM, true);
    REGISTER_CMD_CE(COMMAND_EXPORT_OBJ, "File\\Export OBJ", xr_shortcut(), ATools, CActorTools::CommandExportOBJ, true);
    REGISTER_CMD_CE(COMMAND_EXPORT_OGF, "File\\Export OGF", xr_shortcut(), ATools, CActorTools::CommandExportOGF, true);
    REGISTER_CMD_CE(COMMAND_EXPORT_OMF, "File\\Export OMF", xr_shortcut(), ATools, CActorTools::CommandExportOMF, true);
    REGISTER_CMD_CE(COMMAND_EXPORT_CPP, "File\\Export CPP", xr_shortcut(), ATools, CActorTools::CommandExportCPP, true);
    REGISTER_CMD_CE(COMMAND_UNDO, "Edit\\Undo", xr_shortcut('Z', false, true, false), ATools, CActorTools::CommandUndo, false);
    REGISTER_CMD_CE(COMMAND_REDO, "Edit\\Redo", xr_shortcut('Y', false, true, false), ATools, CActorTools::CommandRedo, false);
    REGISTER_CMD_C(COMMAND_OPTIMIZE_MOTIONS, ATools, CActorTools::CommandOptimizeMotions);
    REGISTER_CMD_CE(COMMAND_MAKE_THUMBNAIL, "Make Thumbnail", xr_shortcut(), ATools, CActorTools::CommandMakeThumbnail, false);
    REGISTER_CMD_CE(COMMAND_BATCH_CONVERT, "File\\Batch Convert", xr_shortcut(), ATools, CActorTools::CommandBatchConvert, false);
    // ui
    REGISTER_CMD_S(COMMAND_SHOW_CLIPMAKER, CommandShowClipMaker);
    REGISTER_CMD_S(COMMAND_MAKE_PREVIEW, CommandMakePreview);
    REGISTER_CMD_S(COMMAND_PREVIEW_OBJ_PREF, CommandPreviewObjPref);
    REGISTER_CMD_S(COMMAND_SELECT_PREVIEW_OBJ, CommandSelectPreviewObj);
    REGISTER_CMD_SE(COMMAND_LOAD_FIRSTRECENT, "File\\Load First Recent", xr_shortcut('R', false, true, false), CommandLoadFirstRecent, true);
    REGISTER_CMD_SE(COMMAND_FILE_MENU, "File Menu", xr_shortcut('F', true, false, false), CommandFileMenu, true);
    REGISTER_CMD_S(COMMAND_REFRESH_UI_BAR, CommandRefreshUIBar);
    REGISTER_CMD_S(COMMAND_RESTORE_UI_BAR, CommandRestoreUIBar);
    REGISTER_CMD_S(COMMAND_SAVE_UI_BAR, CommandSaveUIBar);
    REGISTER_CMD_S(COMMAND_UPDATE_TOOLBAR, CommandUpdateToolBar);
    REGISTER_CMD_S(COMMAND_UPDATE_CAPTION, CommandUpdateCaption);
    REGISTER_SUB_CMD_SE(COMMAND_CHANGE_TARGET, "Change Target", CommandChangeTarget, true);
    APPEND_SUB_CMD(BONES_PREFIX, xr_shortcut(), xr_string(BONES_PREFIX), 0);
    APPEND_SUB_CMD(MOTIONS_PREFIX, xr_shortcut(), xr_string(MOTIONS_PREFIX), 0);
    APPEND_SUB_CMD(OBJECT_PREFIX, xr_shortcut(), xr_string(OBJECT_PREFIX), 0);
    APPEND_SUB_CMD(SURFACES_PREFIX, xr_shortcut(), xr_string(SURFACES_PREFIX), 0);
    REGISTER_SUB_CMD_END;
}

void CActorMain::OnDrawUI()
{
    TUI::OnDrawUI();
    ATools->OnDrawUI();
    UIBoneForm::Update();
}

Ivector2 CActorMain::GetRenderMousePosition() const
{
    return ActorMainForm->GetRenderForm()->GetMousePos();
}

HICON CActorMain::EditorIcon()
{
    const auto Icon = reinterpret_cast<HICON>(SendMessage(Device.m_hWnd, WM_GETICON, ICON_BIG, 0));
    return Icon ? Icon : reinterpret_cast<HICON>(GetClassLongPtr(Device.m_hWnd, GCLP_HICON));
}

