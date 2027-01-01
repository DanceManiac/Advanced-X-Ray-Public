// DX11 service view for HybridXRay's EditMeshRender.cpp.
#pragma once
#include "EditMesh.h"
#include "../../../xrCDB/Frustum.h"
#include <d3d11.h>
#include <wrl/client.h>

// DX11 equivalent of the light slots populated by ESceneLightTool.
struct SEditorLight
{
    Fvector4 PositionRange;
    Fvector4 DirectionCone;
    Fvector4 Diffuse;
    Fvector4 Attenuation;

    void Set(const Fvector& Position, float Range, const Fvector& Direction, float Cone,
        const Fcolor& Color, float Brightness, float Constant, float Linear, float Quadratic)
    {
        PositionRange.set(Position.x, Position.y, Position.z, Range);
        DirectionCone.set(Direction.x, Direction.y, Direction.z, Cone > 0.f ? _cos(Cone * 0.5f) : -2.f);
        Diffuse.set(Color.r * Brightness, Color.g * Brightness, Color.b * Brightness, 1.f);
        Attenuation.set(Constant + EPS_S, Linear, Quadratic, 0.f);
    }
};

struct SEditorLighting
{
    Fvector4 Ambient;
    Fvector4 SunDirection;
    Fvector4 SunColor;
    xr_vector<SEditorLight> Local;
    void PrepareModel();

    void AddDirectional(float X, float Y, float Z, float R, float G, float B)
    {
        Fvector Direction;
        Direction.set(X, Y, Z).normalize();
        SEditorLight Light = {};
        Light.PositionRange.w = -1.f;
        Light.DirectionCone.set(Direction.x, Direction.y, Direction.z, -2.f);
        Light.Diffuse.set(R, G, B, 1.f);
        Local.push_back(Light);
    }
};

class CEditorRenderDevice
{
    struct ObjectConstants
    {
        Fmatrix WVP, World, InverseWorld;
        Fvector4 Ambient, SunDirection, SunColor;
        SEditorLight Local[8];
        Fvector4 FogColor, FogParams;
    };
    static_assert(sizeof(ObjectConstants) == 784);
    Fvector4 FogColor = {}, FogParams = {};
    const SEditorLighting* Lighting = nullptr;
    bool ApplyTransform(const Fmatrix& World, const Fbox& Bounds);
    friend class CEditableMesh;
    friend class CCustom2DProjector;
    Microsoft::WRL::ComPtr<ID3D11Device> Device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> Commands;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> Vertex;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> Textured, Plain;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> Layout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> Transform;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> SolidState, WireState, OverlayState, OutlineState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> OverlayBlend;
    Fcolor OverlayColor;
    bool Overlay = false;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> PointSampler, LinearSampler;
    xr_map<xr_string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> Textures;
    CFrustum Frustum;
    Fmatrix ViewProjection;
    bool Initialize(ID3D11Device* Graphics);
    ID3D11ShaderResourceView* GetTexture(LPCSTR Name);
    bool UseTextures = false;
    bool Recording = false;
    u32 Draws = 0;
    u32 Missing = 0;
public:
    enum EFillMode { Points, Wireframe, Solid };
    bool Begin(ID3D11RenderTargetView* Color, ID3D11DepthStencilView* Depth, const Fmatrix& Full,
        EFillMode Mode, bool TexturesEnabled, bool Linear);
    bool End();
    void SetFog(u32 Color, float Near, float Far, bool Flat = false)
    {
        FogColor.set(color_get_R(Color) / 255.f, color_get_G(Color) / 255.f, color_get_B(Color) / 255.f, 1.f);
        FogParams.set(Near, Far > Near ? 1.f / (Far - Near) : 0.f, Flat ? 1.f : 0.f, 0.f);
    }
    void SetLighting(const SEditorLighting* Lights) { Lighting = Lights; }
    void ReloadTextures() { Textures.clear(); }
    void SetOverlay(const Fcolor& Color, bool Outline = false);
    u32 DrawCount() const { return Draws; }
    u32 MissingSurfaces() const { return Missing; }
};
