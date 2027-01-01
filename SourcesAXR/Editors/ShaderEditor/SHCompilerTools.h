#pragma once

#include "../../xrEngine/Shader_xrLC.h"
#include "SHToolsInterface.h"

class CSHCompilerTools : public ISHTools
{
    friend class CSHCompilerPanel;
    Shader_xrLC_LIB m_Library;

    bool ReadHistory(IReader& Data) override;
    bool SaveLibrary(LPCSTR Filename) override { return m_Library.Save(Filename); }
    LPCSTR FirstItem() override { return Items().empty() ? nullptr : Items().front().Name; }
    bool ItemExists(LPCSTR Name) override { return m_Library.Get(Name) != nullptr; }
public:
    using ISHTools::ISHTools;
    bool AppendItem(LPCSTR Name, LPCSTR ParentName = nullptr) override;
    bool OnRenameItem(LPCSTR OldName, LPCSTR NewName) override;
    bool OnRemoveItem(LPCSTR Name) override;
    Shader_xrLC* Current();
    const Shader_xrLCVec& Items() { return m_Library.Library(); }
    void WriteHistory(CMemoryWriter& Data) override;
};
