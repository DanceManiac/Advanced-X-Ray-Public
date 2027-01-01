// Document operations from HybridXRay SHGameMtlTools.cpp (e9e52c53).
#include "../../xrCore/xrCore.h"
#include "SHGameMtlTools.h"

LPCSTR CSHGameMtlTools::FirstItem()
{
    return Library.CountMaterial() ? *(*Library.FirstMaterial())->m_Name : "";
}

bool CSHGameMtlTools::SaveLibrary(LPCSTR Filename)
{
    CMemoryWriter Data;
    Library.WriteLibrary(Data);
    return Data.save_to(Filename);
}

bool CSHGameMtlTools::AppendItem(LPCSTR Name, LPCSTR ParentName)
{
    SDKMaterial* Parent = ParentName ? Library.GetMaterial(ParentName) : nullptr;
    return (!ParentName || Parent) && AppendItem(Name, false, Parent);
}

bool CSHGameMtlTools::AppendItem(LPCSTR Name, bool Dynamic, SDKMaterial* Parent)
{
    if (!ValidName(Name) || ItemExists(Name))
        return false;
    SDKMaterial* Item = Library.AppendMaterial(Parent);
    m_LastSelection = Name;
    Item->m_Name = m_LastSelection.c_str();
    if (!Parent && Dynamic)
    {
        Item->Flags.set(SDKMaterial::flDynamic, TRUE);
        Library.UpdateMtlPairs(Item);
    }
    Modified();
    return true;
}

bool CSHGameMtlTools::OnRenameItem(LPCSTR OldName, LPCSTR NewName)
{
    if (!ValidName(OldName) || !ValidName(NewName))
        return false;
    SDKMaterial* Item = Library.GetMaterial(OldName);
    if (!Item || (stricmp(OldName, NewName) && ItemExists(NewName)))
        return false;
    const bool Selected = Item == Current();
    Item->m_Name = NewName;
    if (Selected)
        m_LastSelection = *Item->m_Name;
    Modified();
    return true;
}

bool CSHGameMtlTools::OnRemoveItem(LPCSTR Name)
{
    if (!ValidName(Name) || !ItemExists(Name))
        return false;
    const bool Selected = Library.GetMaterial(Name) == Current();
    Library.RemoveMaterial(Name);
    if (Selected)
        m_LastSelection = FirstItem();
    Modified();
    return true;
}
