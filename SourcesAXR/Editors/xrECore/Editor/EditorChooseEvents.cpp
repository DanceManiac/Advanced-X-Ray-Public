// Roman-n/HybridXRay e9e52c53, xrECore/Editor/EditorChooseEvents.h
#include "../../xrEProps/stdafx.h"
#include "EditorChooseEvents.h"
#include "UIEditLightAnim.h"
#include "UIEditLightAnimForm.h"
#include <wrl/client.h>
#include "EditorTexture.h"
#include "EThumbnail.h"
#include "../Engine/xrGameMaterialLibraryInterface.h"
#include "../../ShaderEditor/SHCompilerTools.h"
void GetSoundEnvironmentNames(xr_vector<shared_str>& Names);
#include "../../ParticleEditor/ParticleLibraryDocument.h"
#include <d3dx11tex.h>

static xrGameMaterialLibraryInterface* Materials = nullptr;
static ID3D11Device* PreviewDevice = nullptr;

static UIEditLightAnim* LightAnimations = nullptr;
static ULONGLONG PreviewStart = 0;

static void FillLAnim(ChooseItemVec& Items, void*)
{
    if (LightAnimations)
        for (auto Item : LightAnimations->Items())
            Items.emplace_back(*Item->cName, "");
}

bool SampleLightAnimation(LPCSTR Name, float Time, u32& Packed)
{
    if (!Name || !*Name || !LightAnimations || !_valid(Time) || Time < 0)
        return false;
    auto Item = LightAnimations->Find(Name);
    if (!Item || Item->iFrameCount <= 0 || !_valid(Item->fFPS) || Item->fFPS <= 0 || Item->Keys.empty())
        return false;
    const float Duration = Item->Length_sec();
    if (!_valid(Duration) || Duration <= 0.f)
        return false;
    const int Frame = iFloor(fmodf(Time, Duration) * Item->fFPS);
    Packed = Frame < Item->FirstKeyFrame() ? Item->Keys.begin()->second :
        Item->InterpolateRGB(_min(Frame, Item->iFrameCount - 1));
    return true;
}

static void UpdateLAnim(LPCSTR Name, ImTextureID& Texture)
{
    u32 Pixel;
    const float Seconds = float(GetTickCount64() - PreviewStart) * 0.001f;
    if (!PreviewDevice || !SampleLightAnimation(Name, Seconds, Pixel))
        return;
    Pixel |= 0xff000000;
    UpdateEditorTexture(Texture, &Pixel, 1, 1);
}

UIEditLightAnim* EditorLightAnimations()
{
    return LightAnimations;
}

ID3D11Device* EditorPreviewDevice()
{
    return PreviewDevice;
}

void UpdateEditorTexture(ImTextureID& Texture, const u32* Pixels, UINT Width, UINT Height)
{
    if (!PreviewDevice || !Width || !Height)
        return;
    if (!Texture)
    {
        D3D11_TEXTURE2D_DESC Desc = {};
        Desc.Width = Width;
        Desc.Height = Height;
        Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
        Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA Initial = { Pixels, Width * sizeof(u32), 0 };
        Microsoft::WRL::ComPtr<ID3D11Texture2D> Image;
        if (SUCCEEDED(PreviewDevice->CreateTexture2D(&Desc, &Initial, &Image)))
            PreviewDevice->CreateShaderResourceView(Image.Get(), nullptr, &Texture);
        return;
    }
    Microsoft::WRL::ComPtr<ID3D11Resource> Image;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Context;
    Texture->GetResource(&Image);
    PreviewDevice->GetImmediateContext(&Context);
    Context->UpdateSubresource(Image.Get(), 0, nullptr, Pixels, Width * sizeof(u32), 0);
}

static void FillObject(ChooseItemVec& items, void* param)
{
    FS_FileSet lst;
    if (FS.file_list(lst, "$objects$", FS_ListFiles | FS_ClampExt, "*.object"))
    {
        FS_FileSetIt it = lst.begin();
        FS_FileSetIt _E = lst.end();
        for (; it != _E; it++)
            items.push_back(SChooseItem(it->name.c_str(), ""));
    }
}

