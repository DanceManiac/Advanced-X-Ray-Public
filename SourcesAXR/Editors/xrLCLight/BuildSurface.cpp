// Compiler-side BGRA surface. No renderer or game window is created by a worker.
#include "stdafx.h"
#include "ETextureParams.h"
#include "../Public/SDKTexture.h"

static Microsoft::WRL::ComPtr<ID3D11Device> TextureDevice()
{
    Microsoft::WRL::ComPtr<ID3D11Device> Device;
    const HRESULT Status = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, Device.GetAddressOf(), nullptr, nullptr);
    R_ASSERT(SUCCEEDED(Status));
    return Device;
}

void BuildSurface::Clear()
{
    Pixels.clear_and_free();
    Width = Height = 0;
}

void BuildSurface::Create(u32 NewWidth, u32 NewHeight)
{
    R_ASSERT(NewWidth && NewHeight && NewWidth <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION &&
        NewHeight <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION);
    Pixels.resize(size_t(NewWidth) * NewHeight);
    Width = NewWidth;
    Height = NewHeight;
}

bool BuildSurface::LoadFromFile(LPCSTR File)
{
    Clear();
    IReader* Reader = FS.r_open(File);
    if (!Reader)
        return false;
    static const auto Device = TextureDevice();
    const bool Loaded = ReadSDKTexture(Device.Get(), *Reader, Pixels, Width, Height);
    FS.r_close(Reader);
    return Loaded;
}

void SaveLightTexture(LPCSTR Path, const u8* Data, u32 Width, u32 Height, u32 Pitch, const STextureParams& Params)
{
    R_ASSERT(Pitch == Width * sizeof(u32) && Params.fmt == STextureParams::tfDXT5);
    static const auto Device = TextureDevice();
    const bool Saved = WriteSDKTexture(Device.Get(), Path, reinterpret_cast<const u32*>(Data), Width, Height,
        DXGI_FORMAT_BC3_UNORM, false, Params.flags.is(STextureParams::flGenerateMipMaps));
    R_ASSERT2(Saved, Path);
}
