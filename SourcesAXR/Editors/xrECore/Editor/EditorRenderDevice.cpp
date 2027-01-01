#include "EditorRenderDevice.h"
#include <d3dcompiler.h>
#include <d3dx11tex.h>

void SEditorLighting::PrepareModel()
{
    Ambient.set(0.f, 0.f, 0.f, 1.f);
    Fvector Direction;
    Direction.set(1.f, -1.f, 1.f).normalize();
    SunDirection.set(Direction.x, Direction.y, Direction.z, 0.f);
    SunColor.set(1.f, 1.f, 1.f, 1.f);
    Local.clear();
    AddDirectional(-1.f, -1.f, -1.f, 0.2f, 0.2f, 0.2f);
    AddDirectional(1.f, -1.f, -1.f, 0.2f, 0.2f, 0.2f);
    AddDirectional(-1.f, -1.f, 1.f, 0.2f, 0.2f, 0.2f);
    AddDirectional(0.f, 1.f, 0.f, 1.f, 0.4f, 0.3f);
    AddDirectional(-1.f, -1.f, -1.f, 0.3f, 1.f, 0.4f);
}

// AXR r3/editor_ai_node.vs and .ps with the editor camera and light controls,
// native vertex colors and a separate untextured edit mode.
static const char EditorShader[] = R"(
struct EditorLight
{
    float4 PositionRange, DirectionCone, Diffuse, Attenuation;
};
cbuffer Camera : register(b0)
{
    row_major float4x4 m_WVP, m_World, m_InverseWorld;
    float4 Ambient, SunDirection, SunColor;
    EditorLight Lights[8];
    float4 FogColor, FogParams;
};
Texture2D s_base : register(t0);
SamplerState smp_base : register(s0);
struct v2p_TL
{
    float4 HPos : SV_Position;
    float2 Tex0 : TEXCOORD0;
    float4 Color : COLOR0;
    float3 World : TEXCOORD1;
    float3 Normal : TEXCOORD2;
    float EyeDepth : TEXCOORD3;
};
v2p_TL Vertex(float3 P : POSITION, float2 UV : TEXCOORD0, float4 Color : COLOR0, float3 Normal : NORMAL)
{
    v2p_TL O;
    O.HPos = mul(float4(P, 1), m_WVP);
    O.EyeDepth = O.HPos.w;
    O.Tex0 = UV;
    O.Color = Color.bgra;
    O.World = mul(float4(P, 1), m_World).xyz;
    O.Normal = mul((float3x3)m_InverseWorld, Normal);
    return O;
}
float3 Lighting(v2p_TL I)
{
    float3 N = I.Normal * rsqrt(max(1e-10, dot(I.Normal, I.Normal)));
    if (FogParams.z > 0)
    {
        float3 Face = cross(ddx(I.World), ddy(I.World));
        if (dot(Face, Face) > 1e-12)
            N = normalize(Face) * (dot(Face, N) < 0 ? -1.f : 1.f);
    }
    float3 Result = Ambient.rgb + SunColor.rgb * saturate(-dot(N, SunDirection.xyz));
    [loop] for (int Index = 0; Index < (int)SunDirection.w; ++Index)
    {
        EditorLight L = Lights[Index];
        if (L.PositionRange.w == -1.f)
        {
            Result += L.Diffuse.rgb * saturate(-dot(N, L.DirectionCone.xyz));
            continue;
        }
        float3 Delta = L.PositionRange.xyz - I.World;
        float R = length(Delta);
        float Limit = L.PositionRange.w;
        if (R >= Limit)
            continue;
        float3 D = Delta / max(R, 1e-5);
        float3 K = L.Attenuation.xyz;
        float Gain = rcp(max(1e-5, dot(K, float3(1, R, R*R))));
        float Edge = rcp(max(1e-5, dot(K, float3(1, Limit, Limit*Limit))));
        float Cone = L.DirectionCone.w < -1 ? 1 : smoothstep(L.DirectionCone.w,
            max(L.DirectionCone.w + 1e-5, lerp(L.DirectionCone.w, 1.0, 0.1)), -dot(D, L.DirectionCone.xyz));
        Result += L.Diffuse.rgb * max(0, Gain - Edge * R / Limit) * saturate(dot(N, D)) * Cone;
    }
    return Result;
}
float3 ApplyFog(v2p_TL I, float3 Color)
{
    float Depth = I.EyeDepth;
    return lerp(Color, FogColor.rgb, saturate((Depth - FogParams.x) * FogParams.y));
}
float4 Textured(v2p_TL I) : SV_Target
{
    float4 Color = s_base.Sample(smp_base, I.Tex0);
    if (Ambient.w < 0)
        return float4(Color.rgb, SunColor.a);
    clip(Color.a - 0.5);
    return float4(ApplyFog(I, Color.rgb * (Ambient.w > 0 ? Lighting(I) : float3(1,1,1))), 1);
}
float4 Plain(v2p_TL I) : SV_Target
{
    if (Ambient.w < 0)
        return SunColor;
    return float4(ApplyFog(I, Ambient.w > 0 ? Lighting(I) : I.Color.rgb), 1);
}
)";

