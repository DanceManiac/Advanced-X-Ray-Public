#pragma once
#include "SHToolsInterface.h"
#include "../../xrSound/SoundRender_Environment.h"

class CSHSoundEnvTools : public ISHTools
{
    friend class CSHSoundEnvPanel;
    SoundEnvironment_LIB m_Library;
    bool ReadHistory(IReader& Data) override;
    bool SaveLibrary(LPCSTR Filename) override { return m_Library.Save(Filename); }
    LPCSTR FirstItem() override { return Items().empty() ? nullptr : *Items().front()->name; }
    bool ItemExists(LPCSTR Name) override { return m_Library.Get(Name) != nullptr; }

public:
    using ISHTools::ISHTools;
    static bool ApplyPreset(CSoundRender_Environment& Target, u32 Index);
    static void ResizeEnvironment(CSoundRender_Environment& Target, const CSoundRender_Environment& Original);
    ~CSHSoundEnvTools() override { m_Library.Unload(); }
    const SoundEnvironment_LIB::SE_VEC& Items() { return m_Library.Library(); }
    CSoundRender_Environment* Current() { return m_Library.Get(m_LastSelection.c_str()); }
    bool AppendItem(LPCSTR Name, LPCSTR ParentName = nullptr) override;
    bool OnRenameItem(LPCSTR OldName, LPCSTR NewName) override;
    bool OnRemoveItem(LPCSTR Name) override;
    void WriteHistory(CMemoryWriter& Data) override;
};
