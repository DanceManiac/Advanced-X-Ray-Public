#pragma once

#include "../../../Layers/xrRender/blenders/Blender_CLSID.h"

// Match ResourceManager_Loader.cpp, chunk 2 starts with CBlender_DESC.
// Check the source class before R4 folds B_DEFAULT and B_VERT into the same blender.
inline bool ReadEditorShaderClasses(xr_map<shared_str, CLASS_ID>& Classes)
{
    Classes.clear();
    IReader* File = FS.r_open("$sdk_library$", "shaders.xr");
    if (!File)
        return false;

    IReader* Blenders = File->open_chunk(2);
    if (Blenders)
    {
        for (u32 Index = 0; ; ++Index)
        {
            IReader* Record = Blenders->open_chunk(Index);
            if (!Record)
                break;
            string128 Name;
            if (Record->elapsed() >= sizeof(CLASS_ID) + sizeof(Name))
            {
                const CLASS_ID ID = Record->r_u64();
                Record->r(Name, sizeof(Name));
                if (memchr(Name, 0, sizeof(Name)))
                    Classes.emplace(Name, ID);
            }
            Record->close();
        }
        Blenders->close();
    }
    FS.r_close(File);
    return !Classes.empty();
}

inline bool IsLightmappedShader(CLASS_ID ID)
{
    return ID == B_DEFAULT || ID == B_DEFAULT_AREF || ID == B_LmBmmD || ID == B_LmEbB || ID == B_BmmD;
}

inline void ReadEditorShaderNames(xr_vector<shared_str>& Items)
{
    // The editor's shaders.xr contains the names in chunk 3. The running
    // R4 blender registry is private to the renderer.
    IReader* File = FS.r_open("$sdk_library$", "shaders.xr");
    if (!File)
        return;
    IReader* Names = File->open_chunk(3);
    if (Names && Names->elapsed() >= sizeof(u32))
    {
        const u32 Count = Names->r_u32();
        for (u32 Index = 0; Index < Count && !Names->eof(); ++Index)
        {
            if (!memchr(Names->pointer(), 0, Names->elapsed()))
                break;
            shared_str Name;
            Names->r_stringZ(Name);
            Items.push_back(Name);
        }
    }
    if (Names)
        Names->close();
    FS.r_close(File);
}