static bool CompileEditorShader(LPCSTR Entry, LPCSTR Profile, ID3DBlob** Code)
{
    Microsoft::WRL::ComPtr<ID3DBlob> Errors;
    const HRESULT Result = D3DCompile(EditorShader, sizeof(EditorShader) - 1, "editor_ai_node",
        nullptr, nullptr, Entry, Profile, D3DCOMPILE_ENABLE_STRICTNESS, 0, Code, &Errors);
    if (FAILED(Result) && Errors)
        Msg("! SDK shader %s: %s", Entry, static_cast<LPCSTR>(Errors->GetBufferPointer()));
    return SUCCEEDED(Result);
}

bool CEditorRenderDevice::ApplyTransform(const Fmatrix& World, const Fbox& Bounds)
{
    ObjectConstants Data = {};
    Data.WVP.mul(ViewProjection, World);
    Data.World = World;
    Data.FogColor = FogColor;
    Data.FogParams = FogParams;
    if (Overlay)
    {
        Data.Ambient.w = -1.f;
        Data.SunColor.set(OverlayColor.r, OverlayColor.g, OverlayColor.b, OverlayColor.a);
    }
    else if (Lighting)
    {
        if (!Data.InverseWorld.invert_b(World))
            return false;
        Data.Ambient = Lighting->Ambient;
        Data.Ambient.w = 1.f;
        Data.SunDirection = Lighting->SunDirection;
        Data.SunColor = Lighting->SunColor;
        Fvector Center;
        float Radius;
        Bounds.getsphere(Center, Radius);
        u32 Count = 0;
        float Distances[8] = {};
        for (const auto& Light : Lighting->Local)
        {
            const auto& P = Light.PositionRange;
            Fvector Position;
            Position.set(P.x, P.y, P.z);
            const float D = P.w == -1.f ? -1.f : Center.distance_to_sqr(Position);
            if (P.w != -1.f && (P.w <= 0 || D > _sqr(P.w + Radius)))
                continue;
            u32 Index = Count;
            if (Count == _countof(Data.Local))
            {
                Index = u32(std::max_element(Distances, Distances + Count) - Distances);
                if (D >= Distances[Index])
                    continue;
            }
            else
                ++Count;
            Data.Local[Index] = Light;
            Distances[Index] = D;
        }
        Data.SunDirection.w = float(Count);
    }
    Commands->UpdateSubresource(Transform.Get(), 0, nullptr, &Data, 0, 0);
    return true;
}

