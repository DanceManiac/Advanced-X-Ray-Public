// Roman-n/HybridXRay e9e52c53, ImageManagerDO.cpp
#include "ImageManager.h"
#include "../../Public/SDKTexture.h"

CImageManager ImageLib;

bool CImageManager::LoadTextureData(LPCSTR Name, U32Vec& Pixels, u32& Width, u32& Height, int* Age)
{
    Width = Height = 0;
    Pixels.clear();
    auto Device = GetDevice();
    if (!Device || !Name || !*Name)
        return false;
    const xr_string File = EFS.ChangeFileExt(Name, ".dds");
    IReader* Reader = nullptr;
    string_path Path;
    for (LPCSTR Root : {"$sdk_textures$", "$sdk_game_textures$", "$game_textures$"})
    {
        if (!FS.path_exist(Root))
            continue;
        FS.update_path(Path, Root, File.c_str());
        Reader = FS.r_open(Path);
        if (Reader)
            break;
    }
    if (!Reader)
        return false;

    const bool Loaded = ReadSDKTexture(Device, *Reader, Pixels, Width, Height);
    FS.r_close(Reader);
    if (!Loaded)
        return false;
    if (Age)
    {
        *Age = FS.get_file_age(Path);
    }
    return true;
}

// Keep HybridXRay's atlas layout. Use AXR's existing DX11 texture codec for BC3 and mipmaps.
bool CImageManager::WriteAtlas(LPCSTR Filename, const U32Vec& Pixels, u32 Width, u32 Height, STextureParams::ETFormat Format)
{
    return WriteTexture(Filename, Pixels, Width, Height, Format, false, true);
}

bool CImageManager::WriteTexture(LPCSTR Filename, const U32Vec& Pixels, u32 Width, u32 Height,
    STextureParams::ETFormat Format, bool Cube, bool Mips)
{
    auto Device = GetDevice();
    if (!Device || !Width || !Height || size_t(Width) * Height != Pixels.size() ||
        (Cube && Width != Height * 6))
        return false;
    DXGI_FORMAT Target;
    switch (u32(Format))
    {
    case STextureParams::tfDXT1:
    case STextureParams::tfADXT1: Target = DXGI_FORMAT_BC1_UNORM; break;
    case STextureParams::tfDXT3: Target = DXGI_FORMAT_BC2_UNORM; break;
    case STextureParams::tfDXT5: Target = DXGI_FORMAT_BC3_UNORM; break;
    case STextureParams::tf4444: Target = DXGI_FORMAT_B4G4R4A4_UNORM; break;
    case STextureParams::tf1555: Target = DXGI_FORMAT_B5G5R5A1_UNORM; break;
    case STextureParams::tf565: Target = DXGI_FORMAT_B5G6R5_UNORM; break;
    case STextureParams::tfRGB: Target = DXGI_FORMAT_B8G8R8X8_UNORM; break;
    case STextureParams::tfRGBA: Target = DXGI_FORMAT_B8G8R8A8_UNORM; break;
    case STextureParams::tfA8: Target = DXGI_FORMAT_A8_UNORM; break;
    case STextureParams::tfL8: Target = DXGI_FORMAT_R8_UNORM; break;
    case STextureParams::tfA8L8: Target = DXGI_FORMAT_R8G8_UNORM; break;
    case SEditorTextureParams::tfBC4: Target = DXGI_FORMAT_BC4_UNORM; break;
    case SEditorTextureParams::tfBC5: Target = DXGI_FORMAT_BC5_UNORM; break;
    case SEditorTextureParams::tfBC6: Target = DXGI_FORMAT_BC6H_UF16; break;
    case SEditorTextureParams::tfBC7: Target = DXGI_FORMAT_BC7_UNORM; break;
    default: return false;
    }
    return WriteSDKTexture(Device, Filename, Pixels.data(), Width, Height, Target, Cube, Mips);
}

