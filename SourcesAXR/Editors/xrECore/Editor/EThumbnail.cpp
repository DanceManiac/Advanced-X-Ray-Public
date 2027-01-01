#include "EThumbnail.h"
#define ENGINE_API
#include "../../../xrEngine/xrImage_Resampler.h"
#undef ENGINE_API
//------------------------------------------------------------------------------
// Custom Thumbnail
//------------------------------------------------------------------------------
ECustomThumbnail::ECustomThumbnail(LPCSTR src_name, THMType type)
{
    m_Type    = type;
    m_SrcName = src_name;
    m_Name    = EFS.ChangeFileExt(xr_string(src_name), ".thm");
    m_Age     = 0;
}
//------------------------------------------------------------------------------

ECustomThumbnail::~ECustomThumbnail() {}
/*
void DrawThumbnail(TCanvas* pCanvas, TRect& r, U32Vec& data, bool bDrawWithAlpha, int _w = THUMB_WIDTH, int _h =
THUMB_HEIGHT)
{
    pCanvas->CopyMode		= cmSrcCopy;
    Graphics::TBitmap *pBitmap = xr_new<Graphics::TBitmap>();

    pBitmap->PixelFormat 	= pf32bit;
    pBitmap->Height		 	= _h;
    pBitmap->Width		 	= _w;

    if (bDrawWithAlpha){
        Fcolor back;
        back.set		(bgr2rgb(pCanvas->Brush->Color));  back.mul_rgb(255.f);
        for (int y = 0; y < pBitmap->Height; y++)
        {
            u32* ptr 		= (u32*)pBitmap->ScanLine[y];
            for (int x = 0; x < pBitmap->Width; x++){
                u32 src 	= data[(_h-1-y)*_w+x];
                float a		= float(color_get_A(src))/255.f;
                float inv_a	= 1.f-a;;
                u32 r		= iFloor(float(color_get_R(src))*a+back.r*inv_a);
                u32 g		= iFloor(float(color_get_G(src))*a+back.g*inv_a);
                u32 b		= iFloor(float(color_get_B(src))*a+back.b*inv_a);
                ptr[x] 		= color_rgba(r,g,b,0);
            }
        }
    }else{
        for (int y = 0; y < pBitmap->Height; y++)
        {
            u32* ptr 		= (u32*)pBitmap->ScanLine[y];
            Memory.mem_copy	(ptr,&data[(_h-1-y)*_w],_w*4);
        }
    }
    pCanvas->StretchDraw(r,pBitmap);
    xr_delete(pBitmap);
}
*/
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Image Thumbnail
//------------------------------------------------------------------------------
EImageThumbnail::~EImageThumbnail()
{
    m_Pixels.clear();
}

void EImageThumbnail::VFlip()
{
    R_ASSERT(!m_Pixels.empty());
    u32 line[THUMB_WIDTH];
    u32 sz_ln = sizeof(u32) * THUMB_WIDTH;
    u32 y2    = THUMB_HEIGHT - 1;
    for (int y = 0; y < THUMB_HEIGHT / 2; y++, y2--)
    {
        CopyMemory(line, m_Pixels.data() + y2 * THUMB_WIDTH, sz_ln);
        CopyMemory(m_Pixels.data() + y2 * THUMB_WIDTH, m_Pixels.data() + y * THUMB_WIDTH, sz_ln);
        CopyMemory(m_Pixels.data() + y * THUMB_WIDTH, line, sz_ln);
    }
}

void EImageThumbnail::CreatePixels(u32* p, u32 w, u32 h)
{
    //	imf_filter	imf_box  imf_triangle  imf_bell  imf_b_spline  imf_lanczos3  imf_mitchell
    R_ASSERT(p && (w > 0) && (h > 0));
    m_Pixels.resize(THUMB_SIZE);
    imf_Process(m_Pixels.data(), THUMB_WIDTH, THUMB_HEIGHT, p, w, h, imf_box);
}
void EImageThumbnail::Update(ImTextureID& Texture)
{
    if (!Upload(xrUIManager::GetDevice(), Texture))
        Msg("! Thumbnail: DX11 upload failed for %s", SrcName());
}

bool EImageThumbnail::Upload(ID3D11Device* Device, ImTextureID& Texture)
{
    // The .thm scanlines are bottom-up X8R8G8B8. Keep the source intact for Save().
    if (Texture)
    {
        Texture->Release();
        Texture = nullptr;
    }
    if (m_Pixels.empty())
        return true;
    if (!Device || m_Pixels.size() != THUMB_SIZE)
        return false;

    U32Vec PixelsTopDown(THUMB_SIZE);
    for (u32 Row = 0; Row < THUMB_HEIGHT; ++Row)
        CopyMemory(PixelsTopDown.data() + Row * THUMB_WIDTH,
            Pixels() + (THUMB_HEIGHT - 1 - Row) * THUMB_WIDTH, THUMB_WIDTH * sizeof(u32));

    D3D11_TEXTURE2D_DESC Desc = {};
    Desc.Width = THUMB_WIDTH;
    Desc.Height = THUMB_HEIGHT;
    Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
    Desc.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
    Desc.Usage = D3D11_USAGE_IMMUTABLE;
    Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA Initial = { PixelsTopDown.data(), THUMB_WIDTH * sizeof(u32), 0 };
    ID3D11Texture2D* Image = nullptr;
    if (FAILED(Device->CreateTexture2D(&Desc, &Initial, &Image)))
        return false;
    const HRESULT Result = Device->CreateShaderResourceView(Image, nullptr, &Texture);
    Image->Release();
    return SUCCEEDED(Result);
}
