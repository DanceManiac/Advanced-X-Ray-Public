#include "../../xrCore/xrCore.h"
#include "SHCompilerTools.h"

static_assert(sizeof(Shader_xrLC) == 144, "Unexpected shaders_xrlc.xr record size");



void CSHCompilerTools::WriteHistory(CMemoryWriter& Data)
{
    const auto& Items = m_Library.Library();
    if (!Items.empty())
        Data.w(Items.data(), u32(Items.size() * sizeof(Shader_xrLC)));
}

bool CSHCompilerTools::ReadHistory(IReader& Data)
{
    if (!Data.length() || Data.length() % sizeof(Shader_xrLC))
        return false;
    Shader_xrLCVec Incoming(Data.length() / sizeof(Shader_xrLC));
    Data.r(Incoming.data(), Data.length());
    for (const auto& Item : Incoming)
        if (!Item.Name[0] || !memchr(Item.Name, 0, sizeof(Item.Name)))
            return false;
    m_Library.Library().swap(Incoming);
    return true;
}





bool CSHCompilerTools::AppendItem(LPCSTR Name, LPCSTR ParentName)
{
    if (!ValidName(Name) || m_Library.Get(Name))
        return false;
    Shader_xrLC* Parent = ParentName ? m_Library.Get(ParentName) : nullptr;
    if (ParentName && !Parent)
        return false;
    m_LastSelection = Name;
    Shader_xrLC* Item = m_Library.Append(Parent);
    ZeroMemory(Item->Name, sizeof(Item->Name));
    xr_strcpy(Item->Name, m_LastSelection.c_str());
    Modified();
    return true;
}

bool CSHCompilerTools::OnRenameItem(LPCSTR OldName, LPCSTR NewName)
{
    if (!ValidName(OldName) || !ValidName(NewName))
        return false;
    auto Item = m_Library.Get(OldName);
    auto Existing = m_Library.Get(NewName);
    if (!Item || (Existing && Existing != Item))
        return false;
    m_LastSelection = NewName;
    ZeroMemory(Item->Name, sizeof(Item->Name));
    xr_strcpy(Item->Name, m_LastSelection.c_str());
    Modified();
    return true;
}

bool CSHCompilerTools::OnRemoveItem(LPCSTR Name)
{
    if (!ValidName(Name) || !m_Library.Get(Name) || Items().size() <= 1)
        return false;
    m_Library.Remove(Name);
    if (!Current())
        m_LastSelection = Items().front().Name;
    Modified();
    return true;
}



Shader_xrLC* CSHCompilerTools::Current()
{
    return m_Library.Get(m_LastSelection.c_str());
}