static void SelectObject(SChooseItem* item, PropItemVec& info_items)
{
    EObjectThumbnail* thm = xr_new<EObjectThumbnail>(*item->name);
    if (thm->Valid())
        thm->FillInfo(info_items);
    xr_delete(thm);
}

static void UpdateObjectTHM(LPCSTR name, ImTextureID& ID)
{
    EObjectThumbnail* thm = xr_new<EObjectThumbnail>(name);
    if (thm->Valid())
    {
        thm->Update(ID);
    }
    else if (ID)
    {
        ID->Release();
        ID = 0;
    }
    xr_delete(thm);
}

static void FillGroup(ChooseItemVec& items, void* param)
{
    FS_FileSet lst;
    if (FS.file_list(lst, "$groups$", FS_ListFiles | FS_ClampExt, "*.group"))
    {
        FS_FileSetIt it = lst.begin();
        FS_FileSetIt _E = lst.end();
        for (; it != _E; it++)
            items.push_back(SChooseItem(it->name.c_str(), ""));
    }
}

static void SelectGroup(SChooseItem* item, PropItemVec& info_items)
{
    EGroupThumbnail* thm = xr_new<EGroupThumbnail>(*item->name);
    if (thm->Valid())
        thm->FillInfo(info_items);
    xr_delete(thm);
}

static void UpdateGroupTHM(LPCSTR name, ImTextureID& ID)
{
    EGroupThumbnail* thm = xr_new<EGroupThumbnail>(name);
    if (thm->Valid())
    {
        thm->Update(ID);
    }
    else if (ID)
    {
        ID->Release();
        ID = 0;
    }
    xr_delete(thm);
}

static void FillGameAnim(ChooseItemVec& items, void* param)
{
    FS_FileSet Files;
    FS.file_list(Files, "$game_anims$", FS_ListFiles, "*.anm,*.anms");
    FS.file_list(Files, "$sdk_anims$", FS_ListFiles, "*.anm,*.anms");
    for (const auto& File : Files)
        items.push_back(SChooseItem(File.name.c_str(), ""));
}

static void FillGameObjectMots(ChooseItemVec& items, void* param)
{
    FS_FileSet Files;
    FS.file_list(Files, "$game_meshes$", FS_ListFiles | FS_ClampExt, "*.omf");
    FS.file_list(Files, "$sdk_meshes$", FS_ListFiles | FS_ClampExt, "*.omf");
    for (const auto& File : Files)
        items.push_back(SChooseItem(File.name.c_str(), ""));
}

static void FillTexture(ChooseItemVec& items, void* param)
{
    FS_FileSet lst;
    if (FS.file_list(lst, "$sdk_game_textures$", FS_ListFiles | FS_ClampExt, "*.dds"))
    {
        FS_FileSetIt it = lst.begin();
        FS_FileSetIt _E = lst.end();
        for (; it != _E; it++)
            items.push_back(SChooseItem(it->name.c_str(), ""));
    }
}

static void FillGameMaterial(ChooseItemVec& items, void* param)
{
    auto _F = Materials->FirstMaterial();
    auto _E = Materials->LastMaterial();
    for (; _F != _E; _F++)
        items.push_back(SChooseItem(*(*_F)->m_Name, ""));
}

// All workspaces and pickers refer to the same project document. R4 accepts
// serialized data only, including edits which have not yet reached disk.
static CParticleLibraryDocument* ParticleDocument = nullptr;

CParticleLibraryDocument& EditorParticleDocument()
{
    if (!ParticleDocument)
    {
        ParticleDocument = xr_new<CParticleLibraryDocument>(32);
        if (!ParticleDocument->LoadProject())
            Msg("! Particle Editor: no readable project library");
    }
    return *ParticleDocument;
}

