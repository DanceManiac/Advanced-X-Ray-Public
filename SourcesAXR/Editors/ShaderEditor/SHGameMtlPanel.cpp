// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHGameMtlTools.cpp
//---------------------------------------------------------------------------
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"

#include "SHGameMtlPanel.h"

#include "ui_shadermain.h"
#include "../xrEProps/folderlib.h"
#include "UI_ShaderTools.h"
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
CSHGameMtlPanel::CSHGameMtlPanel(const ISHInit& init): ISHPanel(init), Document(STools->Materials)
{
    m_CreatingMtl      = FALSE;
    m_Mtl              = 0;
    m_GameMtlPairTools = 0;
}

CSHGameMtlPanel::~CSHGameMtlPanel() {}
//---------------------------------------------------------------------------

void CSHGameMtlPanel::OnActivate()
{
    // fill items
    FillItemList();

    /*  Ext.m_Items->SetOnModifiedEvent		(fastdelegate::bind<TOnModifiedEvent>(this,&CSHGameMtlPanel::Modified));*/
    Ext.m_Items->SetOnItemCloneEvent(TOnItemClone(this, &CSHGameMtlPanel::OnCloneItem));
    Ext.m_Items->SetOnItemCreaetEvent(TOnItemCreate(this, &CSHGameMtlPanel::OnCreateItem));
    Ext.m_Items->SetOnItemRenameEvent(TOnItemRename(this, &CSHGameMtlPanel::OnRenameItem));
    Ext.m_Items->SetOnItemRemoveEvent(TOnItemRemove(this, &CSHGameMtlPanel::OnRemoveItem));
    inherited::OnActivate();
}

void CSHGameMtlPanel::OnDeactivate()
{
    inherited::OnDeactivate();
}

void CSHGameMtlPanel::OnFrame()
{
    inherited::OnFrame();
    if (m_CreatingMtl)
    {
        bool       change = true;
        shared_str result;
        if (UIChooseForm::GetResult(change, result))
        {
            if (change)
            {
                AppendItem(m_CreatingMtlPath.c_str(), stricmp(result.c_str(), "dynamic") == 0);
            }
            m_CreatingMtl = FALSE;
        }
    }
}
void CSHGameMtlPanel::OnDrawUI()
{
    if (m_CreatingMtl)
    {
        UIChooseForm::Update();
    }
}
//---------------------------------------------------------------------------

bool CSHGameMtlPanel::OnCreate()
{
    m_GameMtlPairTools = STools->FindTools(aeMtlPair);
    R_ASSERT(m_GameMtlPairTools);
    // The common editor session already owns the loaded material library.
    return true;
}

void CSHGameMtlPanel::OnDestroy()
{
    m_bModified = FALSE;
}



void CSHGameMtlPanel::FillItemList()
{
    ListItemsVec items;
    for (SDKMaterialIt m_it = STools->Materials.FirstMaterial(); m_it != STools->Materials.LastMaterial(); m_it++)
        LHelper().CreateItem(items, *(*m_it)->m_Name, 0);
    // assign items
    Ext.m_Items->AssignItems(items, 0, false);
}

bool CSHGameMtlPanel::Load()
{
    return STools->ReloadMaterials();
}

void CSHGameMtlPanel::WriteHistory(CMemoryWriter& Data)
{
    Document.WriteHistory(Data);
}

bool CSHGameMtlPanel::ReadHistory(IReader& Data)
{
    return Document.ReadHistory(Data);
}

bool CSHGameMtlPanel::Save()
{
    ResetCurrentItem();
    m_bLockUpdate = TRUE;


    bool bRes     = STools->Materials.Save();

    m_bLockUpdate = FALSE;

    if (bRes)
        m_bModified = FALSE;
    return bRes;
}

SDKMaterial* CSHGameMtlPanel::FindItem(LPCSTR name)
{
    if (name && name[0])
    {
        return STools->Materials.GetMaterial(name);
    }
    else
        return 0;
}

void CSHGameMtlPanel::FillChooseMtlType(ChooseItemVec& items, void* param)
{
    items.push_back(SChooseItem("Dynamic", "Dynamic material"));
    items.push_back(SChooseItem("Static", "Static material"));
}

void CSHGameMtlPanel::AppendItem(LPCSTR path, LPCSTR parent_name)
{
    SDKMaterial* parent = FindItem(parent_name);
    if (!parent)
    {
        UIChooseForm::SelectItem(smCustom, 1, 0, TOnChooseFillItems(this, &CSHGameMtlPanel::FillChooseMtlType), 0, 0, 0, 0);
        m_CreatingMtl     = TRUE;
        m_CreatingMtlPath = path;
    }
    else
    {
        AppendItem(path, false, parent);
    }
}

void CSHGameMtlPanel::AppendItem(LPCSTR path, bool dynamic, SDKMaterial* parent)
{
    if (!Document.AppendItem(path, dynamic, parent))
    {
        ExecCommand(COMMAND_UPDATE_LIST);
        return;
    }
    m_LastSelection = path;
    ExecCommand(COMMAND_UPDATE_LIST);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    Modified();
}

void CSHGameMtlPanel::OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type)
{
    if (type == TYPE_OBJECT)
    {
        SDKMaterial* S = FindItem(old_full_name);
        if (!Document.OnRenameItem(old_full_name, new_full_name))
        {
            ExecCommand(COMMAND_UPDATE_LIST);
            return;
        }
        Modified();
        if (S == m_Mtl)
        {
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
            ExecCommand(COMMAND_UPDATE_LIST);
            m_LastSelection = m_Mtl->m_Name.c_str();

            m_Mtl           = 0;
        }
    }
}

void CSHGameMtlPanel::OnRemoveItem(LPCSTR name, EItemType type)
{
    if (type == TYPE_OBJECT)
    {
        R_ASSERT(name && name[0]);
        if (m_Mtl && m_Mtl->m_Name == name)
        {
            m_Mtl = 0;
            Tools->UpdateProperties(true);
        }
        if (Document.OnRemoveItem(name))
            Modified();
    }
}

void CSHGameMtlPanel::SetCurrentItem(LPCSTR name, bool bView)
{
    if (m_bLockUpdate)
        return;

    SDKMaterial* S = FindItem(name);
    // load material
    if (m_Mtl != S)
    {
        m_Mtl = S;
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        if (bView)
            ViewSetCurrentItem(name);
    }
}

void CSHGameMtlPanel::ResetCurrentItem()
{
    m_Mtl = 0;
}
//---------------------------------------------------------------------------

void CSHGameMtlPanel::RealUpdateList()
{
    FillItemList();
}
//------------------------------------------------------------------------------

void CSHGameMtlPanel::RealUpdateProperties()
{
    PropItemVec items;
    if (m_Mtl)
        static_cast<SGameMtlEditor*>(m_Mtl)->FillProp(items, m_CurrentItem);
    Ext.m_ItemProps->AssignItems(items);
    Ext.m_ItemProps->SetModifiedEvent(TOnModifiedEvent(this, &CSHGameMtlPanel::Modified));
}
//---------------------------------------------------------------------------

void CSHGameMtlPanel::ApplyChanges(bool bForced) {}
//---------------------------------------------------------------------------
