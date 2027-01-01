#include "ui_main.h"
#include "UI_ToolsCustom.h"
#include "EditorPreferences.h"
#include "UILogForm.h"
#include "UIWeatherPropForm.h"
#include "UIEditLightAnimForm.h"
#include "UIAboutForm.h"
#include "UIImageEditorForm.h"
#include "UISoundEditorForm.h"
#include "UIMinimapEditorForm.h"
#include <DirectXMath.h>
#include "../../../Include/xrRender/DrawUtils.h"
#include "../../../xrEngine/device.h"
#include "../../../xrEngine/Render.h"
#include "../../../xrEngine/XR_IOConsole.h"
#include "../../../xrEngine/xr_input.h"

TUI* UI = 0;
int TUI::ActiveWorkspace = TUI::Level;
int TUI::RequestedWorkspace = TUI::Level;
TUI::ClosePhase TUI::SessionClose = TUI::Editing;
xr_string TUI::ObjectToOpen;
xr_set<xr_string> TUI::SavedObjects;

static DECLARE_RP(DrawUI)

void TUI::OnDrawUI()
{
    UIKeyPressForm::Update(Device.fTimeGlobal);
    UILogForm::Update();
    UIWeatherPropForm::Update();
    UIEditLightAnimForm::Update();
    UIMinimapEditorForm::Update();
    UIAboutForm::Update();
    UIImageEditorForm::Update();
    UISoundEditorForm::Update();
    if (ActiveWorkspace == Level)
        seqDrawUI.Process(rp_DrawUI);
}

void TUI::DrawWorkspaceMenu()
{
    const char* Names[] = { "Level Editor"_RU >> u8"Уровень", "Actor Editor"_RU >> u8"Модели",
        "Particle Editor"_RU >> u8"Частицы", "Shader Editor"_RU >> u8"Шейдеры" };
    for (int Index = 0; Index < WorkspaceCount; ++Index)
    {
        const bool Selected = ActiveWorkspace == Index;
        if (Selected)
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(Names[Index]) && !IsMouseCaptured() && !IsPlayInEditor())
            RequestedWorkspace = Index;
        if (Selected)
            ImGui::PopStyleColor();
    }
    ImGui::Spacing();
}

// Move the single viewport and input receiver between existing tool controllers.
// Inactive controllers must not retain a reference to a resizable render target.
void TUI::HandOverTo(TUI* Next)
{
    IR_Release();
    Next->m_Size = m_Size;
    Next->m_Size_Maximize = m_Size_Maximize;
    Next->m_bAppActive = m_bAppActive;
    Next->m_ShiftState = ssNone;
    Next->m_Flags.set(flResize, FALSE);
    Next->RTSize = RTSize;
    Next->Viewport = std::move(Viewport);
    Next->RenderViewport = RenderViewport;
    RenderViewport = nullptr;
    Next->m_Flags.set(flRedraw, TRUE);
    CUICamera = &Next->Camera;
    Next->ScreenQuality = ScreenQuality;
    UI = Next;
    Next->IR_Capture();
    Next->ActivateLayout(Next->EditorName());
}

TUI::TUI()
{
    m_HConsole   = 0;
    UI           = this;
    CUICamera    = &Camera;
    m_AppClosed  = false;
    m_bAppActive = false;
    m_bReady     = false;
    bNeedAbort   = false;

    m_CurrentRStart.set(0, 0, 0);
    m_CurrentRDir.set(0, 0, 0);

    m_Flags.assign(flResize | flRedraw);
    ViewFlags.assign(rsFilterLinear | rsRenderTextures | rsFog | rsDrawGrid);

    m_Pivot.set(0, 0, 0);

    m_MouseCaptured           = false;
    m_MouseMultiClickCaptured = false;
    m_SelectionRect           = false;
    bMouseInUse               = false;

    m_bHintShowing            = false;
    m_LastHint                = "";
    m_Size.set(1280, 800);
}
//---------------------------------------------------------------------------
TUI::~TUI()
{
    VERIFY(m_ProgressItems.size() == 0);
    VERIFY(m_EditorState.size() == 0);
    if (CUICamera == &Camera)
        CUICamera = nullptr;
    if (UI == this)
        UI = nullptr;
}

