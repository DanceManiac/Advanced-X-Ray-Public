#pragma once
#include "../xrECore/Editor/LibraryHistory.h"

// Document lifetime and selection from HybridXRay's ISHTools. All editing
// remains in the native AXR libraries. A failed import preserves live data.
class ISHTools
{
    CLibraryHistory History;
    u32 UndoLimit;

protected:
    // Interactive panels coalesce property edits and item changes in their history.
    bool DeferSnapshots = false;
    xr_string m_LastSelection;
    virtual bool ReadHistory(IReader& Data) = 0;
    virtual bool SaveLibrary(LPCSTR Filename) = 0;
    virtual LPCSTR FirstItem() = 0;
    virtual bool ItemExists(LPCSTR Name) = 0;
    static bool ValidName(LPCSTR Name)
    {
        return Name && *Name && xr_strlen(Name) < 128;
    }

public:
    explicit ISHTools(u32 Limit) : UndoLimit(Limit) {}
    virtual ~ISHTools() = default;
    ISHTools(const ISHTools&) = delete;
    ISHTools& operator=(const ISHTools&) = delete;
    bool Load(LPCSTR Filename);
    bool Save(LPCSTR Filename);
    LPCSTR Selection() const { return m_LastSelection.c_str(); }
    bool SetCurrentItem(LPCSTR Name);
    virtual bool AppendItem(LPCSTR Name, LPCSTR ParentName = nullptr) = 0;
    virtual bool OnRenameItem(LPCSTR OldName, LPCSTR NewName) = 0;
    virtual bool OnRemoveItem(LPCSTR Name) = 0;
    void Modified();
    virtual void WriteHistory(CMemoryWriter& Data) = 0;
    bool IsModified() const { return History.Dirty(); }
    bool CanStep(bool Forward) const { return History.CanStep(Forward); }
    bool StepHistory(bool Forward);
};
