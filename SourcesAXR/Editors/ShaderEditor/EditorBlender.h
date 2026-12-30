#pragma once

#include "../../xrCore/xrCore.h"
#include "../../xrCore/xr_resource.h"

#pragma push_macro("ECORE_API")
#pragma push_macro("XR_SDK_SHADER_LIBRARY")
#undef ECORE_API
#define ECORE_API
#ifndef XR_SDK_SHADER_LIBRARY
#define XR_SDK_SHADER_LIBRARY
#endif
#include "../../Layers/xrRender/blenders/Blender.h"
#include "../../Layers/xrRender/blenders/Blender_CLSID.h"
#include "../../Layers/xrRender/SH_Constant.h"
#include "../../Layers/xrRender/SH_Matrix.h"
#pragma pop_macro("XR_SDK_SHADER_LIBRARY")
#pragma pop_macro("ECORE_API")

// Preserve the serialized property stream. R4 maps several IDs to the same
// implementation and omits others, so a runtime blender is not a document.
class CEditorBlender final : public CPropertyBase
{
    CBlender_DESC Description;
    xr_vector<u8> Properties;
    string16 ClassName = {};
    xr_string Comment;
    string64 Texture = {};

public:
    CBlender_DESC& getDescription() { return Description; }
    LPCSTR getName() override { return Description.cName; }
    LPCSTR getComment() override { return Comment.empty() ? ClassName : Comment.c_str(); }
    void SetComment(LPCSTR Text)
    {
        Comment = xr_string(ClassName) + " - " + Text;
    }
    bool BaseTexture(string64& Name) const
    {
        if (!*Texture || Texture[0] == '$')
            return false;
        xr_strcpy(Name, Texture);
        return true;
    }
    void Save(IWriter& Data) override;
    void Load(IReader& Data, u16 Version) override;
    bool Read(IReader& Data);
};