bool HasEditorParticles(LPCSTR Name)
{
    auto& Library = EditorParticleDocument().Library;
    return Library.FindPED(Name) || Library.FindPGD(Name);
}

IRenderVisual* CreateEditorParticles(const xrSDKViewportDraw& Draw, LPCSTR Name)
{
    auto& Library = EditorParticleDocument().Library;
    SParticlePreviewData Data;
    return Data.Build(Library, Library.FindPED(Name), Library.FindPGD(Name), -1) ?
        Draw.CreateEditedParticles(Data.Source(nullptr)) : nullptr;
}

static void FillPE(ChooseItemVec& items, void* param)
{
    auto& Tool = EditorParticleDocument();
    for (auto E = Tool.Library.FirstPED(); E != Tool.Library.LastPED(); E++)
        items.push_back(SChooseItem(*(*E)->m_Name, "EFFECT"));
}

void FillParticleItems(ListItemsVec& Items)
{
    auto& Tool = EditorParticleDocument();
    for (auto E = Tool.Library.FirstPED(); E != Tool.Library.LastPED(); ++E)
        LHelper().CreateItem(Items, *(*E)->m_Name, 0, 0, nullptr)->SetIcon(1);
    for (auto G = Tool.Library.FirstPGD(); G != Tool.Library.LastPGD(); ++G)
        LHelper().CreateItem(Items, *(*G)->m_Name, 0, 0, nullptr)->SetIcon(2);
}

static void FillParticles(ChooseItemVec& items, void* param)
{
    auto& Tool = EditorParticleDocument();
    for (auto E = Tool.Library.FirstPED(); E != Tool.Library.LastPED(); E++)
        items.push_back(SChooseItem(*(*E)->m_Name, "EFFECT"));
    for (auto G = Tool.Library.FirstPGD(); G != Tool.Library.LastPGD(); G++)
        items.push_back(SChooseItem(*(*G)->m_Name, "GROUP"));
}

#include "ShaderNames.h"

static void FillEShader(ChooseItemVec& Items, void*)
{
    xr_vector<shared_str> Names;
    ReadEditorShaderNames(Names);
    for (const auto& Name : Names)
        Items.push_back(SChooseItem(*Name, ""));
}

static void FillCShader(ChooseItemVec& items, void*)
{
    CSHCompilerTools Tool(1);
    string_path Path;
    if (FS.exist(Path, "$sdk_library$", "shaders_xrlc.xr") && Tool.Load(Path))
        for (const auto& Shader : Tool.Items())
            items.push_back(SChooseItem(Shader.Name, ""));
}

static void (*SoundPreview)(LPCSTR) = nullptr;

static void FillSoundSource(ChooseItemVec& Items, void*)
{
    FS_FileSet List;
    if (FS.file_list(List, "$sdk_sounds$", FS_ListFiles | FS_ClampExt, "*.ogg"))
        for (const auto& File : List)
            Items.push_back(SChooseItem(File.name.c_str(), ""));
}

static void SelectSoundSource(SChooseItem* Item, PropItemVec&)
{
    if (SoundPreview)
        SoundPreview(Item ? *Item->name : nullptr);
}

static void CloseSoundSource()
{
    if (SoundPreview)
        SoundPreview(nullptr);
}

static void FillSoundEnv(ChooseItemVec& items, void*)
{
    xr_vector<shared_str> Names;
    GetSoundEnvironmentNames(Names);
    for (const auto& Name : Names)
        items.push_back(SChooseItem(*Name, ""));
}