bool CEditorRenderDevice::Initialize(ID3D11Device* Graphics)
{
    if (Device.Get() == Graphics)
        return true;
    Device.Reset();
    Textures.clear();
    Microsoft::WRL::ComPtr<ID3DBlob> VS, ColorPS, TexturePS;
    if (!CompileEditorShader("Vertex", "vs_5_0", &VS) ||
        !CompileEditorShader("Plain", "ps_5_0", &ColorPS) ||
        !CompileEditorShader("Textured", "ps_5_0", &TexturePS))
        return false;

    const D3D11_INPUT_ELEMENT_DESC Elements[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };
    D3D11_BUFFER_DESC Buffer = {};
    Buffer.ByteWidth = sizeof(ObjectConstants);
    Buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(Graphics->CreateDeferredContext(0, &Commands)) ||
        FAILED(Graphics->CreateVertexShader(VS->GetBufferPointer(), VS->GetBufferSize(), nullptr, &Vertex)) ||
        FAILED(Graphics->CreateInputLayout(Elements, _countof(Elements), VS->GetBufferPointer(), VS->GetBufferSize(), &Layout)) ||
        FAILED(Graphics->CreatePixelShader(ColorPS->GetBufferPointer(), ColorPS->GetBufferSize(), nullptr, &Plain)) ||
        FAILED(Graphics->CreatePixelShader(TexturePS->GetBufferPointer(), TexturePS->GetBufferSize(), nullptr, &Textured)) ||
        FAILED(Graphics->CreateBuffer(&Buffer, nullptr, &Transform)))
        return false;

    D3D11_RASTERIZER_DESC Raster = {};
    Raster.FillMode = D3D11_FILL_SOLID;
    Raster.CullMode = D3D11_CULL_BACK;
    Raster.DepthClipEnable = TRUE;
    if (FAILED(Graphics->CreateRasterizerState(&Raster, &SolidState)))
        return false;
    Raster.FillMode = D3D11_FILL_WIREFRAME;
    Raster.CullMode = D3D11_CULL_NONE;
    if (FAILED(Graphics->CreateRasterizerState(&Raster, &WireState)))
        return false;

    D3D11_SAMPLER_DESC Sample = {};
    Sample.AddressU = Sample.AddressV = Sample.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    Sample.ComparisonFunc = D3D11_COMPARISON_NEVER;
    Raster.DepthBias = -4;
    Raster.SlopeScaledDepthBias = -1.f;
    if (FAILED(Graphics->CreateRasterizerState(&Raster, &OutlineState)))
        return false;
    Raster.DepthBias = -2;
    Raster.FillMode = D3D11_FILL_SOLID;
    if (FAILED(Graphics->CreateRasterizerState(&Raster, &OverlayState)))
        return false;
    D3D11_BLEND_DESC Blend = {};
    auto& Target = Blend.RenderTarget[0];
    Target.BlendEnable = TRUE;
    Target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    Target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    Target.BlendOp = Target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    Target.SrcBlendAlpha = D3D11_BLEND_ONE;
    Target.DestBlendAlpha = D3D11_BLEND_ZERO;
    Target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(Graphics->CreateBlendState(&Blend, &OverlayBlend)))
        return false;
    Sample.MaxAnisotropy = 1;
    Sample.MaxLOD = D3D11_FLOAT32_MAX;
    Sample.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    if (FAILED(Graphics->CreateSamplerState(&Sample, &LinearSampler)))
        return false;
    Sample.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    if (FAILED(Graphics->CreateSamplerState(&Sample, &PointSampler)))
        return false;
    Device = Graphics;
    return true;
}

