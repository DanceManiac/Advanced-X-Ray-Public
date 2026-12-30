// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UI_MainCommand.cpp.
// AXR owns the application lifetime. Only the first workspace attaches to R4.
#include "ui_main.h"
#include "UI_ToolsCustom.h"
#include "EditorPreferences.h"
#include "UIWeatherPropForm.h"
#include "UIEditLightAnimForm.h"
#include "UIAboutForm.h"
#include "UIImageEditorForm.h"
#include "UISoundEditorForm.h"
#include "UIMinimapEditorForm.h"
#include "UIMoveToForm.h"
#include "../../../xrEngine/device.h"

CCommandVar TUI::CommandRenderFocus(CCommandVar p1, CCommandVar p2)
{
    SetFocus(Device.m_hWnd);
    return 1;
}
CCommandVar TUI::CommandBreakLastOperation(CCommandVar p1, CCommandVar p2)
{
    // if (mrYes == ELog.DlgMsg(mtConfirmation, TMsgDlgButtons() << mbYes << mbNo, "Are you sure to break current action?"))
    if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to break current action?"))
    {
        NeedBreak();
        ELog.Msg(mtInformation, "~ Execution canceled.");
    }
    return 1;
}
CCommandVar TUI::CommandRenderResize(CCommandVar p1, CCommandVar p2)
{
    Resize();
    return TRUE;
}

CCommandVar CommandInitialize(CCommandVar p1, CCommandVar p2)
{
    if (TUI::ActiveWorkspace == TUI::Level)
    {
        if (!UI->OnCreate())
            return FALSE;
    }
    else
        UI->BeginWorkspace();
    EPrefs->OnCreate();
    if (!Tools->OnCreate())
    {
        EPrefs->OnDestroy();
        UI->OnDestroy();
        return FALSE;
    }
    EPrefs->Load();
    ExecCommand(COMMAND_RESTORE_UI_BAR);
    ExecCommand(COMMAND_REFRESH_UI_BAR);
    ExecCommand(COMMAND_CLEAR);
    ExecCommand(COMMAND_RENDER_FOCUS);
    ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
    ExecCommand(COMMAND_RENDER_RESIZE);
    return TRUE;
}

CCommandVar CommandDestroy(CCommandVar p1, CCommandVar p2)
{
    if (TUI::ActiveWorkspace == TUI::Level)
        UIWeatherPropForm::Close();
    ExecCommand(COMMAND_SAVE_UI_BAR);
    EPrefs->OnDestroy();
    ExecCommand(COMMAND_CLEAR);
    Tools->OnDestroy();
    UI->OnDestroy();
    return TRUE;
}

CCommandVar CommandQuit(CCommandVar p1, CCommandVar p2)
{
    UI->Quit();
    return TRUE;
}

CCommandVar CommandEditorPrefs(CCommandVar p1, CCommandVar p2)
{
    EPrefs->Edit();
    return TRUE;
}

CCommandVar CommandChangeAction(CCommandVar p1, CCommandVar p2)
{
    Tools->SetAction(ETAction(u32(p1)));
    return TRUE;
}

CCommandVar CommandChangeAxis(CCommandVar p1, CCommandVar p2)
{
    Tools->SetAxis(ETAxis(u32(p1)));
    return TRUE;
}

CCommandVar CommandSimulate(CCommandVar p1, CCommandVar p2)
{
    Tools->Simulate();

    return TRUE;
}

CCommandVar CommandUseSimulatePositions(CCommandVar p1, CCommandVar p2)
{
    Tools->UseSimulatePositions();

    return TRUE;
}

CCommandVar CommandSetSettings(CCommandVar p1, CCommandVar p2)
{
    Tools->SetSettings(p1, p2);
    return TRUE;
}

CCommandVar CommandMinimapEditor(CCommandVar p1, CCommandVar p2)
{
    UIMinimapEditorForm::Show();
    return TRUE;
}

CCommandVar CommandSoundEditor(CCommandVar p1, CCommandVar p2)
{
    UISoundEditorForm::Show();
    return TRUE;
}

