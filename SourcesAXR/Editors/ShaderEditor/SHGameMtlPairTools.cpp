// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHGameMtlPairTools.cpp
//---------------------------------------------------------------------------
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"


#include "SHGameMtlPairTools.h"
#include "UI_ShaderTools.h"
#include "../xrEProps/folderlib.h"
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
CSHGameMtlPairTools::CSHGameMtlPairTools(const ISHInit& init): ISHPanel(init)
{
    m_MtlPair      = 0;
    m_GameMtlTools = 0;
}

CSHGameMtlPairTools::~CSHGameMtlPairTools() {}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::OnFrame()
{
    inherited::OnFrame();
}
void CSHGameMtlPairTools::OnDrawUI()
{
    if (m_MtlPair)
        static_cast<SGameMtlPairEditor*>(m_MtlPair)->OnDrawUI();
}
//---------------------------------------------------------------------------

bool CSHGameMtlPairTools::OnCreate()
{
    m_GameMtlTools = STools->FindTools(aeMtl);
    R_ASSERT(m_GameMtlTools);
    return true;
}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::OnDestroy()
{
    m_bModified = FALSE;
}
//---------------------------------------------------------------------------



void CSHGameMtlPairTools::FillItemList()
{
    ListItemsVec items;
    for (SDKMaterialIt m0_it = STools->Materials.FirstMaterial(); m0_it != STools->Materials.LastMaterial(); m0_it++)
    {
        SDKMaterial* M0 = *m0_it;
        for (SDKMaterialIt m1_it = STools->Materials.FirstMaterial(); m1_it != STools->Materials.LastMaterial(); m1_it++)
        {
            SDKMaterial*     M1   = *m1_it;
            SDKMaterialPairIt p_it = STools->Materials.GetMaterialPairIt(M0->GetID(), M1->GetID());
            if (p_it != STools->Materials.LastMaterialPair())
                LHelper().CreateItem(items, STools->Materials.MtlPairToName(M0->GetID(), M1->GetID()), 0);
        }
    }
    Ext.m_Items->AssignItems(items);
    m_MtlPair = 0;
}
//---------------------------------------------------------------------------

bool CSHGameMtlPairTools::Load()
{
    return STools->ReloadMaterials();
}

void CSHGameMtlPairTools::WriteHistory(CMemoryWriter& Data)
{
    m_GameMtlTools->WriteHistory(Data);
}

bool CSHGameMtlPairTools::ReadHistory(IReader& Data)
{
    return m_GameMtlTools->ReadHistory(Data);
}

bool CSHGameMtlPairTools::Save()
{
    return m_GameMtlTools->Save();
}

void CSHGameMtlPairTools::Modified()
{
    // Material parameters and pair responses share a single gamemtl.xr document.
    m_GameMtlTools->Modified();
}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::RealUpdateList()
{
    FillItemList();
}
//------------------------------------------------------------------------------

void CSHGameMtlPairTools::RealUpdateProperties()
{
    PropItemVec items;
    if (m_MtlPair)
        static_cast<SGameMtlPairEditor*>(m_MtlPair)->FillProp(items);
    Ext.m_ItemProps->AssignItems(items);
    Ext.m_ItemProps->SetModifiedEvent(TOnModifiedEvent(this, &CSHGameMtlPairTools::Modified));
}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::ApplyChanges(bool bForced) {}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::OnActivate()
{
    FillItemList();
    inherited::OnActivate();
    m_StoreFlags = Ext.m_Items->m_Flags.get();
    Ext.m_Items->m_Flags.assign(0);
}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::OnDeactivate()
{
    inherited::OnDeactivate();
    Ext.m_Items->m_Flags.assign(m_StoreFlags);
}

void CSHGameMtlPairTools::SetCurrentItem(LPCSTR name, bool bView)
{
    if (m_bLockUpdate)
        return;
    SDKMaterialPair* S = STools->Materials.GetMaterialPair(name);
    // set material
    if (m_MtlPair != S)
    {
        m_MtlPair = S;
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        if (bView)
            ViewSetCurrentItem(name);
    }
}
//---------------------------------------------------------------------------

void CSHGameMtlPairTools::ResetCurrentItem()
{
    m_MtlPair = 0;
}
//---------------------------------------------------------------------------
