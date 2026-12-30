#include "stdafx.h"
#include "../../Include/xrSDKViewport.h"
#include "../xrRender/D3DUtils.h"
#include "../xrRender/dxRenderDeviceRender.h"
#include <wrl/client.h>
#include "r4.h"
#include "SDKScene.h"
#include "../../xrEngine/igame_persistent.h"
#include "../../xrEngine/environment.h"
#include "../xrRender/FBasicVisual.h"
#include "../xrRender/light.h"
#include "../../xrEngine/fmesh.h"
#include "../xrRender/ParticleGroup.h"
#include "../xrRender/ParticleEffect.h"
#include "../xrRender/ModelPool.h"
#include "../xrRender/FHierrarhyVisual.h"
#include "../xrRender/blenders/Blender.h"

// Serialize the actual DX11 defaults, keeping ownership and vtables in R4.
// CreatePalette assumes every class is supported, which is false for R4.
static void __cdecl GetSDKShaderTemplate(unsigned long long ClassID, void* User, xrSDKShaderTemplate Receive)
{
    if (!Receive)
        return;
    IBlender* Blender = IBlender::Create(ClassID);
    if (!Blender)
        return;
    Blender->getDescription().CLS = ClassID;
    CMemoryWriter Data;
    Blender->Save(Data);
    Receive(User, Blender->getComment(), Data.pointer(), Data.size());
    IBlender::Destroy(Blender);
}

// Keep the runtime definitions alive for as long as the preview or any
// of its child emitters can reference them. Never mutate the game library.
static bool LoadEditedEffect(PS::CPEDef& Effect, const xrSDKParticleRecord& Record, xrSDKParticlePick Pick)
{
    if (!Record.Data || !Record.Size || Record.Size > INT_MAX)
        return false;
    IReader Stream(const_cast<void*>(Record.Data), Record.Size);
    if (!Effect.Load(Stream) || Effect.m_Actions.size() < sizeof(u32) || !Effect.m_Name.size())
        return false;
    Effect.PreviewPick = Pick;
    Effect.CreateShader();
    return true;
}

class CSDKParticleEffect final : public PS::CParticleEffect
{
public:
    PS::CPEDef Definition;

    ~CSDKParticleEffect() override
    {
        OnDeviceDestroy();
        Compile(nullptr);
    }
};

class CSDKParticleGroup final : public PS::CParticleGroup
{
    PS::CPGDef Definition;
    xr_map<shared_str, PS::CPEDef*> Effects;

    PS::CParticleEffect* CreateEffect(LPCSTR Name) override
    {
        return static_cast<PS::CParticleEffect*>(RImplementation.Models->CreatePE(Effects.at(shared_str(Name))));
    }

public:
    ~CSDKParticleGroup() override
    {
        Compile(nullptr);
        for (auto& Pair : Effects)
            xr_delete(Pair.second);
    }

    bool LoadEditedGroup(const xrSDKParticleSource& Source)
    {
        if (!Source.Group.Data || Source.Group.Size > INT_MAX)
            return false;
        IReader Stream(const_cast<void*>(Source.Group.Data), Source.Group.Size);
        if (!Definition.Load(Stream))
            return false;
        for (unsigned int Index = 0; Index < Source.Count; ++Index)
        {
            auto Effect = xr_new<PS::CPEDef>();
            if (!LoadEditedEffect(*Effect, Source.Effects[Index], Source.RayPick) ||
                !Effects.emplace(Effect->m_Name, Effect).second)
            {
                xr_delete(Effect);
                return false;
            }
        }
        using Entry = PS::CPGDef::SEffect;
        for (auto Item : Definition.m_Effects)
        {
            if (!Effects.count(Item->m_EffectName) ||
                (Item->m_Flags.is(Entry::flOnPlayChild) && !Effects.count(Item->m_OnPlayChildName)) ||
                (Item->m_Flags.is(Entry::flOnBirthChild) && (!Effects.count(Item->m_OnBirthChildName) ||
                    !Effects.at(Item->m_OnBirthChildName)->m_Flags.is(PS::CPEDef::dfTimeLimit) ||
                    Effects.at(Item->m_OnBirthChildName)->m_fTimeLimit < 0.f)) ||
                (Item->m_Flags.is(Entry::flOnDeadChild) && (!Effects.count(Item->m_OnDeadChildName) ||
                    !Effects.at(Item->m_OnDeadChildName)->m_Flags.is(PS::CPEDef::dfTimeLimit) ||
                    Effects.at(Item->m_OnDeadChildName)->m_fTimeLimit < 0.f)))
                return false;
        }
        Type = MT_PARTICLE_GROUP;
        return Compile(&Definition) != FALSE;
    }
};