ID3D11ShaderResourceView* CEditorRenderDevice::GetTexture(LPCSTR Name)
{
    if (!Name || !*Name || strstr(Name, "..") || xr_strlen(Name) >= sizeof(string_path) - 5)
        return nullptr;
    auto Insert = Textures.try_emplace(Name);
    auto& View = Insert.first->second;
    if (!Insert.second)
        return View.Get();
    string_path Path;
    strconcat(sizeof(Path), Path, Name, ".dds");
    // Editor library has precedence over the selected edition's mounted game data.
    LPCSTR Source = FS.exist("$sdk_game_textures$", Path) ? "$sdk_game_textures$" : "$game_textures$";
    IReader* Data = FS.path_exist(Source) ? FS.r_open(Source, Path) : nullptr;
    if (!Data)
    {
        Msg("! SDK surface texture missing: %s", Path);
        return nullptr;
    }
    HRESULT Result = D3DX11CreateShaderResourceViewFromMemory(Device.Get(), Data->pointer(), Data->length(),
        nullptr, nullptr, View.GetAddressOf(), nullptr);
    FS.r_close(Data);
    if (FAILED(Result))
        Msg("! SDK surface %s: 0x%08x", Path, Result);
    return View.Get();
}

bool CEditorRenderDevice::Begin(ID3D11RenderTargetView* Color, ID3D11DepthStencilView* Depth,
    const Fmatrix& Full, EFillMode Mode, bool TexturesEnabled, bool Linear)
{
    if (Recording || !Color || !Depth)
        return false;
    Microsoft::WRL::ComPtr<ID3D11Device> Graphics, Owner;
    Color->GetDevice(&Graphics);
    Depth->GetDevice(&Owner);
    if (Graphics.Get() != Owner.Get() || !Initialize(Graphics.Get()))
        return false;
    Microsoft::WRL::ComPtr<ID3D11Resource> Resource;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Target;
    Color->GetResource(&Resource);
    if (FAILED(Resource.As(&Target)))
        return false;
    D3D11_TEXTURE2D_DESC Desc;
    Target->GetDesc(&Desc);
    D3D11_VIEWPORT Area = { 0.f, 0.f, float(Desc.Width), float(Desc.Height), 0.f, 1.f };
    ViewProjection = Full;
    Frustum.CreateFromMatrix(ViewProjection, FRUSTUM_P_ALL);
    Draws = Missing = 0;
    UseTextures = TexturesEnabled && Mode == Solid;
    Commands->OMSetRenderTargets(1, &Color, Depth);
    Commands->RSSetViewports(1, &Area);
    Commands->RSSetState(Mode == Wireframe ? WireState.Get() : SolidState.Get());
    Commands->IASetInputLayout(Layout.Get());
    Commands->IASetPrimitiveTopology(Mode == Points ? D3D11_PRIMITIVE_TOPOLOGY_POINTLIST : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Commands->VSSetShader(Vertex.Get(), nullptr, 0);
    Commands->VSSetConstantBuffers(0, 1, Transform.GetAddressOf());
    Commands->PSSetConstantBuffers(0, 1, Transform.GetAddressOf());
    Commands->PSSetShader(UseTextures ? Textured.Get() : Plain.Get(), nullptr, 0);
    Commands->PSSetSamplers(0, 1, Linear ? LinearSampler.GetAddressOf() : PointSampler.GetAddressOf());
    Overlay = false;
    Recording = true;
    return true;
}

void CEditorRenderDevice::SetOverlay(const Fcolor& Color, bool Outline)
{
    VERIFY(Recording);
    Overlay = true;
    OverlayColor = Color;
    Commands->RSSetState(Outline ? OutlineState.Get() : OverlayState.Get());
    Commands->OMSetBlendState(OverlayBlend.Get(), nullptr, 0xffffffff);
}

bool CEditorRenderDevice::End()
{
    if (!Recording)
        return false;
    Recording = false;
    Microsoft::WRL::ComPtr<ID3D11CommandList> List;
    if (FAILED(Commands->FinishCommandList(FALSE, &List)))
        return false;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Immediate;
    Device->GetImmediateContext(&Immediate);
    // The immediate context remains owned by R4. Restore its pipeline and targets.
    Immediate->ExecuteCommandList(List.Get(), TRUE);
    return true;
}
