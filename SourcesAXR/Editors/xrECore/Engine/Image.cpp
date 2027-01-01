// Roman-n/HybridXRay e9e52c53, xrECore/Engine/Image.cpp
#include "../../../xrCore/xrCore.h"
#include "Image.h"
#include "../../../Layers/xrRender/tga.h"
#define STBI_HEADER_FILE_ONLY
#include "../../../xrCore/Spheremap/stb_image.cpp"

void CEditorImage::Create(u32 w, u32 h, u32* data)
{
    Create(w, h);
    CopyMemory(pData, data, w * h * sizeof(u32));
}

void CEditorImage::Create(u32 w, u32 h)
{
    xr_free(pData);
    dwWidth  = w;
    dwHeight = h;
    pData    = (u32*)(xr_malloc(w * h * sizeof(u32)));
}

bool CEditorImage::SaveTGA(LPCSTR name, BOOL b24)
{
    // Save
    TGAdesc tga;
    tga.data       = pData;
    tga.format     = b24 ? IMG_24B : IMG_32B;
    tga.height     = dwHeight;
    tga.width      = dwWidth;
    tga.scanlenght = dwWidth * 4;

    IWriter* F     = FS.w_open(name);
    if (F)
    {
        tga.maketga(*F);
        FS.w_close(F);
        return true;
    }
    else
    {
        Log("! Can't save tga:", name);
        return false;
    }
}

void CEditorImage::Vflip()
{
    R_ASSERT(pData);
    for (u32 y = 0; y < dwHeight / 2; y++)
    {
        u32 y2 = dwHeight - y - 1;
        for (u32 x = 0; x < dwWidth; x++)
        {
            u32 t = GetPixel(x, y);
            PutPixel(x, y, GetPixel(x, y2));
            PutPixel(x, y2, t);
        }
    }
}
void CEditorImage::Hflip()
{
    R_ASSERT(pData);
    for (u32 y = 0; y < dwHeight; y++)
    {
        for (u32 x = 0; x < dwWidth / 2; x++)
        {
            u32 x2 = dwWidth - x - 1;
            u32 t  = GetPixel(x, y);
            PutPixel(x, y, GetPixel(x2, y));
            PutPixel(x2, y, t);
        }
    }
}

IC BYTE ClampColor(float a)
{
    int c = iFloor(a);
    if (c < 0)
        c = 0;
    else if (c > 255)
        c = 255;
    return BYTE(c);
}

void CEditorImage::Contrast(float _fc)
{
    R_ASSERT(pData);

    // Apply contrast correction
    char* ptr = (char*)pData;
    float fc  = _fc * 2.f;
    for (u32 i = 0; i < dwHeight; i++)
    {
        for (u32 j = 0; j < dwWidth; j++)
        {
            BYTE* p = (BYTE*)&(ptr[i * dwWidth * 4 + j * 4]);
            p[0]    = ClampColor(128.f + fc * (float(p[0]) - 128.f));   // red
            p[1]    = ClampColor(128.f + fc * (float(p[1]) - 128.f));   // green
            p[2]    = ClampColor(128.f + fc * (float(p[2]) - 128.f));   // blue
        }
    }
}
void CEditorImage::Grayscale()
{
    R_ASSERT(pData);

    char* ptr = (char*)pData;
    for (u32 i = 0; i < dwHeight; i++)
    {
        for (u32 j = 0; j < dwWidth; j++)
        {
            BYTE* p    = (BYTE*)&(ptr[i * dwWidth * 4 + j * 4]);
            // Approximate values for each component's contribution to luminance.
            // Based upon the NTSC standard described in ITU-R Recommendation BT.709.
            float grey = float(p[0]) * 0.2125f + float(p[1]) * 0.7154f + float(p[2]) * 0.0721f;
            p[0] = p[1] = p[2] = ClampColor(grey);
        }
    }
}

//////////////////////////////////////////////////////////////////////

void CEditorImage::Load(LPCSTR name)
{
    if (!LoadTGA(name))
        Msg("! Can't load image: %s", name);
}

bool CEditorImage::LoadTGA(LPCSTR name, bool External)
{
    int W, H, Channels;
    stbi_uc* Bytes = nullptr;
    if (External)
        Bytes = stbi_load(name, &W, &H, &Channels, 4);
    else
    {
        IReader* Input = FS.r_open(name);
        if (!Input)
            return false;
        Bytes = stbi_load_from_memory(static_cast<const stbi_uc*>(Input->pointer()),
            Input->length(), &W, &H, &Channels, 4);
        FS.r_close(Input);
    }
    if (!Bytes || W <= 0 || H <= 0 || size_t(W) * H > UINT_MAX / sizeof(u32))
    {
        stbi_image_free(Bytes);
        return false;
    }
    Create(W, H);
    bAlpha = Channels == 2 || Channels == 4;
    for (size_t Index = 0; Index < size_t(W) * H; ++Index)
    {
        auto Pixel = Bytes + Index * 4;
        pData[Index] = color_rgba(Pixel[0], Pixel[1], Pixel[2], Pixel[3]);
    }
    stbi_image_free(Bytes);
    return true;
}