static IRenderVisual* __cdecl CreateEditedParticles(const xrSDKParticleSource& Source)
{
    if (!Source.Effects || !Source.Count)
        return nullptr;
    if (Source.Group.Size)
    {
        auto Group = xr_new<CSDKParticleGroup>();
        if (Group->LoadEditedGroup(Source))
            return Group;
        xr_delete(Group);
    }
    else if (Source.Count == 1)
    {
        auto Effect = xr_new<CSDKParticleEffect>();
        Effect->Type = MT_PARTICLE_EFFECT;
        if (LoadEditedEffect(Effect->Definition, Source.Effects[0], Source.RayPick) && Effect->Compile(&Effect->Definition))
            return Effect;
        xr_delete(Effect);
    }
    return nullptr;
}

// Editor branches of CModelPool::Render. Draw directly into the active panel
// without submitting these editor objects to the gameplay visibility lists.
static void DrawSDKModel(dxRender_Visual* Visual, const Fmatrix& World, int Priority, bool Strict)
{
    if (Visual->Type == MT_SKELETON_ANIM || Visual->Type == MT_SKELETON_RIGID ||
        Visual->Type == MT_HIERRARHY)
    {
        auto Model = static_cast<FHierrarhyVisual*>(Visual);
        for (auto Child : Model->children)
            if (Child)
                DrawSDKModel(Child, World, Priority, Strict);
    }
    else if (Visual->Type == MT_PARTICLE_GROUP)
    {
        auto Group = static_cast<PS::CParticleGroup*>(Visual);
        xr_vector<dxRender_Visual*> Children;
        for (auto& Item : Group->items)
        {
            Children.clear();
            Item.GetVisuals(Children);
            for (auto Child : Children)
                if (Child)
                    DrawSDKModel(Child, Fidentity, Priority, Strict);
        }
    }
    else if (Visual->shader && Visual->shader->E[0])
    {
        const auto& Flags = Visual->shader->E[0]->flags;
        if (Flags.iPriority == Priority && bool(Flags.bStrictB2F) == Strict)
        {
            auto& Element = Visual->shader->E[0];
            if (Element->passes.empty())
                return;
            // R4 gbuffer_stage.h writes packed normals/depth to target zero
            // and albedo/specular to target one. Show the albedo in the service
            // viewport and keep its opaque alpha for the docked ImGui image.
            const auto& Pixel = Element->passes[0]->ps;
            const bool Deferred = Pixel && Pixel->cName.size() && !strncmp(*Pixel->cName, "deffer_", 7);
            auto Color = RCache.get_RT();
            RCache.set_Shader(Visual->shader);
            if (Deferred)
            {
                RCache.set_RT(nullptr);
                RCache.set_RT(Color, 1);
                RCache.set_ColorWriteEnable(D3D11_COLOR_WRITE_ENABLE_RED |
                    D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE);
            }
            RCache.set_xform_world(World);
            Visual->Render(1.f);
            if (Deferred)
            {
                RCache.set_ColorWriteEnable();
                RCache.set_RT(nullptr, 1);
                RCache.set_RT(Color);
                RCache.ApplyRTandZB();
            }
        }
    }
}