IC void blit(u32* dest, u32 ds_x, u32 ds_y, u32* src, u32 ss_x, u32 ss_y, u32 px, u32 py)
{
    R_ASSERT(ds_x >= (ss_x + px));
    R_ASSERT(ds_y >= (ss_y + py));
    for (u32 y = 0; y < ss_y; y++)
        for (u32 x = 0; x < ss_x; x++)
        {
            u32 dx               = px + x;
            u32 dy               = py + y;
            dest[dy * ds_x + dx] = src[y * ss_x + x];
        }
}

IC void blit_r(u32* dest, u32 ds_x, u32 ds_y, u32* src, u32 ss_x, u32 ss_y, u32 px, u32 py)
{
    R_ASSERT(ds_x >= (ss_y + px));
    R_ASSERT(ds_y >= (ss_x + py));
    for (u32 y = 0; y < ss_y; y++)
        for (u32 x = 0; x < ss_x; x++)
        {
            u32 dx               = px + y;
            u32 dy               = py + x;
            dest[dy * ds_x + dx] = src[y * ss_x + x];
        }
}
// Rendering of rect
IC void _rect_register(U8Vec& mask, int dest_width, int dest_height, Irect& R)
{
    u32 s_x = R.width() + 1;
    u32 s_y = R.height() + 1;

    // Normal (and fastest way)
    for (u32 y = 0; y < s_y; y++)
    {
        u8* P = mask.data() + (y + R.lt.y) * dest_width + R.lt.x;   // destination scan-line
        for (u32 x = 0; x < s_x; x++, P++)
            *P = 0xff;
    }
}

// Test of per-pixel intersection (surface test)
IC bool _rect_test(U8Vec& mask, int dest_width, int dest_height, Irect& R)
{
    u32 s_x = R.width() + 1;
    u32 s_y = R.height() + 1;

    if (R.rb.x >= dest_width)
        return false;
    if (R.rb.y >= dest_height)
        return false;
    // Normal (and fastest way)
    for (u32 y = 0; y < s_y; y++)
    {
        u8* P = mask.data() + (y + R.lt.y) * dest_width + R.lt.x;   // destination scan-line
        for (u32 x = 0; x < s_x; x++, P++)
            if (*P)
                return false;
    }
    // It's OK to place it
    return true;
}

// Check for intersection
IC bool _rect_place(U8Vec& mask, int dest_width, int dest_height, Irect& r, BOOL& bRotated)
{
    Irect R;

    // Normal
    if ((r.rb.x < dest_width) && (r.rb.y < dest_height))
    {
        u32 x_max = dest_width - r.rb.x;
        u32 y_max = dest_height - r.rb.y;
        bRotated  = FALSE;
        for (u32 _Y = 0; _Y < y_max; _Y++)
        {
            for (u32 _X = 0; _X < x_max; _X++)
            {
                if (mask[_Y * dest_width + _X])
                    continue;
                R.set(_X, _Y, _X + r.rb.x, _Y + r.rb.y);
                if (_rect_test(mask, dest_width, dest_height, R))
                {
                    _rect_register(mask, dest_width, dest_height, R);
                    r.set(R);
                    return true;
                }
            }
        }
    }

    // Rotated
    if ((r.rb.y < dest_width) && (r.rb.x < dest_height))
    {
        u32 x_max = dest_width - r.rb.y;
        u32 y_max = dest_height - r.rb.x;
        bRotated  = TRUE;
        for (u32 _Y = 0; _Y < y_max; _Y++)
        {
            for (u32 _X = 0; _X < x_max; _X++)
            {
                if (mask[_Y * dest_width + _X])
                    continue;
                R.set(_X, _Y, _X + r.rb.y, _Y + r.rb.x);
                if (_rect_test(mask, dest_width, dest_height, R))
                {
                    _rect_register(mask, dest_width, dest_height, R);
                    r.set(R);
                    return true;
                }
            }
        }
    }

    return false;
};

bool item_area_sort_pred(const SSimpleImage& item0, const SSimpleImage& item1)
{
    return ((item0.Area() > item1.Area()) || (item0.LongestEdge() > item1.LongestEdge()));
}