// AXR owns the window, input, console, frame loop and swap chain.
bool TUI::OnCreate()
{
    if (m_bReady || !Device.m_hWnd || !Device.m_pRender || !pInput || !Console || !DU ||
        !FS.path_exist("$local_root$"))
        return false;
    HMODULE Renderer = GetModuleHandleW(L"xrRender_R4.dll");
    if (!Renderer)
        return false;
    auto RenderFrame = reinterpret_cast<xrSDKRenderViewport>(GetProcAddress(Renderer, "xrSDK_RenderViewport"));
    Microsoft::WRL::ComPtr<ID3D11Device> Graphics;
    if (!RenderFrame || FAILED(RenderFrame(nullptr, Graphics.GetAddressOf())))
        return false;

    RTSize.set(128, 128);
    if (!Viewport.ResizeRenderTarget(Graphics.Get(), RTSize, ScreenQuality))
        return false;
    string_path Layout;
    string_path Name;
    strconcat(sizeof(Name), Name, EditorName(), "_imgui.ini");
    FS.update_path(Layout, "$local_root$", Name);
    VerifyPath(Layout);
    if (!xrUIManager::Initialize(Device.m_hWnd, Graphics.Get(), Layout))
    {
        Viewport.ReleaseRenderTarget();
        return false;
    }
    RenderViewport = RenderFrame;
    IR_Capture();
    BeginWorkspace();
    if (Device.b_is_Active)
        OnAppActivate();
    return true;
}

void TUI::OnDestroy()
{
    if (!m_bReady)
        return;
    m_bReady = false;
    // Secondary workspaces hand the same device and Render panel back to
    // the level host after COMMAND_DESTROY. Only the host owns the session.
    if (ActiveWorkspace == Level)
    {
        if (RenderViewport)
        {
            IR_Release();
            xrUIManager::Destroy();
            RenderViewport = nullptr;
        }
        Viewport.ReleaseRenderTarget();
    }
    EndEState(esEditScene);
}

void TUI::PrepareRedraw()
{
    VERIFY(m_bReady);
    if (m_Flags.is(flResize))
        RealResize();
    const auto OldSize = Viewport.RenderSize;
    auto Size = RTSize;
    if (GamePreviewActive())
    {
        Size.x = Device.dwWidth;
        Size.y = Device.dwHeight;
    }
    if (!Viewport.ResizeRenderTarget(xrUIManager::GetDevice(), Size, GamePreviewActive() ? 1.f : ScreenQuality))
        return;
    if (OldSize.x != GetRenderWidth() || OldSize.y != GetRenderHeight() || ViewFlags.is(rsRenderRealTime))
        m_Flags.set(flRedraw, TRUE);
}

// DrawUtils and editor tools use AXR's screen dimensions and camera globals.
// Do not change the swap chain or send a game resolution-change event.
struct CEditorCameraScope
{
    u32 Width = Device.dwWidth, Height = Device.dwHeight;
    float HalfWidth = Device.fWidth_2, HalfHeight = Device.fHeight_2;
    float Fov = Device.fFOV, Aspect = Device.fASPECT;
    Fvector Position = Device.vCameraPosition, Direction = Device.vCameraDirection;
    Fvector Top = Device.vCameraTop, Right = Device.vCameraRight;
    Fmatrix View = Device.mView, Projection = Device.mProject;
    Fmatrix Full = Device.mFullTransform, Inverse = Device.mInvFullTransform;

    CFrustum ViewBase = ::Render->ViewBase;

    ~CEditorCameraScope()
    {
        Device.dwWidth = Width;
        Device.dwHeight = Height;
        Device.fWidth_2 = HalfWidth;
        Device.fHeight_2 = HalfHeight;
        Device.fFOV = Fov;
        Device.fASPECT = Aspect;
        Device.vCameraPosition = Position;
        Device.vCameraDirection = Direction;
        Device.vCameraTop = Top;
        Device.vCameraRight = Right;
        Device.mView = View;
        Device.mProject = Projection;
        Device.mFullTransform = Full;
        Device.mInvFullTransform = Inverse;
        ::Render->ViewBase = ViewBase;
    }
};

