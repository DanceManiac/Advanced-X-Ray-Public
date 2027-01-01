// Roman-n/HybridXRay e9e52c53, xrECore/Editor/EThumbnailTexture.cpp
#include "EThumbnail.h"
#include "ImageManager.h"
#define STBI_HEADER_FILE_ONLY
#include "../../../xrCore/Spheremap/stb_image.cpp"
#undef STBI_HEADER_FILE_ONLY

static constexpr u16 THM_TEXTURE_VERSION = 0x0012;

EImageThumbnail* CreateThumbnail(LPCSTR src_name, ECustomThumbnail::THMType type, bool bLoad)
{
    switch (type)
    {
        case ECustomThumbnail::ETObject:
            return xr_new<EObjectThumbnail>(src_name, bLoad);
        case ECustomThumbnail::ETTexture:
            return xr_new<ETextureThumbnail>(src_name, bLoad);
        case ECustomThumbnail::ETGroup:
            return xr_new<EGroupThumbnail>(src_name, bLoad);
        default:
            NODEFAULT;
    }
    return 0;
}


ETextureThumbnail::ETextureThumbnail(LPCSTR Name, bool ReadFile)
    : EImageThumbnail(Name, ETTexture), m_bValid(false)
{
    if (!strchr(Name, '\\') && !strchr(Name, '/') && *Name != '$')
    {
        xr_string Relative = Name;
        EFS.AppendFolderToName(Relative, 1, TRUE);
        m_Name = EFS.ChangeFileExt(Relative, ".thm");
    }
    if (ReadFile && !Load())
    {
        ImTextureID Preview = nullptr;
        Upload(nullptr, Preview);
    }
}

ETextureThumbnail::~ETextureThumbnail()
{
    m_Pixels.clear();
}

int ETextureThumbnail::MemoryUsage()
{
    return m_TexParams.MemoryUsage(m_Name.c_str());
}

void ETextureThumbnail::CreateFromData(u32* p, u32 w, u32 h)
{
    EImageThumbnail::CreatePixels(p, w, h);
    m_TexParams.width  = w;
    m_TexParams.height = h;
    m_TexParams.flags.set(STextureParams::flHasAlpha, FALSE);
}

bool ETextureThumbnail::Load(LPCSTR Name, LPCSTR Path)
{
    string_path File;
    auto Relative = EFS.ChangeFileExt(Name ? xr_string(Name) : m_Name, ".thm");
    if (!FS.exist(File, Path ? Path : "$sdk_game_textures$", Relative.c_str()))
        return false;
    IReader* Input = FS.r_open(File);
    if (!Input)
        return false;
    SEditorTextureParams Params;
    const bool Loaded = Input->length() >= 8 && Params.Read(*Input) &&
        Input->find_chunk(THM_CHUNK_VERSION) == sizeof(u16) && Input->r_u16() == THM_TEXTURE_VERSION &&
        Input->find_chunk(THM_CHUNK_TYPE) == sizeof(u32) && Input->r_u32() == ETTexture;
    FS.r_close(Input);
    if (!Loaded)
        return false;
    m_Name = Relative;
    if (Name)
        m_SrcName = Name;
    m_TexParams = Params;
    m_Pixels.clear();
    m_Age = FS.get_file_age(File);
    SetValid();
    return true;
}

void ETextureThumbnail::Save(int age, LPCSTR path)
{
    if (!Valid())
        return;

    CMemoryWriter F;
    F.open_chunk(THM_CHUNK_VERSION);
    F.w_u16(THM_TEXTURE_VERSION);
    F.close_chunk();

    F.open_chunk(THM_CHUNK_TYPE);
    F.w_u32(m_Type);
    F.close_chunk();

    m_TexParams.Save(F);

    string_path fn;
    if (path)
        FS.update_path(fn, path, m_Name.c_str());
    else
        FS.update_path(fn, "$sdk_game_textures$", m_Name.c_str());

    if (F.save_to(fn))
    {
        FS.set_file_age(fn, age ? age : m_Age);
    }
    else
    {
        Log("! Can't save thumbnail:", fn);
    }
}

void ETextureThumbnail::FillProp(PropItemVec& items, PropValue::TOnChange on_type_change)
{
    m_TexParams.FillProp(m_SrcName.c_str(), items, on_type_change);
}

void ETextureThumbnail::FillInfo(PropItemVec& items)
{
    STextureParams& F = m_TexParams;
    PHelper().CreateCaption(items, "Format", get_token_name(tfmt_token, F.fmt));
    PHelper().CreateCaption(items, "Type", get_token_name(ttype_token, F.type));
    PHelper().CreateCaption(items, "Width", shared_str().printf("%d", _Width()));
    PHelper().CreateCaption(items, "Height", shared_str().printf("%d", _Height()));
    PHelper().CreateCaption(items, "Alpha", _Alpha() ? "on" : "off");
}

bool ETextureThumbnail::Upload(ID3D11Device* Device, ImTextureID& Texture)
{
    if (m_Pixels.empty())
    {
        U32Vec Data;
        u32 Width = 0, Height = 0;
        const auto Source = EFS.ChangeFileExt(m_Name, ".tga");
        if (auto Input = FS.r_open("$sdk_textures$", Source.c_str()))
        {
            int W = 0, H = 0, Channels = 0;
            auto Bytes = stbi_load_from_memory(static_cast<const stbi_uc*>(Input->pointer()),
                Input->length(), &W, &H, &Channels, 4);
            FS.r_close(Input);
            if (!Bytes || W <= 0 || H <= 0)
            {
                stbi_image_free(Bytes);
                return false;
            }
            Width = W;
            Height = H;
            Data.resize(size_t(W) * H);
            for (size_t Index = 0; Index < Data.size(); ++Index)
            {
                auto Pixel = Bytes + Index * 4;
                Data[Index] = color_rgba(Pixel[0], Pixel[1], Pixel[2], Pixel[3]);
            }
            stbi_image_free(Bytes);
        }
        else
        {
            CImageManager Images(Device);
            if (!Images.LoadTextureData(m_Name.c_str(), Data, Width, Height))
                return false;
        }
        if (!Valid())
        {
            CreateFromData(Data.data(), Width, Height);
            for (auto Pixel : Data)
                if (color_get_A(Pixel) != 255)
                {
                    m_TexParams.flags.set(STextureParams::flHasAlpha, TRUE);
                    break;
                }
            SetValid();
        }
        else
            CreatePixels(Data.data(), Width, Height);
        VFlip();
    }
    return Device && inherited::Upload(Device, Texture);
}

void ETextureThumbnail::Update(ImTextureID& Texture)
{
    if (!Upload(xrUIManager::GetDevice(), Texture))
        Msg("! Can't make preview for texture '%s'", m_Name.c_str());
}

BOOL ETextureThumbnail::similar(ETextureThumbnail* thm1, xr_vector<xr_string>& sel_params)
{
    BOOL res = m_TexParams.similar(thm1->m_TexParams, sel_params);
    return res;
}

LPCSTR ETextureThumbnail::FormatString()
{
    return m_TexParams.FormatString();
}