int         CImageManager::CreateMergedTexture(u32 layer_cnt, SSimpleImageVec& src_images, SSimpleImage& dst_image, int dest_width, int dest_height, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& dest_remap)
{
    if (src_images.empty())
        return -1;

    dest_offset.clear();
    dest_scale.clear();
    dest_rotate.clear();
    dest_remap.resize(src_images.size());

    SSimpleImage::DATAVec dest_layers(layer_cnt);
    for (SSimpleImage::DATAIt layer_it = dest_layers.begin(); layer_it != dest_layers.end(); layer_it++)
        layer_it->resize(dest_width * dest_height, 0);
    U8Vec dest_mask(dest_width * dest_height, 0);

    int   max_area  = dest_width * dest_height;
    int   calc_area = 0;

    for (SSimpleImageVecIt s_it = src_images.begin(); s_it != src_images.end(); s_it++)
    {
        s_it->tag = s_it - src_images.begin();
        calc_area += (s_it->w * s_it->h);
        if (calc_area > max_area)
            return 0;
    }

    std::sort(src_images.begin(), src_images.end(), item_area_sort_pred);

    for (auto s_it = src_images.begin(); s_it != src_images.end(); s_it++)
        dest_remap[s_it->tag] = s_it - src_images.begin();

    for (auto s_it = src_images.begin(); s_it != src_images.end(); s_it++)
    {
        Irect R;
        R.set(0, 0, s_it->w - 1, s_it->h - 1);
        BOOL bRotated;
        if (!_rect_place(dest_mask, dest_width, dest_height, R, bRotated))
            return 0;
        Fvector2 offs, scale;
        offs.x  = float(R.lt.x) / float(dest_width);
        offs.y  = float(R.lt.y) / float(dest_height);
        scale.x = float(R.width() + 1) / float(dest_width);
        scale.y = float(R.height() + 1) / float(dest_height);
        dest_offset.push_back(offs);
        dest_scale.push_back(scale);
        dest_rotate.push_back(bRotated);
        // Perform BLIT
        VERIFY(s_it->layers.size() == layer_cnt);
        for (u32 k = 0; k < layer_cnt; k++)
        {
            if (!bRotated)
                blit(dest_layers[k].data(), dest_width, dest_height, s_it->layers[k].data(), s_it->w, s_it->h, R.lt.x, R.lt.y);
            else
                blit_r(dest_layers[k].data(), dest_width, dest_height, s_it->layers[k].data(), s_it->w, s_it->h, R.lt.x, R.lt.y);
        }
    }

    dst_image.w      = dest_width;
    dst_image.h      = dest_height;
    dst_image.a      = TRUE;
    dst_image.layers = dest_layers;

    return 1;
}

int CImageManager::CreateMergedTexture(u32 layer_cnt, SSimpleImageVec& src_images, SSimpleImage& dst_image, int dest_width_min, int dest_width_max, int dest_height_min, int dest_height_max, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& dest_remap)
{
    int res = 0;
    int w   = dest_width_min;
    int h   = dest_height_min;
    do
    {
        res = CreateMergedTexture(layer_cnt, src_images, dst_image, w, h, dest_offset, dest_scale, dest_rotate, dest_remap);
        if (0 == res)
        {
            if ((w <= h) && (w < dest_width_max))
                w *= 2;
            else if ((h < w) && (h < dest_height_max))
                h *= 2;
            else
                break;
        }
    }
    while ((0 == res) && (w <= dest_width_max) && (h <= dest_height_max));
    return res;
}

