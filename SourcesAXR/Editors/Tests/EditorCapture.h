#pragma once
#include <d3dx11tex.h>

// D3DX11 cannot encode the opaque BGRX editor target directly. Use the
// same readback as editor thumbnails and send top-down RGBA to the PNG writer.
static bool SaveEditorCapture(ID3D11Device* Device, ID3D11DeviceContext* Context,
    const TUI::RenderTargets& Target, LPCSTR File)
{
    xr_vector<u32> Source;
    u32 Width, Height;
    if (!Target.ReadPixels(Source, Width, Height))
        return false;
    xr_vector<u32> RGBA(Source.size());
    for (u32 Y = 0; Y < Height; ++Y)
    {
        const auto Row = Source.data() + size_t(Height - 1 - Y) * Width;
        for (u32 X = 0; X < Width; ++X)
            RGBA[size_t(Y) * Width + X] = color_rgba(color_get_B(Row[X]), color_get_G(Row[X]), color_get_R(Row[X]), 255);
    }
    D3D11_TEXTURE2D_DESC Desc = {};
    Desc.Width = Width;
    Desc.Height = Height;
    Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
    Desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    Desc.Usage = D3D11_USAGE_IMMUTABLE;
    Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA Data = { RGBA.data(), Width * 4, 0 };
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Image;
    HRESULT Result = Device->CreateTexture2D(&Desc, &Data, &Image);
    if (SUCCEEDED(Result))
        Result = D3DX11SaveTextureToFileA(Context, Image.Get(), D3DX11_IFF_PNG, File);
    if (FAILED(Result))
        printf("PNG capture %s failed (%08lX)\n", File, Result);
    return SUCCEEDED(Result);
}
