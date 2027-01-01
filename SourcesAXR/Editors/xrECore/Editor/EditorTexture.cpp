#include "EditorTexture.h"
#include <d3dx11tex.h>

EditorTexture LoadEditorTexture(ID3D11Device* Device, LPCSTR Name)
{
    EditorTexture Image;
    if (!Device || !Name || !*Name)
        return Image;
    string_path Path;
    if (strnicmp(Name, "ed\\", 3) || strstr(Name, ".."))
        return Image;
    strconcat(sizeof(Path), Path, Name + 3, ".dds");
    IReader* Data = FS.r_open("$sdk_editor_textures$", Path);
    if (!Data)
    {
        Msg("! SDK texture missing: %s", Path);
        return Image;
    }
    const HRESULT Result = D3DX11CreateShaderResourceViewFromMemory(Device, Data->pointer(),
        Data->length(), nullptr, nullptr, Image.GetAddressOf(), nullptr);
    FS.r_close(Data);
    if (FAILED(Result))
        Msg("! SDK texture %s: 0x%08x", Path, Result);
    return Image;
}
