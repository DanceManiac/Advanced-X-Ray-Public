// HybridXRay e9e52c53, UIEditLightAnim and ELightAnimLibrary document commands.
#include "UIEditLightAnim.h"

bool UIEditLightAnim::SaveLibrary(LPCSTR Filename)
{
    CMemoryWriter Data;
    WriteHistory(Data);
    return Data.save_to(Filename);
}

bool UIEditLightAnim::AppendItem(LPCSTR Name, LPCSTR ParentName)
{
    CLAItem* Parent = ParentName ? Library.FindItem(ParentName) : nullptr;
    if (!ValidName(Name) || ItemExists(Name) || (ParentName && !Parent))
        return false;
    Library.AppendItem(Name, Parent);
    m_LastSelection = Name;
    Modified();
    return true;
}

bool UIEditLightAnim::OnRenameItem(LPCSTR OldName, LPCSTR NewName)
{
    auto Item = Library.FindItem(OldName);
    if (!Item || !ValidName(NewName) || ItemExists(NewName))
        return false;
    Item->cName = NewName;
    m_LastSelection = *Item->cName;
    Modified();
    return true;
}

bool UIEditLightAnim::OnRemoveItem(LPCSTR Name)
{
    auto It = Library.FindItemI(Name);
    if (It == Library.Items.end() || Library.Items.size() == 1)
        return false;
    xr_delete(*It);
    Library.Items.erase(It);
    if (!Current())
        m_LastSelection = FirstItem();
    Modified();
    return true;
}
