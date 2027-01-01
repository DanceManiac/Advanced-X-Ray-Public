#include "UI_MainCommand.h"

ECommandVec ECommands;
BOOL        bAllowReceiveCommand = FALSE;
bool        bAllowLogCommands    = false;
// TfrmText* frmEditCommandList = 0;
xr_string   sCommandListText;

BOOL AllowLogCommands()
{
    return bAllowLogCommands;
}

ECommandVec& GetEditorCommands()
{
    return ECommands;
}
void EnableReceiveCommands()
{
    bAllowReceiveCommand = TRUE;
}
SESubCommand* FindCommandByShortcut(const xr_shortcut& val)
{
    ECommandVec& cmds = GetEditorCommands();
    for (u32 cmd_idx = 0; cmd_idx < cmds.size(); cmd_idx++)
    {
        SECommand*& CMD = cmds[cmd_idx];
        if (CMD && CMD->editable)
        {
            VERIFY(!CMD->sub_commands.empty());
            for (u32 sub_cmd_idx = 0; sub_cmd_idx < CMD->sub_commands.size(); sub_cmd_idx++)
            {
                SESubCommand*& SUB_CMD = CMD->sub_commands[sub_cmd_idx];
                if (SUB_CMD->shortcut.similar(val))
                    return SUB_CMD;
            }
        }
    }
    return 0;
}
SECommand* FindCommandByName(LPCSTR nm)
{
    ECommandVec& cmds = GetEditorCommands();
    for (u32 cmd_idx = 0; cmd_idx < cmds.size(); cmd_idx++)
    {
        SECommand*& CMD = cmds[cmd_idx];
        if (CMD && (0 == stricmp(CMD->name, nm)))
            return CMD;
    }
    return 0;
}
SESubCommand* FindSubCommandByName(SECommand* CMD, LPCSTR nm)
{
    VERIFY(CMD && !CMD->sub_commands.empty());
    for (u32 sub_cmd_idx = 0; sub_cmd_idx < CMD->sub_commands.size(); sub_cmd_idx++)
    {
        SESubCommand* SUB_CMD = CMD->sub_commands[sub_cmd_idx];
        if (0 == stricmp(SUB_CMD->desc.c_str(), nm))
            return SUB_CMD;
    }
    return 0;
}
void ParseParam(xr_string sp, CCommandVar& res)
{
    if (!sp.empty())
    {
        u32 rs = 0, ip = 0;
        if (0 == strstr(sp.c_str(), "\""))
            rs = sscanf(sp.c_str(), "%u", &ip);
        if (1 != rs)
        {
            _GetItem(sp.c_str(), 1, sp, '\"');
            if (!sp.empty())
                res = sp;
        }
        else
            res = ip;
    }
}
CCommandVar ExecCommand(const xr_shortcut& val)
{
    SESubCommand* SUB = FindCommandByShortcut(val);
    CCommandVar   res = CCommandVar(u32(0));
    if (SUB)
        res = ExecCommand(SUB->parent->idx, SUB->p0, SUB->p1);
    return res;
}
CCommandVar ExecCommand(u32 cmd, CCommandVar p1, CCommandVar p2)
{
    if (!bAllowReceiveCommand)
        return 0;

    if (cmd >= ECommands.size() || !ECommands[cmd] || ECommands[cmd]->command.empty())
    {
        Msg("! No handler for editor command %u", cmd);
        return FALSE;
    }
    CCommandVar res;
    SECommand*  CMD = ECommands[cmd];
    static int exec_level = 0;
    if (bAllowLogCommands)
    {
        xr_string level(exec_level, '.');
        Msg("%s%s", level.c_str(), CMD->Name());
    }
    exec_level++;
    res = CMD->command(p1, p2);
    exec_level--;
    VERIFY(exec_level >= 0);
    return res;
}
void RegisterCommand(u32 cmd, SECommand* cmd_impl)
{
    if (cmd >= ECommands.size())
        ECommands.resize(cmd + 1, 0);
    SECommand*& CMD = ECommands[cmd];
    if (CMD)
    {
        Msg("RegisterCommand: command '%s' overridden by command '%s'.", CMD->desc, cmd_impl->desc);
        xr_delete(CMD);
    }
    CMD = cmd_impl;
}
void RegisterSubCommand(SECommand* cmd_impl, LPCSTR desc, xr_shortcut shortcut, CCommandVar p0, CCommandVar p1)
{
    VERIFY(cmd_impl);
    cmd_impl->AppendSubCommand(desc, p0, p1, shortcut);
}
BOOL LoadShortcuts(CInifile* ini)
{
    for (u32 cmd_idx = 0; cmd_idx < ECommands.size(); cmd_idx++)
    {
        SECommand*& CMD = ECommands[cmd_idx];
        if (CMD && CMD->editable)
        {
            for (u32 sub_cmd_idx = 0; sub_cmd_idx < CMD->sub_commands.size(); sub_cmd_idx++)
            {
                SESubCommand*& SUB = CMD->sub_commands[sub_cmd_idx];
                string256      nm;
                string_path    tmp;
                if (SUB->desc.size())
                    xr_sprintf(nm, "%s.\"%s\"", CMD->Name(), SUB->desc.c_str());
                else
                    xr_sprintf(nm, "%s", CMD->Name());
                if (ini->line_exist("shortcuts", nm))
                {
                    LPCSTR val = ini->r_string("shortcuts", nm);
                    int    res = sscanf(val, "%hu, %255[^\r\n]", &SUB->shortcut.hotkey, tmp);
                    if (2 == res)
                    {
                        xr_string sp;
                        _GetItem(tmp, 0, sp);
                        ParseParam(sp, SUB->p0);
                        _GetItem(tmp, 1, sp);
                        ParseParam(sp, SUB->p1);
                    }
                }
            }
        }
    }
    return TRUE;
}
BOOL SaveShortcuts(CInifile* ini)
{
    for (u32 cmd_idx = 0; cmd_idx < ECommands.size(); cmd_idx++)
    {
        SECommand*& CMD = ECommands[cmd_idx];
        if (CMD && CMD->editable)
        {
            for (u32 sub_cmd_idx = 0; sub_cmd_idx < CMD->sub_commands.size(); sub_cmd_idx++)
            {
                SESubCommand*& SUB = CMD->sub_commands[sub_cmd_idx];
                string256      nm;
                string_path    tmp;
                if (SUB->desc.size())
                    xr_sprintf(nm, "%s.\"%s\"", CMD->Name(), SUB->desc.c_str());
                else
                    xr_sprintf(nm, "%s", CMD->Name());
                if (SUB->p0.IsString() && SUB->p1.IsString())
                    xr_sprintf(tmp, "%d, \"%s\",\"%s\"", SUB->shortcut.hotkey, xr_string(SUB->p0).c_str(), xr_string(SUB->p1).c_str());
                else if (SUB->p0.IsInteger() && SUB->p1.IsInteger())
                    xr_sprintf(tmp, "%d, %d,%d", SUB->shortcut.hotkey, u32(SUB->p0), u32(SUB->p1));
                else if (SUB->p0.IsInteger() && SUB->p1.IsString())
                    xr_sprintf(tmp, "%d, %d,\"%s\"", SUB->shortcut.hotkey, u32(SUB->p0), xr_string(SUB->p1).c_str());
                else if (SUB->p0.IsString() && SUB->p1.IsInteger())
                    xr_sprintf(tmp, "%d, \"%s\",%d", SUB->shortcut.hotkey, xr_string(SUB->p0).c_str(), u32(SUB->p1));
                ini->w_string("shortcuts", nm, tmp);
            }
        }
    }
    return TRUE;
}
void ClearCommands()
{
    for (ECommandVecIt it = ECommands.begin(); it != ECommands.end(); it++)
        xr_delete(*it);
    ECommands.clear();
}

CCommandVar CommandLogCommands(CCommandVar _p1, CCommandVar _p2)
{
    bAllowLogCommands = !_p1;
    return TRUE;
}