static bool TextureInfo(LPCSTR Name, D3DX11_IMAGE_INFO& Info, ImTextureID* Texture)
{
    if (!Name || !Name[0] || strstr(Name, "..") || xr_strlen(Name) >= sizeof(string_path) - 5)
        return false;
    string_path Path;
    strconcat(sizeof(Path), Path, Name, ".dds");
    IReader* File = FS.r_open("$sdk_game_textures$", Path);
    if (!File)
        return false;
    HRESULT Result = D3DX11GetImageInfoFromMemory(File->pointer(), File->length(), nullptr, &Info, nullptr);
    if (Texture && SUCCEEDED(Result))
    {
        if (*Texture)
        {
            (*Texture)->Release();
            *Texture = nullptr;
        }
        D3DX11_IMAGE_LOAD_INFO Load;
        Load.Width = Load.Height = 192;
        Load.MipLevels = 1;
        Load.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        Result = D3DX11CreateShaderResourceViewFromMemory(PreviewDevice, File->pointer(),
            File->length(), &Load, nullptr, Texture, nullptr);
    }
    FS.r_close(File);
    return SUCCEEDED(Result);
}

static void UpdateTextureTHM(LPCSTR Name, ImTextureID& Texture)
{
    D3DX11_IMAGE_INFO Info;
    TextureInfo(Name, Info, &Texture);
}

static void SelectTexture(SChooseItem* Item, PropItemVec& Values)
{
    D3DX11_IMAGE_INFO Info;
    if (!Item || !TextureInfo(*Item->name, Info, nullptr))
        return;
    PHelper().CreateCaption(Values, "Width", shared_str().printf("%u", Info.Width));
    PHelper().CreateCaption(Values, "Height", shared_str().printf("%u", Info.Height));
    PHelper().CreateCaption(Values, "Mip Levels", shared_str().printf("%u", Info.MipLevels));
}

void FillChooseEvents(xrGameMaterialLibraryInterface& Library, ID3D11Device* Device, void (*PreviewSound)(LPCSTR))
{
    Materials = &Library;
    PreviewDevice = Device;
    PreviewStart = GetTickCount64();
    xr_delete(LightAnimations);
    string_path Path;
    if (FS.exist(Path, "$sdk_library$", "lanims.xr"))
    {
        LightAnimations = xr_new<UIEditLightAnim>(32);
        if (!LightAnimations->Load(Path))
            xr_delete(LightAnimations);
    }
    UIChooseForm::AppendEvents(smLAnim, "Select Light Animation", FillLAnim, 0, UpdateLAnim, 0, SChooseEvents::flAnimated);
    auto Image = LoadEditorTexture(Device, "ed\\ed_nodata");
    UIChooseForm::SetNullTexture(Image.Detach());
    SoundPreview = PreviewSound;
    UIChooseForm::AppendEvents(smSoundSource, "Select Sound Source", FillSoundSource, SelectSoundSource, 0, CloseSoundSource, 0);
    UIChooseForm::AppendEvents(smSoundEnv, "Select Sound Environment", FillSoundEnv, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smObject, "Select Library Object", FillObject, SelectObject, UpdateObjectTHM, 0, 0);
    UIChooseForm::AppendEvents(smGroup, "Select Group", FillGroup, SelectGroup, UpdateGroupTHM, 0, 0);
    UIChooseForm::AppendEvents(smEShader, "Select Engine Shader", FillEShader, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smCShader, "Select Compiler Shader", FillCShader, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smPE, "Select Particle Effect", FillPE, 0 /*SelectPE*/, 0, 0, 0);
    UIChooseForm::AppendEvents(smParticles, "Select Particle System", FillParticles, 0 /*SelectPG*/, 0, 0, 0);
    UIChooseForm::AppendEvents(smTexture, "Select Texture", FillTexture, SelectTexture, UpdateTextureTHM, 0, SChooseEvents::flClearTexture);
    UIChooseForm::AppendEvents(smGameMaterial, "Select Game Material", FillGameMaterial, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smGameAnim, "Select Animation", FillGameAnim, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smGameSMotions, "Select Game Object Motions", FillGameObjectMots, 0, 0, 0, 0);
}

void ClearChooseEvents()
{
    CloseSoundSource();
    SoundPreview = nullptr;
    UIChooseForm::ClearEvents();
    Materials = nullptr;
    xr_delete(LightAnimations);
    xr_delete(ParticleDocument);
    PreviewDevice = nullptr;
}
