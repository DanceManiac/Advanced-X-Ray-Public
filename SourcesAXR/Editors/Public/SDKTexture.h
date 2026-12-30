// Shared AXR SDK DDS codec for the editor and the offline level compilers.
#pragma once
#include <d3dx11tex.h>
#include <wrl/client.h>

inline bool ReadSDKTexture(ID3D11Device* Device, IReader& Input, xr_vector<u32>& Pixels, u32& Width, u32& Height)
{
    D3DX11_IMAGE_LOAD_INFO Info;
    Info.MipLevels = 1;
    Info.Usage = D3D11_USAGE_STAGING;
    Info.BindFlags = 0;
    Info.CpuAccessFlags = D3D11_CPU_ACCESS_READ;
    Info.MiscFlags = 0;
    Info.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    Microsoft::WRL::ComPtr<ID3D11Resource> Resource;
    HRESULT Result = D3DX11CreateTextureFromMemory(Device, Input.pointer(), Input.length(),
        &Info, nullptr, Resource.GetAddressOf(), nullptr);
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Texture;
    if (FAILED(Result) || FAILED(Resource.As(&Texture)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Texture->GetDesc(&Desc);
    if (Desc.ArraySize != 1 || Desc.Format != Info.Format)
        return false;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
    Device->GetImmediateContext(Context.GetAddressOf());
    D3D11_MAPPED_SUBRESOURCE Map;
    if (FAILED(Context->Map(Texture.Get(), 0, D3D11_MAP_READ, 0, &Map)))
        return false;
    Width = Desc.Width;
    Height = Desc.Height;
    Pixels.resize(Width * Height);
    for (u32 Row = 0; Row < Height; ++Row)
        CopyMemory(Pixels.data() + Row * Width, static_cast<u8*>(Map.pData) + Row * Map.RowPitch, Width * 4);
    Context->Unmap(Texture.Get(), 0);
    return true;
}

inline bool WriteSDKTexture(ID3D11Device* Device, LPCSTR Filename, const u32* Pixels, u32 Width,
    u32 Height, DXGI_FORMAT Format, bool Cube, bool Mips)
{
    if (!Device || !Pixels || !Width || !Height || (Cube && Width != Height * 6))
        return false;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
    Device->GetImmediateContext(Context.GetAddressOf());
    D3D11_TEXTURE2D_DESC Desc = {};
    Desc.Width = Cube ? Height : Width;
    Desc.Height = Height;
    Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
    Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    Desc.Usage = D3D11_USAGE_DEFAULT;
    Desc.ArraySize = Cube ? 6 : 1;
    Desc.MiscFlags = Cube ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;
    D3D11_SUBRESOURCE_DATA Source[6] = {};
    for (UINT Face = 0; Face < Desc.ArraySize; ++Face)
        Source[Face] = { Pixels + Face * Desc.Width, Width * 4, 0 };
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Raw;
    Microsoft::WRL::ComPtr<ID3DBlob> Image;
    if (FAILED(Device->CreateTexture2D(&Desc, Source, Raw.GetAddressOf())) ||
        FAILED(D3DX11SaveTextureToMemory(Context.Get(), Raw.Get(), D3DX11_IFF_DDS, Image.GetAddressOf(), 0)))
        return false;
    D3DX11_IMAGE_LOAD_INFO Info;
    Info.Format = Format;
    Info.MipLevels = Mips ? 0 : 1;
    Info.MiscFlags = Desc.MiscFlags;
    Info.MipFilter = D3DX11_FILTER_BOX;
    Microsoft::WRL::ComPtr<ID3D11Resource> Atlas;
    if (FAILED(D3DX11CreateTextureFromMemory(Device, Image->GetBufferPointer(), Image->GetBufferSize(),
        &Info, nullptr, Atlas.GetAddressOf(), nullptr)))
        return false;
    Image.Reset();
    if (FAILED(D3DX11SaveTextureToMemory(Context.Get(), Atlas.Get(), D3DX11_IFF_DDS, Image.GetAddressOf(), 0)) ||
        Image->GetBufferSize() > u32(-1))
        return false;
    IWriter* Output = FS.w_open(Filename);
    if (!Output)
        return false;
    Output->w(Image->GetBufferPointer(), u32(Image->GetBufferSize()));
    const bool Saved = Output->valid() && Output->tell() == Image->GetBufferSize();
    FS.w_close(Output);
    return Saved;
}
