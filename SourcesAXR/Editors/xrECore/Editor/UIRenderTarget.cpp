#include "ui_main.h"

CUI_Camera::CUI_Camera()
{
    m_Style = csPlaneMove;

    m_Znear = 0.2f;
    m_Zfar  = 1500.f;
    m_HPB.set(0, 0, 0);
    m_Position.set(0, 0, 0);
    m_Target.set(0, 0, 0);
    m_CamMat.identity();

    m_FlySpeed    = 5.f;
    m_FlyAltitude = 1.8f;

    m_bMoving     = false;
}

CUI_Camera::~CUI_Camera() {}

void CUI_Camera::MouseRayFromPoint(Fvector& start, Fvector& direction, const Ivector2& point, const _vector2<u32>& Size) const
{
    int halfwidth  = Size.x * 0.5f;
    int halfheight = Size.y * 0.5f;

    if (!halfwidth || !halfheight)
        return;

    Ivector2 point2;
    point2.set(point.x - halfwidth, halfheight - point.y);

    start.set(m_Position);

    float size_y = m_Znear * tan(deg2rad(m_FOV) * 0.5f);
    float size_x = size_y / (float(Size.y) / Size.x);

    float r_pt   = float(point2.x) * size_x / (float)halfwidth;
    float u_pt   = float(point2.y) * size_y / (float)halfheight;

    direction.mul(m_CamMat.k, m_Znear);
    direction.mad(direction, m_CamMat.j, u_pt);
    direction.mad(direction, m_CamMat.i, r_pt);
    direction.normalize();
}

Ivector2 TUI::RenderTargets::MousePosition(const ImVec2& Offset, const ImVec2& CanvasSize) const
{
    Ivector2 Point;
    if (CanvasSize.x <= 0.f || CanvasSize.y <= 0.f)
        return Point.set(0, 0);
    return Point.set(Offset.x * RenderSize.x / CanvasSize.x, Offset.y * RenderSize.y / CanvasSize.y);
}

void TUI::RenderTargets::ReleaseRenderTarget()
{
    RTView.Reset();
    RT.Reset();
    ZB.Reset();
    RenderSize.set(0, 0);
}

bool TUI::RenderTargets::ResizeRenderTarget(ID3D11Device* Device, const _vector2<u32>& RTSize, float ScreenQuality)
{
    if (!Device || !RTSize.x || !RTSize.y || !_valid(ScreenQuality))
        return false;

    const float W = RTSize.x * ScreenQuality;
    const float H = RTSize.y * ScreenQuality;
    if (W < 1.f || H < 1.f || W > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || H > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return false;
    const UINT Width = static_cast<UINT>(W);
    const UINT Height = static_cast<UINT>(H);
    if (RTView && RenderSize.x == Width && RenderSize.y == Height)
    {
        Microsoft::WRL::ComPtr<ID3D11Device> Owner;
        RTView->GetDevice(&Owner);
        if (Owner.Get() == Device)
            return true;
    }

    // Swap only when color, depth and the ImGui view are all ready.
    using Microsoft::WRL::ComPtr;
    ComPtr<ID3D11Texture2D> Color, Depth;
    ComPtr<ID3D11RenderTargetView> Target;
    ComPtr<ID3D11DepthStencilView> DepthView;
    ComPtr<ID3D11ShaderResourceView> Image;
    D3D11_TEXTURE2D_DESC Desc = {};
    Desc.Width = Width;
    Desc.Height = Height;
    Desc.ArraySize = Desc.MipLevels = Desc.SampleDesc.Count = 1;
    // R4 stores HDR data in alpha, while ImGui interprets it as opacity.
    // The docked 3D canvas is opaque even when the sky writes zero alpha.
    Desc.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
    Desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Color)) ||
        FAILED(Device->CreateRenderTargetView(Color.Get(), nullptr, &Target)) ||
        FAILED(Device->CreateShaderResourceView(Color.Get(), nullptr, &Image)))
        return false;

    Desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    Desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Depth)) ||
        FAILED(Device->CreateDepthStencilView(Depth.Get(), nullptr, &DepthView)))
        return false;

    RT = std::move(Target);
    ZB = std::move(DepthView);
    RTView = std::move(Image);
    RenderSize.set(int(Width), int(Height));
    return true;
}

bool TUI::RenderTargets::ReadPixels(xr_vector<u32>& Pixels, u32& Width, u32& Height) const
{
    using Microsoft::WRL::ComPtr;
    if (!RT)
        return false;
    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    ComPtr<ID3D11Resource> Image;
    ComPtr<ID3D11Texture2D> Color, Staging;
    RT->GetDevice(&Device);
    RT->GetResource(&Image);
    if (FAILED(Image.As(&Color)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Color->GetDesc(&Desc);
    if (Desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM || Desc.SampleDesc.Count != 1)
        return false;
    Desc.Usage = D3D11_USAGE_STAGING;
    Desc.BindFlags = Desc.MiscFlags = 0;
    Desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Staging)))
        return false;
    Device->GetImmediateContext(&Context);
    Context->CopyResource(Staging.Get(), Color.Get());
    Pixels.resize(size_t(Desc.Width) * Desc.Height);
    D3D11_MAPPED_SUBRESOURCE Data;
    if (FAILED(Context->Map(Staging.Get(), 0, D3D11_MAP_READ, 0, &Data)))
        return false;
    Width = Desc.Width;
    Height = Desc.Height;
    // The thumbnail library stores X8R8G8B8 with the bottom row first.
    for (u32 Y = 0; Y < Height; ++Y)
    {
        const auto Row = static_cast<const u8*>(Data.pData) + size_t(Y) * Data.RowPitch;
        auto Output = Pixels.data() + size_t(Height - 1 - Y) * Width;
        for (u32 X = 0; X < Width; ++X)
            Output[X] = color_rgba(Row[X * 4 + 2], Row[X * 4 + 1], Row[X * 4], 255);
    }
    Context->Unmap(Staging.Get(), 0);
    return true;
}