void TUI::DrawScene()
{
    CEditorCameraScope Saved;
    Device.dwWidth = GetRenderWidth();
    Device.dwHeight = GetRenderHeight();
    Device.fWidth_2 = Device.dwWidth * 0.5f;
    Device.fHeight_2 = Device.dwHeight * 0.5f;
    Device.fFOV = Camera.FOV();
    Device.fASPECT = RenderAspect();
    const Fmatrix& Transform = Camera.GetTransform();
    Device.vCameraPosition.set(Transform.c);
    Device.vCameraDirection.set(Transform.k);
    Device.vCameraTop.set(Transform.j);
    Device.vCameraRight.set(Transform.i);
    Camera.GetView(Device.mView);
    Device.mProject.build_projection(deg2rad(Device.fFOV), Device.fASPECT, Camera._Znear(), Camera._Zfar());
    Device.mFullTransform.mul(Device.mProject, Device.mView);
    ViewFrustum.CreateFromMatrix(Device.mFullTransform, FRUSTUM_P_ALL);
    // HybridXRay xrECore/Editor/render.cpp, visibility for detail slots and effects.
    ::Render->ViewBase.CreateFromMatrix(Device.mFullTransform, FRUSTUM_P_LRTB | FRUSTUM_P_FAR);
    DirectX::XMFLOAT4X4 Matrix;
    static_assert(sizeof(Matrix) == sizeof(Fmatrix));
    CopyMemory(&Matrix, &Device.mFullTransform, sizeof(Matrix));
    DirectX::XMStoreFloat4x4(&Matrix, DirectX::XMMatrixInverse(nullptr, DirectX::XMLoadFloat4x4(&Matrix)));
    CopyMemory(&Device.mInvFullTransform, &Matrix, sizeof(Matrix));
    Device.m_pRender->SetCacheXform(Device.mView, Device.mProject);

    Tools->RenderEnvironment();
    const bool GamePreview = GamePreviewActive();
    if (GamePreview)
        Tools->Render();
    if (ViewFlags.is(rsDrawGrid))
    {
        DU->DrawGrid();
        DU->DrawPivot(m_Pivot);
    }
    if (!GamePreview)
        Tools->Render();
    if (Capturing)
        return;
    if (m_SelectionRect)
        DU->DrawSelectionRect(m_SelStart, m_SelEnd);
    DU->DrawAxis(Transform);
}

bool TUI::DrawViewport()
{
    const u32 Clear = EPrefs ? EPrefs->scene_clear_color : DEFAULT_CLEARCOLOR;
    xrSDKViewport Frame = {};
    Frame.Size = sizeof(Frame);
    Frame.Color = Viewport.RT.Get();
    Frame.Depth = Viewport.ZB.Get();
    Frame.ClearColor[0] = color_get_R(Clear) / 255.f;
    Frame.ClearColor[1] = color_get_G(Clear) / 255.f;
    Frame.ClearColor[2] = color_get_B(Clear) / 255.f;
    Frame.ClearColor[3] = 1.f;
    if (ViewFlags.is(rsDrawGrid))
    {
        Frame.GridCells = EPrefs ? EPrefs->grid_cell_count : 100;
        Frame.GridStep = EPrefs ? EPrefs->grid_cell_size : 1.f;
    }
    Frame.User = this;
    Frame.DrawCommandsSize = sizeof(xrSDKViewportDraw);
    Frame.Draw = [](void* User, const xrSDKViewportDraw& Commands)
    {
        auto Owner = static_cast<TUI*>(User);
        struct DrawScope
        {
            const xrSDKViewportDraw*& Slot;
            ~DrawScope() { Slot = nullptr; }
        } Scope{ Owner->ViewportCommands };
        Owner->ViewportCommands = &Commands;
        Owner->DrawScene();
    };
    HRESULT Result = RenderViewport(&Frame, nullptr);
    if (FAILED(Result))
        Msg("! SDK Render: R4 rejected viewport (0x%08x)", Result);
    return SUCCEEDED(Result);
}