static void __cdecl DrawSDKVisual(IRenderVisual* Instance, const float* Transform, int Priority, bool Strict)
{
    if (!Instance || !Transform)
        return;
    Fmatrix World;
    static_assert(sizeof(World) == 16 * sizeof(float));
    CopyMemory(&World, Transform, sizeof(World));
    DrawSDKModel(static_cast<dxRender_Visual*>(Instance), World, Priority, Strict);
    RCache.set_Shader(dxRenderDeviceRender::Instance().m_WireShader);
    RCache.set_c("tfactor", 1.f, 1.f, 1.f, 1.f);
    RCache.set_xform_world(Fidentity);
}

static bool GetSDKTargetSize(ID3D11View* View, UINT& Width, UINT& Height)
{
    Microsoft::WRL::ComPtr<ID3D11Device> Owner;
    View->GetDevice(&Owner);
    if (Owner.Get() != HW.pDevice)
        return false;

    Microsoft::WRL::ComPtr<ID3D11Resource> Resource;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> Texture;
    View->GetResource(&Resource);
    if (FAILED(Resource.As(&Texture)))
        return false;

    D3D11_TEXTURE2D_DESC Desc;
    Texture->GetDesc(&Desc);
    Width = Desc.Width;
    Height = Desc.Height;
    return Desc.MipLevels == 1 && Desc.ArraySize == 1 && Desc.SampleDesc.Count == 1;
}

// R4 switches depth ranges for sky, clouds and foreground objects. The
// editor owns a smaller render target than the game's backbuffer.
static D3D11_VIEWPORT EditorArea = {};
bool SDKViewportActive()
{
    return EditorArea.Width != 0.f;
}

static const xrSDKScene* CurrentScene = nullptr;
static ref_light EditorSun, EditorAdaptedSun;

void ReleaseSDKSceneLights()
{
    EditorSun.destroy();
    EditorAdaptedSun.destroy();
}

bool SDKSceneActive()
{
    return CurrentScene != nullptr;
}

bool PickSDKScene(const Fvector& Start, const Fvector& Direction, float& Range, Fvector* Normal)
{
    return CurrentScene && CurrentScene->RayPick && CurrentScene->RayPick(&Start.x, &Direction.x, &Range,
        Normal ? &Normal->x : nullptr);
}

bool SubmitSDKScene(CFrustum& Frustum)
{
    if (!CurrentScene)
        return false;

    RImplementation.set_Object(nullptr);
    for (u32 Index = 0; Index != CurrentScene->ModelCount; ++Index)
    {
        const auto& Item = CurrentScene->Models[Index];
        Fmatrix World;
        CopyMemory(&World, Item.Transform, sizeof(World));
        auto Mesh = static_cast<dxRender_Visual*>(Item.Visual);
        Fbox Bounds = Mesh->vis.box;
        Bounds.xform(World);
        u32 Mask = Frustum.getMask();
        if (Frustum.testAABB(&Bounds.min.x, Mask) == fcvNone)
            continue;
        RImplementation.set_Transform(&World);
        RImplementation.add_Visual(Mesh, true);
    }
    RImplementation.set_Transform(&Fidentity);
    return true;
}

