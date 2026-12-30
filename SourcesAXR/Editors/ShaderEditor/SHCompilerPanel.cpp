// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHCompilerTools.cpp
//---------------------------------------------------------------------------

#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"


#include "SHCompilerPanel.h"
#include "ui_shadermain.h"
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
CSHCompilerPanel::CSHCompilerPanel(const ISHInit& init): ISHPanel(init)
{
    Document.DeferSnapshots = true;
    m_Shader = 0;
}

CSHCompilerPanel::~CSHCompilerPanel() {}
//---------------------------------------------------------------------------

void CSHCompilerPanel::OnActivate()
{
    // fill items
    FillItemList();

    // Ext.m_Items->SetOnModifiedEvent		(TOnModifiedEvent(this,&CSHCompilerPanel::Modified));
    Ext.m_Items->SetOnItemCreaetEvent(TOnItemCreate(this, &CSHCompilerPanel::OnCreateItem));
    Ext.m_Items->SetOnItemCloneEvent(TOnItemClone(this, &CSHCompilerPanel::OnCloneItem));
    Ext.m_Items->SetOnItemRenameEvent(TOnItemRename(this, &CSHCompilerPanel::OnRenameItem));
    Ext.m_Items->SetOnItemRemoveEvent(TOnItemRemove(this, &CSHCompilerPanel::OnRemoveItem));

    inherited::OnActivate();
}
void CSHCompilerPanel::OnDeactivate()
{
    inherited::OnDeactivate();
}

void CSHCompilerPanel::OnFrame()
{
    inherited::OnFrame();
}
//---------------------------------------------------------------------------

bool CSHCompilerPanel::OnCreate()
{
    return Load();
}

void CSHCompilerPanel::OnDestroy()
{
    m_bModified = FALSE;
}

void CSHCompilerPanel::ApplyChanges(bool bForced) {}

bool CSHCompilerPanel::Load()
{
    return ReadDocument("shaders_xrlc.xr");
}

void CSHCompilerPanel::WriteHistory(CMemoryWriter& Data)
{
    Document.WriteHistory(Data);
}

bool CSHCompilerPanel::ReadHistory(IReader& Data)
{
    return Document.ReadHistory(Data);
}

bool CSHCompilerPanel::Save()
{
    ApplyChanges();

    // save
    string_path fn;
    FS.update_path(fn, "$sdk_library$", "shaders_xrlc.xr");


    bool bRes = Document.SaveLibrary(fn);

    if (bRes)
        m_bModified = FALSE;
    return bRes;
}

Shader_xrLC* CSHCompilerPanel::FindItem(LPCSTR name)
{
    if (name && name[0])
    {
        return m_Library.Get(name);
    }
    else
        return 0;
}

void CSHCompilerPanel::AppendItem(LPCSTR path, LPCSTR parent_name)
{
    ResetCurrentItem();
    Ext.m_ItemProps->ClearProperties();
    if (Document.AppendItem(path, parent_name))
    {
        m_LastSelection = path;
        Modified();
    }
    ExecCommand(COMMAND_UPDATE_LIST);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CSHCompilerPanel::OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type)
{
    if (type != TYPE_OBJECT)
        return;
    ApplyChanges();
    if (Document.OnRenameItem(old_full_name, new_full_name))
    {
        m_LastSelection = new_full_name;
        Modified();
    }
    ResetCurrentItem();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_LIST);
}

void CSHCompilerPanel::OnRemoveItem(LPCSTR name, EItemType type)
{
    if (type != TYPE_OBJECT)
        return;
    ResetCurrentItem();
    Ext.m_ItemProps->ClearProperties();
    if (Document.OnRemoveItem(name))
        Modified();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_LIST);
}

void CSHCompilerPanel::SetCurrentItem(LPCSTR name, bool bView)
{
    if (m_bLockUpdate)
        return;

    Shader_xrLC* S = FindItem(name);
    // load shader
    if (m_Shader != S)
    {
        m_Shader = S;
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        if (bView)
            ViewSetCurrentItem(name);
    }
}

void CSHCompilerPanel::ResetCurrentItem()
{
    m_Shader = 0;
}