int CImageManager::CreateMergedTexture(const RStringVec& _names, LPCSTR dest_name, STextureParams::ETFormat fmt, int dest_width, int dest_height, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& dest_remap)
{
    if (_names.empty())
        return -1;

    dest_offset.clear();
    dest_scale.clear();
    dest_rotate.clear();

    RStringVec src_names = _names;
    dest_remap.resize(src_names.size());
    std::sort(src_names.begin(), src_names.end());
    src_names.erase(std::unique(src_names.begin(), src_names.end()), src_names.end());

    U32Vec            dest_pixels(dest_width * dest_height, 0);
    U8Vec             dest_mask(dest_width * dest_height, 0);

    int               max_area  = dest_width * dest_height;
    int               calc_area = 0;

    SSimpleImageVec   src_items(src_names.size());
    SSimpleImageVecIt s_it = src_items.begin();
    for (RStringVecIt n_it = src_names.begin(); n_it != src_names.end(); n_it++, s_it++)
    {
        s_it->layers.resize(1);
        if (!LoadTextureData(**n_it, s_it->layers.back(), s_it->w, s_it->h))
        {
            Msg("Can't load texture '%s'. Check file existence.", **n_it);
            return -1;
        }
        calc_area += (s_it->w * s_it->h);
        if (calc_area > max_area)
            return 0;
        s_it->name = *n_it;
    }

    std::sort(src_items.begin(), src_items.end(), item_area_sort_pred);

    for (u32 k = 0; k < _names.size(); k++)
    {
        shared_str nm = _names[k];
        s_it          = std::find(src_items.begin(), src_items.end(), nm);
        VERIFY(s_it != src_items.end());
        dest_remap[k] = s_it - src_items.begin();
    }

    for (s_it = src_items.begin(); s_it != src_items.end(); s_it++)
    {
        Irect R;
        R.set(0, 0, s_it->w - 1, s_it->h - 1);
        BOOL bRotated;
        if (!_rect_place(dest_mask, dest_width, dest_height, R, bRotated))
            return 0;
        Fvector2 offs, scale;
        offs.x  = float(R.lt.x) / float(dest_width);
        offs.y  = float(R.lt.y) / float(dest_height);
        scale.x = float(R.width() + 1) / float(dest_width);
        scale.y = float(R.height() + 1) / float(dest_height);
        dest_offset.push_back(offs);
        dest_scale.push_back(scale);
        dest_rotate.push_back(bRotated);
        // Perform BLIT
        if (!bRotated)
            blit(dest_pixels.data(), dest_width, dest_height, s_it->layers.back().data(), s_it->w, s_it->h, R.lt.x, R.lt.y);
        else
            blit_r(dest_pixels.data(), dest_width, dest_height, s_it->layers.back().data(), s_it->w, s_it->h, R.lt.x, R.lt.y);
    }

    // all right. make texture.
    const xr_string fn = EFS.ChangeFileExt(dest_name, ".dds");
    return fmt == STextureParams::tfDXT5 && WriteAtlas(fn.c_str(), dest_pixels, dest_width, dest_height, fmt) ? 1 : -1;
}

int CImageManager::CreateMergedTexture(const RStringVec& src_names, LPCSTR dest_name, STextureParams::ETFormat fmt, int dest_width_min, int dest_width_max, int dest_height_min, int dest_height_max, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& remap)
{
    int res = 0;
    int w   = dest_width_min;
    int h   = dest_height_min;
    do
    {
        res = CreateMergedTexture(src_names, dest_name, fmt, w, h, dest_offset, dest_scale, dest_rotate, remap);
        if (0 == res)
        {
            if ((w <= h) && (w < dest_width_max))
                w *= 2;
            else if ((h < w) && (h < dest_height_max))
                h *= 2;
            else
                break;
        }
    }
    while ((0 == res) && (w <= dest_width_max) && (h <= dest_height_max));
    return res;
}

void CImageManager::MergedTextureRemapUV(float& dest_u, float& dest_v, float src_u, float src_v, const Fvector2& offs, const Fvector2& scale, bool bRotate)
{
    if (bRotate)
    {
        dest_u = scale.x * src_v + offs.x;
        dest_v = scale.y * src_u + offs.y;
    }
    else
    {
        dest_u = scale.x * src_u + offs.x;
        dest_v = scale.y * src_v + offs.y;
    }
}