bool TUI::MakeScreenshot(xr_vector<u32>& Pixels, u32& Width, u32& Height)
{
    if (!RenderViewport || ViewportCommands || !m_bReady || !Tools || !Width || !Height)
        return false;

    RenderTargets Target;
    _vector2<u32> Size;
    Size.x = Width;
    Size.y = Height;
    if (!Target.ResizeRenderTarget(xrUIManager::GetDevice(), Size, 1.f))
        return false;

    struct ThumbnailScope
    {
        TUI& Owner;
        RenderTargets& Target;
        CFrustum Frustum;
        ~ThumbnailScope()
        {
            std::swap(Owner.Viewport, Target);
            Owner.ViewFrustum = Frustum;
            Owner.Capturing = false;
        }
    } Restore{*this, Target, ViewFrustum};
    Capturing = true;
    std::swap(Viewport, Target);
    return DrawViewport() && Viewport.ReadPixels(Pixels, Width, Height);
}

void TUI::Redraw()
{
    if (DrawingFrame || !RenderViewport || !Tools || !m_bReady)
        return;
    DrawingFrame = true;
    PrepareRedraw();
    if (m_Flags.is(flRedraw) && Viewport.RT && Viewport.ZB)
    {
        m_Flags.set(flRedraw, FALSE);
        DrawViewport();
    }
    // Draw the native docked forms only after R4 has restored its targets.
    Draw();
    OutInfo();
    DrawingFrame = false;
}