static bool __cdecl RenderSDKScene(const xrSDKScene& Scene)
{
    if (CurrentScene || g_pGameLevel || !g_pGamePersistent || !RImplementation.Target)
        return false;
    UINT Width, Height;
    if (!GetSDKTargetSize(HW.pBaseRT, Width, Height) ||
        Width != UINT(EditorArea.Width) || Height != UINT(EditorArea.Height))
        return false;
    auto& Env = g_pGamePersistent->Environment();
    if (!Env.CurrentWeather || Env.CurrentWeather->empty() || !Env.CurrentEnv)
        return false;

    auto& DB = RImplementation.Lights;
    struct SceneScope
    {
        ID3D11RenderTargetView* Color;
        ID3D11DepthStencilView* Depth;
        ref_light Sun, Adapted;
        ~SceneScope()
        {
            auto& Lights = RImplementation.Lights;
            Lights.sun_original = Sun;
            Lights.sun_adapted = Adapted;
            Lights.package[RImplementation.getVP()].clear();
            HW.pBaseRT = Color;
            HW.pBaseZB = Depth;
            CurrentScene = nullptr;
        }
    } Restore{HW.pBaseRT, HW.pBaseZB, DB.sun_original, DB.sun_adapted};

    CurrentScene = &Scene;
    HW.pBaseRT = RCache.get_RT();
    HW.pBaseZB = RCache.get_ZB();
    if (!EditorSun)
    {
        EditorSun = DB.Create();
        EditorSun->set_type(IRender_Light::DIRECT);
        EditorSun->set_shadow(true);
        const Fvector Right = {1.f, 0.f, 0.f};
        EditorSun->set_rotation(Env.CurrentEnv->sun_dir, Right);
        EditorAdaptedSun = DB.Create();
        EditorAdaptedSun->set_type(IRender_Light::DIRECT);
        EditorAdaptedSun->set_shadow(true);
        EditorAdaptedSun->set_rotation(Env.CurrentEnv->sun_dir, Right);
    }
    DB.sun_original = EditorSun;
    DB.sun_adapted = EditorAdaptedSun;
    RImplementation.Calculate();
    for (u32 Index = 0; Index != Scene.LightCount; ++Index)
    {
        auto Source = static_cast<light*>(Scene.Lights[Index]);
        Source->frame_render = Device.dwFrame - 1;
        DB.add_light(Source);
    }
    RImplementation.Render();
    RCache.set_Shader(dxRenderDeviceRender::Instance().m_WireShader);
    RCache.set_c("tfactor", 1.f, 1.f, 1.f, 1.f);
    RImplementation.Target->u_setrt(Width, Height, HW.pBaseRT, nullptr, nullptr, HW.pBaseZB);
    RCache.set_xform_view(Device.mView);
    RCache.set_xform_project(Device.mProject);
    RCache.set_xform_world(Fidentity);
    return true;
}

bool SetSDKViewportDepth(float MinDepth, float MaxDepth)
{
    if (!EditorArea.Width)
        return false;
    D3D11_VIEWPORT Area = EditorArea;
    Area.MinDepth = MinDepth;
    Area.MaxDepth = MaxDepth;
    HW.pContext->RSSetViewports(1, &Area);
    return true;
}

