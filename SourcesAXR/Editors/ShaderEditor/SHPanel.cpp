// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHToolsInterface.cpp
//---------------------------------------------------------------------------
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"


#include "SHPanel.h"
#include "../xrEProps/FolderLib.h"
#include "../xrECore/Editor/ui_main.h"

ISHPanel::ISHPanel(const ISHInit& init)
{
    m_CurrentItem = nullptr;
    m_bModified   = FALSE;
    m_bLockUpdate = FALSE;
    Ext           = init;
}
//---------------------------------------------------------------------------

void ISHPanel::ViewSetCurrentItem(LPCSTR full_name)
{
    if (m_bLockUpdate)
        return;

    m_bLockUpdate = TRUE;
    Ext.m_Items->SelectItem(full_name);
    m_bLockUpdate = FALSE;
}
//---------------------------------------------------------------------------

bool ISHPanel::ReadDocument(LPCSTR Name)
{
    string_path Path;
    FS.update_path(Path, "$sdk_library$", Name);
    IReader* Stream = FS.exist(Path) ? FS.r_open(Path) : nullptr;
    const bool Loaded = Stream && Stream->length() && ReadHistory(*Stream);
    if (Stream)
        FS.r_close(Stream);
    if (!Loaded)
        ELog.Msg(mtError, "Cannot read shader library '%s'", Path);
    return Loaded;
}

bool ISHPanel::Reload()
{
    Ext.m_ItemProps->ClearProperties();
    ClearSelection();
    Ext.m_Items->ClearList();
    const bool Loaded = Load();
    if (Loaded && ID() != aeMtl && ID() != aeMtlPair)
        CaptureHistory(true);
    FillItemList();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_CAPTION);
    return Loaded;
}

void ISHPanel::CaptureHistory(bool Reset)
{
    if (!Reset && !History.Pending)
        return;
    CMemoryWriter Data;
    WriteHistory(Data);
    if (Reset)
        History.Clear();
    History.Push(Data, EPrefs->scene_undo_level);
    if (Reset)
        History.MarkSaved();
    m_bModified = History.Dirty();
}

bool ISHPanel::SaveDocument()
{
    if (!Save())
        return false;
    // The shader writer canonicalizes shared matrices and constants during Save.
    if (ID() == aeEngine)
        History.Pending = true;
    CaptureHistory(false);
    MarkSaved();
    return true;
}

void ISHPanel::Modified()
{
    History.Pending = true;
    m_bModified = TRUE;

    ExecCommand(COMMAND_UPDATE_CAPTION);
    ApplyChanges();
}
//---------------------------------------------------------------------------

bool ISHPanel::IfModified()
{
    if (TUI::SessionClose == TUI::ShuttingDown)
        return true;
    if (m_bModified)
    {
        int mr = ELog.DlgMsg(mtConfirmation, "The '%s' has been modified.\nDo you want to save your changes?", ToolsName());
        switch (mr)
        {
            case mrYes:
                if (!SaveDocument())
                    return false;
                m_bModified = FALSE;
                break;
            case mrNo:
                return true;
            case mrCancel:
                return false;
        }
    }
    return true;
}
//---------------------------------------------------------------------------

void ISHPanel::ZoomObject(bool bOnlySel)
{
    Fbox BB;
    BB.set(-5, -5, -5, 5, 5, 5);
    UI->Camera.ZoomExtents(BB);
}
//---------------------------------------------------------------------------

xr_string ISHPanel::ViewGetCurrentItem(bool bFolderOnly)
{
    xr_string  name;
    RStringVec lst;
    Ext.m_Items->GetSelected(lst);
    if (lst.size() == 1)
    {
        name = lst[0].c_str();
    }
    return name;
}
//---------------------------------------------------------------------------
/*
TElTreeItem* ISHPanel::ViewGetCurrentItem()
{
    return Ext.m_Items->GetSelected();
}*/
//---------------------------------------------------------------------------

void ISHPanel::OnFrame()
{
    if (m_LastSelection.size())
    {
        SetCurrentItem(m_LastSelection.c_str(), true);
        m_LastSelection = "";
    }
}
void ISHPanel::OnActivate()
{
    SetCurrentItem(m_LastSelection.c_str(), true);
    UI->RedrawScene();
}
void ISHPanel::OnDeactivate()
{
    Ext.m_PreviewProps->ClearProperties();
    m_LastSelection = ViewGetCurrentItem(false);
    ResetCurrentItem();
    m_CurrentItem = nullptr;
    Ext.m_ItemProps->ClearProperties();
    Ext.m_Items->ClearList();
}
//---------------------------------------------------------------------------
void ISHPanel::OnCloneItem(LPCSTR parent_path, LPCSTR new_full_name)
{
    AppendItem(new_full_name, parent_path);
}

void ISHPanel::OnCreateItem(LPCSTR path)
{
    AppendItem(path);
}
