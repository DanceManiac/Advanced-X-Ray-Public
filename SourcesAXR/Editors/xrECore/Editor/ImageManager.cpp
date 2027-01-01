// Roman-n/HybridXRay e9e52c53, xrECore/Editor/ImageManager.cpp
#include "ui_main.h"
#include "ImageManager.h"
#include "../Engine/Image.h"
#include "UI_ToolsCustom.h"
#include <d3dx11tex.h>
#include <wrl/client.h>

void SimplifyCubeMap(u32*, u32, u32, u32*, u32, u32, float, void (*)(void*, float), void*);

xr_string CImageManager::UpdateFileName(xr_string& fn)
{
    return EFS.AppendFolderToName(fn, 1, TRUE);
}

int CImageManager::GetTexturesRaw(FS_FileSet& Files)
{
    return FS.file_list(Files, "$sdk_textures$", FS_ListFiles | FS_ClampExt, "*.tga");
}

int CImageManager::GetLocalNewTextures(FS_FileSet& files)
{
    return FS.file_list(files, "$import$", FS_ListFiles | FS_RootOnly, "*.tga,*.bmp,*.dds,*.png,*.jpg");
}

static bool ReadSourceTexture(LPCSTR Path, CEditorImage& Image)
{
    LPCSTR Extension = strext(Path);
    if (!Extension || stricmp(Extension, ".dds"))
        return Image.LoadTGA(Path);

    D3DX11_IMAGE_LOAD_INFO Info;
    Info.MipLevels = 1;
    Info.Usage = D3D11_USAGE_STAGING;
    Info.BindFlags = 0;
    Info.CpuAccessFlags = D3D11_CPU_ACCESS_READ;
    Info.MiscFlags = 0;
    Info.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    auto Device = xrUIManager::GetDevice();
    Microsoft::WRL::ComPtr<ID3D11Resource> Resource;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Texture;
    if (!Device || FAILED(D3DX11CreateTextureFromFileA(Device, Path, &Info, nullptr, &Resource, nullptr)) ||
        FAILED(Resource.As(&Texture)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Texture->GetDesc(&Desc);
    if ((Desc.ArraySize != 1 && Desc.ArraySize != 6) || Desc.Format != Info.Format ||
        size_t(Desc.Width) * Desc.Height * Desc.ArraySize > UINT_MAX / sizeof(u32))
        return false;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
    Device->GetImmediateContext(&Context);
    Image.Create(Desc.Width * Desc.ArraySize, Desc.Height);
    for (u32 Face = 0; Face < Desc.ArraySize; ++Face)
    {
        D3D11_MAPPED_SUBRESOURCE Map;
        if (FAILED(Context->Map(Texture.Get(), Face, D3D11_MAP_READ, 0, &Map)))
            return false;
        for (u32 Row = 0; Row < Desc.Height; ++Row)
            CopyMemory(Image.pData + Row * Image.dwWidth + Face * Desc.Width,
                static_cast<const u8*>(Map.pData) + Row * Map.RowPitch, Desc.Width * sizeof(u32));
        Context->Unmap(Texture.Get(), Face);
    }
    return true;
}

static void SetThumbnailPixels(ETextureThumbnail& Thumb, CEditorImage& Image, bool Defaults)
{
    const u32 Width = Image.dwWidth, Height = Image.dwHeight;
    Thumb.CreateFromData(Image.pData, Width, Height);
    bool Alpha = false;
    for (size_t Index = 0; Index < size_t(Width) * Height; ++Index)
        if (color_get_A(Image.pData[Index]) != 255)
        {
            Alpha = true;
            break;
        }
    auto& Settings = Thumb._Format();
    Settings.flags.set(STextureParams::flHasAlpha, Alpha);
    if (Defaults)
    {
        Settings.fmt = Alpha ? STextureParams::tfDXT3 : STextureParams::tfDXT1;
        if (Width == Height * 6)
        {
            Settings.type = STextureParams::ttCubeMap;
            Settings.flags.set(STextureParams::flGenerateMipMaps, FALSE);
        }
    }
    Thumb.SetValid();
}

bool CImageManager::CreateTextureThumbnail(ETextureThumbnail* Thumb, LPCSTR Name, LPCSTR Path, bool Defaults)
{
    string_path Source;
    FS.update_path(Source, Path, Name);
    CEditorImage Image;
    if (!ReadSourceTexture(Source, Image))
        return false;
    SetThumbnailPixels(*Thumb, Image, Defaults);
    Thumb->VFlip();
    Thumb->m_Age = FS.get_file_age(Source);
    return true;
}

bool CImageManager::SafeCopyLocalToServer(const FS_FileSet& Files)
{
    for (const auto& Entry : Files)
    {
        string_path Source, Target;
        FS.update_path(Source, "$import$", Entry.name.c_str());
        xr_string Relative = EFS.ChangeFileExt(Entry.name, ".tga");
        UpdateFileName(Relative);
        FS.update_path(Target, "$sdk_textures$", Relative.c_str());
        if (FS.exist(Target) && ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Replace '%s'?", Relative.c_str()) != mrYes)
            return false;
        CEditorImage Image;
        if (!ReadSourceTexture(Source, Image) || !Image.SaveTGA(Target))
            return false;
    }
    return true;
}

bool CImageManager::SynchronizeTextures(const FS_FileSet* Files)
{
    FS_FileSet All;
    if (!Files)
    {
        GetTexturesRaw(All);
        Files = &All;
    }
    bool Success = true;
    SPBItem* Progress = Files->empty() ? nullptr : UI->ProgressStart(Files->size(), "Synchronize textures...");
    for (const auto& Entry : *Files)
    {
        if (UI->NeedAbort())
        {
            Success = false;
            break;
        }
        Progress->Inc(Entry.name.c_str());
        const xr_string& Name = Entry.name;
        string_path Source, Params, Target;
        FS.update_path(Source, "$sdk_textures$", (Name + ".tga").c_str());
        FS.update_path(Params, "$sdk_game_textures$", (Name + ".thm").c_str());
        FS.update_path(Target, "$sdk_game_textures$", (Name + ".dds").c_str());
        const bool Existing = FS.exist(Params) != nullptr;
        if (!All.empty() && Existing && FS.exist(Target) &&
            FS.get_file_age(Target) >= FS.get_file_age(Source) && FS.get_file_age(Target) >= FS.get_file_age(Params))
            continue;
        CEditorImage Image;
        ETextureThumbnail Thumb(Name.c_str(), false);
        if (!Image.LoadTGA(Source) || (Existing && !Thumb.Load()))
        {
            Msg("! Cannot read texture source or parameters for '%s'", Name.c_str());
            Success = false;
            continue;
        }
        SetThumbnailPixels(Thumb, Image, !Existing);
        const auto& Settings = Thumb._Format();
        U32Vec Data;
        Data.assign(Image.pData, Image.pData + size_t(Image.dwWidth) * Image.dwHeight);
        if (!WriteTexture(Target, Data, Image.dwWidth, Image.dwHeight, Settings.fmt,
            Settings.type == STextureParams::ttCubeMap, Settings.flags.is(STextureParams::flGenerateMipMaps)))
        {
            Msg("! DX11 failed to encode '%s' (format %u)", Name.c_str(), u32(Settings.fmt));
            Success = false;
            continue;
        }
        const int Age = int(time(nullptr));
        Thumb.Save(Age);
        FS.set_file_age(Target, Age);
    }
    if (Progress)
        UI->ProgressEnd(Progress);
    Tools->EvictTextures();
    UI->RedrawScene();
    return Success;
}

void CImageManager::RemoveTexture(LPCSTR Name, EItemType Type)
{
    if (Type != TYPE_OBJECT || !Name || !*Name || strstr(Name, "..") || strchr(Name, ':'))
        return;
    const xr_string Base(Name);
    if (!FS.exist("$sdk_textures$", (Base + ".tga").c_str()))
        return;
    FS.file_delete("$sdk_textures$", (Base + ".tga").c_str());
    for (LPCSTR Suffix : {".thm", ".dds", "#.dds"})
        if (FS.exist("$sdk_game_textures$", (Base + Suffix).c_str()))
            FS.file_delete("$sdk_game_textures$", (Base + Suffix).c_str());
    Tools->EvictTextures();
}

BOOL CImageManager::CreateSmallerCubeMap(LPCSTR Source, LPCSTR Target)
{
    CEditorImage Image;
    string_path Path;
    FS.update_path(Path, "$sdk_textures$", (xr_string(Source) + ".tga").c_str());
    if (!Image.LoadTGA(Path) || Image.dwHeight < 32 || !btwIsPow2(Image.dwHeight) || Image.dwWidth != 6 * Image.dwHeight)
        return FALSE;

    U32Vec Small(6 * 32 * 32);
    SPBItem* Progress = UI->ProgressStart(1.f, "# Cube Map: scale image...");
    SimplifyCubeMap(Image.pData, Image.dwHeight, Image.dwHeight, Small.data(), 32, 32, 16.f,
        [](void* Item, float Value) { static_cast<SPBItem*>(Item)->Update(Value); }, Progress);
    UI->ProgressEnd(Progress);
    FS.update_path(Path, "$sdk_game_textures$", (xr_string(Target) + ".dds").c_str());
    return WriteTexture(Path, Small, 6 * 32, 32, STextureParams::tfRGBA, true, false);
}