void TUI::RealResize()
{
    m_Flags.set(flResize, FALSE);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void TUI::RealUpdateScene()
{
    Tools->UpdateProperties(false);
    m_Flags.set(flUpdateScene, FALSE);
}

void TUI::RealRedrawScene()
{
    Redraw();
}

void TUI::OnFrame()
{
    if (m_Flags.is(flUpdateScene))
        RealUpdateScene();
    Tools->OnFrame();
    ResetBreak();
    ProgressDraw();
}

bool TUI::Idle()
{
    VERIFY(m_bReady);
    if (m_Flags.is(flResetUI))
        RealResetUI();
    OnFrame();
    if (m_bAppActive && !m_Flags.is(flNeedQuit) && !m_AppClosed)
        RealRedrawScene();
    if (m_Flags.is(flNeedQuit))
        RealQuit();
    return !m_AppClosed;
}

void ResetActionToSelect()
{
    ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
}

void TUI::EnableSelectionRect(bool flag)
{
    m_SelectionRect = flag;
    m_SelEnd.x = m_SelStart.x = 0;
    m_SelEnd.y = m_SelStart.y = 0;
}

void TUI::UpdateSelectionRect(const Ivector2& from, const Ivector2& to)
{
    m_SelStart.set(from);
    m_SelEnd.set(to);
}

bool TUI::KeyDown(WORD Key, TShiftState Shift)
{
    if (!m_bReady)
        return false;
    if (Console->bVisible)
    {
        if (Key == 0xC0)
        {
            Console->Hide();
        }
        return true;
    }

    if (Key == 0xC0)
    {
        Console->Show();
        return true;
    }
    //	m_ShiftState = Shift;
    //	Log("Dn  ",Shift.Contains(ssShift)?"1":"0");
    if (Camera.KeyDown(Key, Shift))
        return true;
    return Tools->KeyDown(Key, Shift);
}

bool TUI::KeyUp(WORD Key, TShiftState Shift)
{
    if (!m_bReady)
        return false;
    //	m_ShiftState = Shift;
    if (Camera.KeyUp(Key, Shift))
        return true;
    return Tools->KeyUp(Key, Shift);
}

bool TUI::KeyPress(WORD Key, TShiftState Shift)
{
    if (!m_bReady)
        return false;
    return Tools->KeyPress(Key, Shift);
}
//----------------------------------------------------

void TUI::MousePress(TShiftState Shift, int X, int Y)
{
    if (!m_bReady)
        return;
    if (m_MouseCaptured)
        return;

    bMouseInUse  = true;

    m_ShiftState = Shift;

    // camera activate
    if (!Camera.MoveStart(m_ShiftState))
    {
        if (Tools->Pick(Shift))
            return;
        if (!m_MouseCaptured)
        {
            if (Tools->HiddenMode())
            {
                IR_GetMousePosScreen(m_StartCpH);
                m_DeltaCpH.set(0, 0);
            }
            else
            {
                m_CurrentCp = GetRenderMousePosition();
                m_StartCp   = m_CurrentCp;
                Camera.MouseRayFromPoint(m_CurrentRStart, m_CurrentRDir, m_CurrentCp);
                m_StartRStart = m_CurrentRStart;
                m_StartRDir   = m_CurrentRDir;
            }

            if (Tools->MouseStart(m_ShiftState))
            {
                if (Tools->HiddenMode())
                    ShowCursor(FALSE);
                m_MouseCaptured = true;
            }
        }
    }
    RedrawScene();
}

void TUI::MouseRelease(TShiftState Shift, int X, int Y)
{
    if (!m_bReady)
        return;

    m_ShiftState = Shift;

    if (Camera.IsMoving())
    {
        if (Camera.MoveEnd(m_ShiftState))
            bMouseInUse = false;
    }
    else
    {
        bMouseInUse = false;
        if (m_MouseCaptured)
        {
            if (!Tools->HiddenMode())
            {
                m_CurrentCp = GetRenderMousePosition();
                Camera.MouseRayFromPoint(m_CurrentRStart, m_CurrentRDir, m_CurrentCp);
            }
            bool bIsHiddenMode = Tools->HiddenMode();
            if (Tools->MouseEnd(m_ShiftState))
            {
                if (bIsHiddenMode)
                {
                    SetCursorPos(m_StartCpH.x, m_StartCpH.y);
                    ShowCursor(TRUE);
                }
                m_MouseCaptured = false;
            }
        }
    }
    // update tools (change action)
    Tools->OnFrame();
    RedrawScene();
}
//----------------------------------------------------
void TUI::MouseMove(TShiftState Shift, int X, int Y)
{
    if (!m_bReady)
        return;
    m_ShiftState = Shift;
}
//----------------------------------------------------
void TUI::IR_OnMouseMove(int x, int y)
{
    if (!m_bReady)
        return;
    bool bRayUpdated = false;

    if (!Camera.Process(m_ShiftState, x, y))
    {
        if (m_MouseCaptured || m_MouseMultiClickCaptured)
        {
            if (Tools->HiddenMode())
            {
                m_DeltaCpH.set(x, y);
                if (m_DeltaCpH.x || m_DeltaCpH.y)
                {
                    Tools->MouseMove(m_ShiftState);
                }
            }
            else
            {
                m_CurrentCp = GetRenderMousePosition();
                Camera.MouseRayFromPoint(m_CurrentRStart, m_CurrentRDir, m_CurrentCp);
                Tools->MouseMove(m_ShiftState);
            }
            RedrawScene();
            bRayUpdated = true;
        }
    }
    if (!bRayUpdated)
    {
        m_CurrentCp = GetRenderMousePosition();
        Camera.MouseRayFromPoint(m_CurrentRStart, m_CurrentRDir, m_CurrentCp);
    }
    // Out cursor pos
    OutUICursorPos();
}
//---------------------------------------------------------------------------

void TUI::OnAppActivate()
{
    m_bAppActive = true;
    if (!m_bReady)
        return;
    if (pInput)
    {
        m_ShiftState = ssNone;
        // AXR already dispatches activation to input and frame listeners.
    }
}
//---------------------------------------------------------------------------

void TUI::OnAppDeactivate()
{
    m_bAppActive = false;
    if (!m_bReady)
        return;
    if (pInput)
    {
        m_ShiftState = ssNone;
    }
    HideHint();
}
//---------------------------------------------------------------------------

void TUI::ShowObjectHint()
{
    if (!EPrefs || !EPrefs->object_flags.is(epoShowHint) || Camera.IsMoving() || m_MouseCaptured || !m_bAppActive)
        return;
    SStringVec Lines;
    Tools->OnShowHint(Lines);
    if (!ShowHint(Lines))
        HideHint();
}

bool TUI::ShowHint(const SStringVec& Lines)
{
    m_bHintShowing = !Lines.empty();
    if (m_bHintShowing)
    {
        ImGui::BeginTooltip();
        for (const auto& Line : Lines)
            ImGui::TextUnformatted(Line.c_str());
        ImGui::EndTooltip();
    }
    return m_bHintShowing;
}

void TUI::ShowHint(const xr_string& Text)
{
    SStringVec Lines;
    Lines.push_back(Text);
    Tools->OnShowHint(Lines);
    ShowHint(Lines);
}

void TUI::HideHint()
{
    VERIFY(m_bReady);
    m_bHintShowing = false;
}

SPBItem* TUI::ProgressStart(float max_val, LPCSTR text)
{
    VERIFY(m_bReady);
    SPBItem* item = xr_new<SPBItem>(text, "", max_val);
    m_ProgressItems.push_back(item);
    ELog.Msg(mtInformation, "%s", text);
    ProgressDraw();
    return item;
}
void TUI::ProgressEnd(SPBItem*& pbi)
{
    VERIFY(m_bReady);
    if (pbi)
    {
        PBVecIt it = std::find(m_ProgressItems.begin(), m_ProgressItems.end(), pbi);
        VERIFY(it != m_ProgressItems.end());
        m_ProgressItems.erase(it);
        xr_delete(pbi);
        ProgressDraw();
    }
}

void TUI::ProgressDraw()
{
    SPBItem* pbi = UI->ProgressLast();
    if (pbi)
    {
        xr_string txt;
        float     p, m;
        pbi->GetInfo(txt, p, m);
        // progress
        int        val = fis_zero(m) ? 0 : (int)((p / m) * 100);
        if (val != pbi->LastPercent)
        {
            Msg("* [%d%%] %s", val, txt.c_str());
            pbi->LastPercent = val;
        }
    }
}


void SPBItem::GetInfo(xr_string& txt, float& p, float& m)
{
    if (info.size())
        txt = xr_string(text.c_str()) + " (" + info.c_str() + ")";
    else
        txt = text.c_str();
    p = progress;
    m = max;
}
void SPBItem::Inc(LPCSTR info, bool bWarn)
{
    Info(info, bWarn);
    Update(progress + 1.f);
}
void SPBItem::Update(float val)
{
    progress = val;
    UI->ProgressDraw();
}
void SPBItem::Info(LPCSTR text, bool bWarn)
{
    if (text && text[0])
    {
        info = text;
        xr_string txt;
        float     p, m;
        GetInfo(txt, p, m);
        ELog.Msg(bWarn ? mtError : mtInformation, "%s", txt.c_str());
        UI->ProgressDraw();
    }
}

void TUI::ClearCommands()
{
    ::ClearCommands();
}

void TUI::RealResetUI()
{
    m_Flags.set(flResetUI, FALSE);
    string_path ini_path;
    if (FS.exist(ini_path, "$server_data_root$", UI->EditorName(), "_imgui_default.ini"))
    {
        UI->Resize(1280, 800);
        ImGui::LoadIniSettingsFromDisk(ini_path);
    }
}

void TUI::OnStats(CGameFont* font) {}

bool TUI::ApplyShortCut(DWORD Key, TShiftState Shift)
{
    VERIFY(m_bReady);

    if (ApplyGlobalShortCut(Key, Shift))
        return true;

    if (Key == VK_ESCAPE)
    {
        ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
        return true;
    }

    xr_shortcut SC;
    SC.key = static_cast<u8>(Key);
    SC.ext.assign(u8((Shift & ssShift ? xr_shortcut::flShift : 0) | (Shift & ssCtrl ? xr_shortcut::flCtrl : 0) | (Shift & ssAlt ? xr_shortcut::flAlt : 0)));
    SESubCommand* SUB = FindCommandByShortcut(SC);

    if (!SUB || SUB->parent->global_shortcut)
        return false;

    return ExecCommand(SC);
}
//---------------------------------------------------------------------------

bool TUI::ApplyGlobalShortCut(DWORD Key, TShiftState Shift)
{
    VERIFY(m_bReady);

    xr_shortcut SC;
    SC.key = static_cast<u8>(Key);
    SC.ext.assign(u8((Shift & ssShift ? xr_shortcut::flShift : 0) | (Shift & ssCtrl ? xr_shortcut::flCtrl : 0) | (Shift & ssAlt ? xr_shortcut::flAlt : 0)));

    if (UIKeyPressForm::SetResult(SC))
        return true;
    if (Key == VK_OEM_3)
    {
        ExecCommand(COMMAND_RENDER_FOCUS);
        return true;
    }

    SESubCommand* SUB = FindCommandByShortcut(SC);

    if (!SUB || !SUB->parent->global_shortcut)
        return false;

    return ExecCommand(SUB->parent->idx, SUB->p0, SUB->p1);
}
//---------------------------------------------------------------------------
