#pragma once

#include "../../../xrCore/xrCore.h"
#include "../../ShaderEditor/SHToolsInterface.h"
#pragma push_macro("ENGINE_API")
#undef ENGINE_API
#define ENGINE_API
#include "../../../xrEngine/LightAnimLibrary.h"
#pragma pop_macro("ENGINE_API")

// Document operations of HybridXRay's UIEditLightAnim on the AXR library.
class UIEditLightAnim final : public ISHTools
{
    ELightAnimLibrary Library;
    bool ReadHistory(IReader& Data) override;
    bool SaveLibrary(LPCSTR Filename) override;
    LPCSTR FirstItem() override { return Library.Items.empty() ? nullptr : *Library.Items.front()->cName; }
    bool ItemExists(LPCSTR Name) override { return Library.FindItem(Name) != nullptr; }

public:
    explicit UIEditLightAnim(u32 Limit) : ISHTools(Limit) {}
    ~UIEditLightAnim() override { Library.Unload(); }
    CLAItem* Find(LPCSTR Name) { return Library.FindItem(Name); }
    CLAItem* Current() { return Library.FindItem(m_LastSelection.c_str()); }
    const LAItemVec& Items() const { return Library.Items; }
    bool AppendItem(LPCSTR Name, LPCSTR ParentName = nullptr) override;
    bool OnRenameItem(LPCSTR OldName, LPCSTR NewName) override;
    bool OnRemoveItem(LPCSTR Name) override;
    void WriteHistory(CMemoryWriter& Data) override;
};
