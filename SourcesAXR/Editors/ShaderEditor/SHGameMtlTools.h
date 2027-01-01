#pragma once
#include "SHToolsInterface.h"
#include "../xrECore/Engine/xrGameMaterialLibraryEditors.h"

// Material and pair tools share the same document and undo history.
class CSHGameMtlTools final : public ISHTools
{
    xrGameMaterialLibraryEditors Owned;
    xrGameMaterialLibraryEditors& Library;
    friend class CSHGameMtlPanel;
    bool ReadHistory(IReader& Data) override { return Library.ReadLibrary(Data, true); }
    bool SaveLibrary(LPCSTR Filename) override;
    LPCSTR FirstItem() override;
    bool ItemExists(LPCSTR Name) override { return Library.GetMaterial(Name) != nullptr; }

public:
    explicit CSHGameMtlTools(u32 Limit) : ISHTools(Limit), Library(Owned) {}
    explicit CSHGameMtlTools(xrGameMaterialLibraryEditors& Session) : ISHTools(0), Library(Session)
    {
        DeferSnapshots = true;
    }
    xrGameMaterialLibraryEditors& Materials() { return Library; }
    SDKMaterial* Current() { return Library.GetMaterial(m_LastSelection.c_str()); }
    bool AppendItem(LPCSTR Name, LPCSTR ParentName = nullptr) override;
    bool AppendItem(LPCSTR Name, bool Dynamic, SDKMaterial* Parent);
    bool OnRenameItem(LPCSTR OldName, LPCSTR NewName) override;
    bool OnRemoveItem(LPCSTR Name) override;
    void WriteHistory(CMemoryWriter& Data) override { Library.WriteLibrary(Data); }
};