class CSDKViewportScope
{
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> Targets[4];
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> Depth;
    D3D11_VIEWPORT Areas[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    D3D11_RECT Rects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    UINT AreaCount = _countof(Areas);
    UINT RectCount = _countof(Rects);
    Fmatrix World = RCache.get_xform_world();
    Fmatrix View = RCache.get_xform_view();
    Fmatrix Projection = RCache.get_xform_project();
    u32 Cull = RCache.get_CullMode();
    bool BoundExposure = false;

public:
    CSDKViewportScope(const xrSDKViewport& Frame, UINT Width, UINT Height)
    {
        HW.pContext->RSGetViewports(&AreaCount, Areas);
        HW.pContext->RSGetScissorRects(&RectCount, Rects);
        // Capture all four before set_RT unbinds the entire output merger.
        for (UINT Index = 0; Index < _countof(Targets); ++Index)
            Targets[Index] = RCache.get_RT(Index);
        Depth = RCache.get_ZB();

        RCache.set_RT(Frame.Color);
        for (UINT Index = 1; Index < _countof(Targets); ++Index)
            RCache.set_RT(nullptr, Index);
        RCache.set_ZB(Frame.Depth);
        RCache.ApplyRTandZB();
        EditorArea = { 0.f, 0.f, float(Width), float(Height), 0.f, 1.f };
        D3D11_RECT Rect = { 0, 0, LONG(Width), LONG(Height) };
        HW.pContext->RSSetViewports(1, &EditorArea);
        HW.pContext->RSSetScissorRects(1, &Rect);
        HW.pContext->ClearRenderTargetView(Frame.Color, Frame.ClearColor);
        HW.pContext->ClearDepthStencilView(Frame.Depth, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);
        RCache.set_xform_world(Fidentity);
        // Match phase_combine before the editor draws the environment.
        RCache.set_CullMode(CULL_NONE);
        RCache.set_Stencil(FALSE);
        RCache.set_ColorWriteEnable();
        // The SDK does not run phase_combine. Supply its initial exposure to
        // the sky pass until the viewport gives the context back to AXR.
        auto Target = RImplementation.Target;
        if (Target && Target->t_LUM_dest && Target->rt_LUM_pool[1])
        {
            auto Existing = Target->t_LUM_dest->surface_get();
            if (!Existing)
            {
                Target->t_LUM_dest->surface_set(Target->rt_LUM_pool[1]->pSurface);
                BoundExposure = true;
            }
            _RELEASE(Existing);
        }
    }

    ~CSDKViewportScope()
    {
        if (BoundExposure)
            RImplementation.Target->t_LUM_dest->surface_set(nullptr);
        if (Cull == CULL_CCW || Cull == CULL_CW || Cull == CULL_NONE)
            RCache.set_CullMode(Cull);
        RCache.set_xform_world(World);
        RCache.set_xform_view(View);
        RCache.set_xform_project(Projection);
        for (UINT Index = 0; Index < _countof(Targets); ++Index)
            RCache.set_RT(Targets[Index].Get(), Index);
        RCache.set_ZB(Depth.Get());
        RCache.ApplyRTandZB();
        HW.pContext->RSSetViewports(AreaCount, Areas);
        HW.pContext->RSSetScissorRects(RectCount, Rects);
        EditorArea = {};
    }
};

extern "C" __declspec(dllexport) HRESULT __cdecl xrSDK_RenderViewport(const xrSDKViewport* Frame, ID3D11Device** Out)
{
    if (Out)
        *Out = nullptr;
    if (!HW.pDevice || !HW.pContext)
        return E_UNEXPECTED;
    if (!Frame && Out)
    {
        HW.pDevice->AddRef();
        *Out = HW.pDevice;
        return S_OK;
    }
    if (Out || !Frame || Frame->Size != sizeof(*Frame) || (Frame->DrawCommandsSize != sizeof(xrSDKViewportDraw) && Frame->DrawCommandsSize != offsetof(xrSDKViewportDraw, RenderScene)) || !Frame->Color || !Frame->Depth || !Frame->Draw)
        return E_INVALIDARG;

    if (EditorArea.Width)
        return E_UNEXPECTED;
    UINT Width, Height, DepthWidth, DepthHeight;
    if (!GetSDKTargetSize(Frame->Color, Width, Height) || !GetSDKTargetSize(Frame->Depth, DepthWidth, DepthHeight)
        || Width != DepthWidth || Height != DepthHeight)
        return E_INVALIDARG;

    D3D11_RENDER_TARGET_VIEW_DESC ColorDesc;
    D3D11_DEPTH_STENCIL_VIEW_DESC DepthDesc;
    Frame->Color->GetDesc(&ColorDesc);
    Frame->Depth->GetDesc(&DepthDesc);
    if (ColorDesc.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || DepthDesc.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D
        || DepthDesc.Flags || DepthDesc.Format != DXGI_FORMAT_D24_UNORM_S8_UINT)
        return E_INVALIDARG;

    if (Frame->GridCells)
    {
        if (Frame->GridCells > 16384 || !(Frame->GridStep > 0.f && Frame->GridStep <= 100000.f))
            return E_INVALIDARG;
        static UINT Cells = 0;
        static float Step = 0.f;
        if (Cells != Frame->GridCells || Step != Frame->GridStep)
        {
            DUImpl.UpdateGrid(Frame->GridCells, Frame->GridStep);
            Cells = Frame->GridCells;
            Step = Frame->GridStep;
        }
    }
    CSDKViewportScope Scope(*Frame, Width, Height);
    // AXR draw utilities expect a color shader before the first primitive.
    // Thumbnails and grid-free views do not run DrawGrid to bind one.
    RCache.set_Shader(dxRenderDeviceRender::Instance().m_WireShader);
    RCache.set_c("tfactor", 1.f, 1.f, 1.f, 1.f);
    const xrSDKViewportDraw Commands = { CreateEditedParticles, DrawSDKVisual, GetSDKShaderTemplate, RenderSDKScene };
    Frame->Draw(Frame->User, Commands);
    DUImpl.OnRender();
    return S_OK;
}