CCommandVar CommandSyncSounds(CCommandVar p1, CCommandVar p2)
{
    if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to synchronize sounds?") != mrYes)
        return FALSE;
    return CSoundManager::SynchronizeSounds() ? TRUE : FALSE;
}

CCommandVar CommandImageEditor(CCommandVar p1, CCommandVar p2)
{
    UIImageEditorForm::Show(false);
    return TRUE;
}

CCommandVar CommandCheckTextures(CCommandVar p1, CCommandVar p2)
{
    UIImageEditorForm::ImportTextures();
    return TRUE;
}

CCommandVar CommandRefreshTextures(CCommandVar p1, CCommandVar p2)
{
    if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to synchronize textures?") != mrYes)
        return FALSE;
    return ImageLib.SynchronizeTextures() ? TRUE : FALSE;
}

CCommandVar CommandAboutEditor(CCommandVar p1, CCommandVar p2)
{
    UIAboutForm::Show();
    return TRUE;
}

CCommandVar CommandReloadTextures(CCommandVar p1, CCommandVar p2)
{
    Tools->EvictTextures();
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandUnloadTextures(CCommandVar p1, CCommandVar p2)
{
    Tools->EvictTextures();
    return TRUE;
}

CCommandVar CommandEvictTextures(CCommandVar p1, CCommandVar p2)
{
    Tools->EvictTextures();
    return TRUE;
}

CCommandVar CommandLightAnimEditor(CCommandVar p1, CCommandVar p2)
{
    return UIEditLightAnimForm::Show() ? TRUE : FALSE;
}

CCommandVar CommandWeatherProperties(CCommandVar p1, CCommandVar p2)
{
    TUI::RequestedWorkspace = TUI::Level;
    UIWeatherPropForm::Show();
    return TRUE;
}

CCommandVar CommandCheckModified(CCommandVar p1, CCommandVar p2)
{
    return Tools->IsModified();
}

CCommandVar CommandExit(CCommandVar p1, CCommandVar p2)
{
    return CommandQuit(p1, p2);
}

CCommandVar CommandShowProperties(CCommandVar p1, CCommandVar p2)
{
    if (p1.IsString())
    {
        xr_string SSS = p1;
        Tools->ShowProperties(SSS.c_str());
    }
    else
        Tools->ShowProperties(NULL);
    return TRUE;
}

CCommandVar CommandUpdateProperties(CCommandVar p1, CCommandVar p2)
{
    Tools->UpdateProperties(p1);
    return TRUE;
}

CCommandVar CommandRefreshProperties(CCommandVar p1, CCommandVar p2)
{
    Tools->RefreshProperties();
    return TRUE;
}

CCommandVar CommandZoomExtents(CCommandVar p1, CCommandVar p2)
{
    Tools->ZoomObject(p1);
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandToggleRenderWire(CCommandVar p1, CCommandVar p2)
{
    if (UI->FillMode != TUI::Wireframe)
        UI->FillMode = TUI::Wireframe;
    else
        UI->FillMode = TUI::Solid;
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandToggleSafeRect(CCommandVar p1, CCommandVar p2)
{
    UI->ViewFlags.set(rsDrawSafeRect, !UI->ViewFlags.is(rsDrawSafeRect));
    ExecCommand(COMMAND_RENDER_RESIZE);
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandToggleGrid(CCommandVar p1, CCommandVar p2)
{
    UI->ViewFlags.set(rsDrawGrid, !UI->ViewFlags.is(rsDrawGrid));
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandUpdateGrid(CCommandVar p1, CCommandVar p2)
{
    clamp(EPrefs->grid_cell_count, 10u, 1000u);
    clamp(EPrefs->grid_cell_size, 0.1f, 10.f);
    UI->OutGridSize();
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandGridNumberOfSlots(CCommandVar p1, CCommandVar p2)
{
    if (p1)
        EPrefs->grid_cell_count += 2;
    else
        EPrefs->grid_cell_count = _max(EPrefs->grid_cell_count, 12u) - 2;
    ExecCommand(COMMAND_UPDATE_GRID);
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandGridSlotSize(CCommandVar p1, CCommandVar p2)
{
    float step = 1.f;
    float val  = EPrefs->grid_cell_size;
    if (p1)
    {
        if (val < 1)
            step /= 10.f;
        EPrefs->grid_cell_size += step;
    }
    else
    {
        if (fsimilar(val, 1.f) || (val < 1))
            step /= 10.f;
        EPrefs->grid_cell_size -= step;
    }
    ExecCommand(COMMAND_UPDATE_GRID);
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandMoveCameraTo(CCommandVar p1, CCommandVar p2)
{
    if (!UI->IsPushedOfType<UIMoveToForm>())
        UI->Push(xr_new<UIMoveToForm>(), true);

    return TRUE;
}

CCommandVar ExecuteCommandList(LPCSTR text)
{
    static unsigned Depth = 0;
    if (Depth >= 16 || !text || !*text)
        return FALSE;
    ++Depth;
    CCommandVar res = TRUE;
    IReader     F((void*)text, xr_strlen(text));
    while (!F.eof())
    {
        xr_string line, cmd, params, sp1, sp2;
        F.r_string(line);
        line = _Trim(line);
        if (!line.empty())
        {
            if (line[0] == ';' || (line.size() > 1 && line[0] == '/' && line[1] == '/'))
                continue;
            _GetItem(line.c_str(), 0, cmd, '(');
            _GetItem(line.c_str(), 1, params, '(');
            _GetItem(params.c_str(), 0, params, ')');
            _GetItem(params.c_str(), 0, sp1, ',');
            _GetItem(params.c_str(), 1, sp2, ',');
            // parse cmd
            xr_string cmd_name, sub_cmd_name;
            _GetItem(cmd.c_str(), 0, cmd_name, '.');
            _GetItem(cmd.c_str(), 1, sub_cmd_name, '.');

            SECommand* CMD = FindCommandByName(cmd_name.c_str());
            if (CMD)
            {
                SESubCommand* SUB = sub_cmd_name.empty() ? nullptr : FindSubCommandByName(CMD, sub_cmd_name.c_str());
                if (!sub_cmd_name.empty() && !SUB)
                {
                    ELog.DlgMsg(mtError, "& Can't find sub-command: '%s'", sub_cmd_name.c_str());
                    res = FALSE;
                    break;
                }
                // parse params
                CCommandVar p1, p2;
                if (SUB)
                {
                    p1 = SUB->p0;
                    p2 = SUB->p1;
                }
                ParseParam(sp1, p1);
                ParseParam(sp2, p2);
                // execute command
                if (FALSE == ExecCommand(CMD->idx, p1, p2))
                {
                    ELog.DlgMsg(mtError, "& Can't execute command: '%s'", cmd.c_str());
                    res = FALSE;
                    break;
                }
            }
            else
            {
                ELog.DlgMsg(mtError, "& Can't find command: '%s'", cmd.c_str());
                res = FALSE;
                break;
            }
        }
    }
    --Depth;
    return res;
}

CCommandVar CommandExecuteCommandList(CCommandVar _p1, CCommandVar _p2)
{
    if (!_p1.IsString())
        return FALSE;
    xr_string cmds_text = _p1;
    return ExecuteCommandList(cmds_text.c_str());
}

CCommandVar CommandRunMacro(CCommandVar p1, CCommandVar p2)
{
    xr_string fn;
    if (p1.IsString())
    {
        fn         = xr_string(p1);
        if (fn.empty())
            return FALSE;
        IReader* F = FS.r_open(fn.c_str());
        if (NULL == F)
            F = FS.r_open("$import$", fn.c_str());
        if (F)
        {
            xr_string Text((LPCSTR)F->pointer(), F->length());
            FS.r_close(F);
            return ExecCommand(COMMAND_EXECUTE_COMMAND_LIST, Text);
        }
    }
    else
    {
        SECommand* CMD = GetEditorCommands()[COMMAND_RUN_MACRO];
        VERIFY(CMD);
        u32 num = p1;
        if (num >= CMD->sub_commands.size() || !CMD->sub_commands[num]->p0.IsString())
            return FALSE;
        SESubCommand* SUB = CMD->sub_commands[num];
        fn                = xr_string(SUB->p0);
        return ExecCommand(COMMAND_RUN_MACRO, fn, p2);
    }
    return FALSE;
}

CCommandVar CommandAssignMacro(CCommandVar p1, CCommandVar p2)
{
    SECommand* Macros = GetEditorCommands()[COMMAND_RUN_MACRO];
    if (!Macros || !p1.IsInteger() || u32(p1) >= Macros->sub_commands.size())
        return FALSE;
    xr_string fn = p2.IsString() ? xr_string(p2) : xr_string("");
    if (p2.IsString())
    {
        if (0 == fn.find(FS.get_path("$import$")->m_Path))
            fn = xr_string(fn.c_str() + xr_strlen(FS.get_path("$import$")->m_Path));
        Macros->sub_commands[u32(p1)]->p0 = fn;
        return TRUE;
    }
    else
    {
        if (EFS.GetOpenName("$import$", fn, false, NULL, 2))
            return ExecCommand(COMMAND_ASSIGN_MACRO, p1, fn);
    }
    return FALSE;
}

CCommandVar CommandMuteSound(CCommandVar p1, CCommandVar p2)
{
    UI->ViewFlags.set(rsMuteSounds, u32(p1) != 0);
    return TRUE;
}

void TUI::RegisterCommands()
{
    REGISTER_CMD_S(COMMAND_INITIALIZE, CommandInitialize);
    REGISTER_CMD_S(COMMAND_DESTROY, CommandDestroy);
    REGISTER_CMD_SE(COMMAND_EXIT, "Exit", xr_shortcut('Q', false, false, true), CommandExit, true);
    REGISTER_CMD_S(COMMAND_QUIT, CommandQuit);
    REGISTER_CMD_SE(COMMAND_EDITOR_PREF, "Editor Preference", xr_shortcut('P', false, true, false), CommandEditorPrefs, false);

    REGISTER_CMD_SE(COMMAND_SIMULATE, "Simulate", xr_shortcut(), CommandSimulate, true);
    REGISTER_CMD_SE(COMMAND_USE_SIMULATE_POSITIONS, "Use Simulate Positions", xr_shortcut(), CommandUseSimulatePositions, true);

    REGISTER_CMD_SE(COMMAND_WEATHER_PROPERTIES, "Weather Properties", xr_shortcut(), CommandWeatherProperties, true);
    REGISTER_CMD_S(COMMAND_LIGHTANIM_EDITOR, CommandLightAnimEditor);
    REGISTER_CMD_S(COMMAND_MINIMAP_EDITOR, CommandMinimapEditor);
    REGISTER_CMD_S(COMMAND_ABOUT_EDITOR, CommandAboutEditor);
    REGISTER_CMD_S(COMMAND_IMAGE_EDITOR, CommandImageEditor);
    REGISTER_CMD_S(COMMAND_CHECK_TEXTURES, CommandCheckTextures);
    REGISTER_CMD_S(COMMAND_REFRESH_TEXTURES, CommandRefreshTextures);
    REGISTER_CMD_S(COMMAND_SOUND_EDITOR, CommandSoundEditor);
    REGISTER_CMD_S(COMMAND_SYNC_SOUNDS, CommandSyncSounds);
    REGISTER_CMD_S(COMMAND_RELOAD_TEXTURES, CommandReloadTextures);
    REGISTER_CMD_S(COMMAND_UNLOAD_TEXTURES, CommandUnloadTextures);
    REGISTER_CMD_S(COMMAND_EVICT_TEXTURES, CommandEvictTextures);

    REGISTER_SUB_CMD_SE(COMMAND_CHANGE_ACTION, "Change Action", CommandChangeAction, false);
    APPEND_SUB_CMD("Select", xr_shortcut('S', false, false, false), etaSelect, 0);
    APPEND_SUB_CMD("Add", xr_shortcut('A', false, false, false), etaAdd, 0);
    APPEND_SUB_CMD("Move", xr_shortcut('D', false, false, false), etaMove, 0);
    APPEND_SUB_CMD("Rotate", xr_shortcut('R', false, false, false), etaRotate, 0);
    APPEND_SUB_CMD("Scale", xr_shortcut('T', false, false, false), etaScale, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_SUB_CMD_SE(COMMAND_CHANGE_AXIS, "Change Axis", CommandChangeAxis, false);
    APPEND_SUB_CMD("X", xr_shortcut('Z', false, false, false), etAxisX, 0);
    APPEND_SUB_CMD("Y", xr_shortcut('X', false, false, false), etAxisY, 0);
    APPEND_SUB_CMD("Z", xr_shortcut('C', false, false, false), etAxisZ, 0);
    APPEND_SUB_CMD("ZX", xr_shortcut('V', false, false, false), etAxisZX, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_S(COMMAND_SET_SETTINGS, CommandSetSettings);
    REGISTER_CMD_S(COMMAND_CHECK_MODIFIED, CommandCheckModified);
    REGISTER_CMD_SE(COMMAND_SHOW_PROPERTIES, "Show Properties", xr_shortcut(VK_RETURN, false, false, false), CommandShowProperties, false);
    REGISTER_CMD_S(COMMAND_UPDATE_PROPERTIES, CommandUpdateProperties);
    REGISTER_CMD_S(COMMAND_REFRESH_PROPERTIES, CommandRefreshProperties);
    REGISTER_SUB_CMD_SE(COMMAND_ZOOM_EXTENTS, "Zoom", CommandZoomExtents, false);
    APPEND_SUB_CMD("Extent", xr_shortcut(), 0, 0);
    APPEND_SUB_CMD("Selected", xr_shortcut('A', false, false, true), 1, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_SE(COMMAND_MOVE_CAMERA_TO, "Scene\\Move Camera To", xr_shortcut(VK_RETURN, false, true, false), CommandMoveCameraTo, false);
    REGISTER_CMD_SE(COMMAND_TOGGLE_RENDER_WIRE, "Toggle Wireframe", xr_shortcut('W', false, false, false), CommandToggleRenderWire, false);
    REGISTER_CMD_C(COMMAND_RENDER_FOCUS, this, TUI::CommandRenderFocus);
    REGISTER_CMD_CE(COMMAND_BREAK_LAST_OPERATION, "Break Last Operation", xr_shortcut(VK_CANCEL, false, true, false), this, TUI::CommandBreakLastOperation, false);
    REGISTER_CMD_SE(COMMAND_TOGGLE_SAFE_RECT, "Toggle Safe Rect", xr_shortcut('F', false, true, false), CommandToggleSafeRect, false);
    REGISTER_CMD_C(COMMAND_RENDER_RESIZE, this, TUI::CommandRenderResize);
    REGISTER_CMD_SE(COMMAND_TOGGLE_GRID, "Toggle Grid", xr_shortcut('G', false, true, false), CommandToggleGrid, false);
    REGISTER_CMD_S(COMMAND_UPDATE_GRID, CommandUpdateGrid);
    REGISTER_CMD_S(COMMAND_GRID_NUMBER_OF_SLOTS, CommandGridNumberOfSlots);
    REGISTER_SUB_CMD_SE(COMMAND_GRID_SLOT_SIZE, "Change Grid Size", CommandGridSlotSize, false);
    APPEND_SUB_CMD("Decrease", xr_shortcut(VK_OEM_4, false, false, false), 0, 0);
    APPEND_SUB_CMD("Increase", xr_shortcut(VK_OEM_6, false, false, false), 1, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_S(COMMAND_MUTE_SOUND, CommandMuteSound);
    REGISTER_CMD_S(COMMAND_EXECUTE_COMMAND_LIST, CommandExecuteCommandList);
    REGISTER_CMD_S(COMMAND_LOG_COMMANDS, CommandLogCommands);
    REGISTER_SUB_CMD_SE(COMMAND_RUN_MACRO, "Run Macro", CommandRunMacro, false);
    APPEND_SUB_CMD("Slot #1", xr_shortcut('1', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #2", xr_shortcut('2', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #3", xr_shortcut('3', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #4", xr_shortcut('4', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #5", xr_shortcut('5', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #6", xr_shortcut('6', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #7", xr_shortcut('7', true, false, false), xr_string(""), 0);
    APPEND_SUB_CMD("Slot #8", xr_shortcut('8', true, false, false), xr_string(""), 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_S(COMMAND_ASSIGN_MACRO, CommandAssignMacro);
}
