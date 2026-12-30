#pragma once

struct ID3D11Device;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;

class IRenderVisual;
class IRender_Light;

struct xrSDKSceneInstance
{
    IRenderVisual* Visual;
    const float* Transform;
};

struct xrSDKScene
{
    const xrSDKSceneInstance* Models;
    unsigned int ModelCount;
    IRender_Light* const* Lights;
    unsigned int LightCount;
    bool (__cdecl* RayPick)(const float* Origin, const float* Direction, float* Range, float* Normal);
};

// Serialized native .xr records. Never share editor-only CPEDef layouts with R4.
// All bytes are borrowed for creation only. RayPick is valid until model_Delete.
struct xrSDKParticleRecord
{
    const void* Data;
    unsigned int Size;
};

using xrSDKParticlePick = bool (__cdecl*)(const float*, const float*, float, float*, float*);
struct xrSDKParticleSource
{
    xrSDKParticleRecord Group;
    const xrSDKParticleRecord* Effects;
    unsigned int Count;
    xrSDKParticlePick RayPick;
};

// Valid only while Draw is executing. The editor retains the instance and
// releases it through the engine's model_Delete when the reference changes.
using xrSDKShaderTemplate = void (__cdecl*)(void*, const char*, const void*, unsigned int);

struct xrSDKViewportDraw
{
    IRenderVisual* (__cdecl* CreateEditedParticles)(const xrSDKParticleSource&);
    void (__cdecl* DrawVisual)(IRenderVisual* Instance, const float* Transform, int Priority, bool Strict);
    void (__cdecl* GetShaderTemplate)(unsigned long long ClassID, void* User, xrSDKShaderTemplate Receive);
    bool (__cdecl* RenderScene)(const xrSDKScene&);
};

// Borrowed for one synchronous draw on the AXR render thread.
struct xrSDKViewport
{
    unsigned int Size;
    ID3D11RenderTargetView* Color;
    ID3D11DepthStencilView* Depth;
    float ClearColor[4];
    unsigned int DrawCommandsSize;
    unsigned int GridCells;
    float GridStep;
    void* User;
    void (__cdecl* Draw)(void*, const xrSDKViewportDraw&);
};

// (nullptr, &Device) returns one owned reference. (View, nullptr) draws a frame.
using xrSDKRenderViewport = long (__cdecl*)(const xrSDKViewport*, ID3D11Device**);
