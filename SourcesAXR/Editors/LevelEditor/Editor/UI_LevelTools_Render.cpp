// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/UI_LevelTools.cpp
#include "UI_LevelTools.h"
#include "../UI/UIEditLibrary.h"
#include <commdlg.h>
#pragma comment(lib, "comdlg32.lib")
#include "../../xrECore/Editor/UIWeatherPropForm.h"
#include "Entry/StaticObject/SceneObject.h"
#include "Entry/Shape/EShape.h"
#include "Entry/Glow/glow.h"
#include "Entry/Spawn/SpawnPoint.h"
#include "Entry/Group/GroupObject.h"
#include "Entry/Sector/sector.h"
#include "Entry/Portal/portal.h"
#include "Entry/Light/ELight.h"
#include "Tools/Light/ESceneLightTools.h"
#include "Tools/Details/ESceneDOTools.h"
#include "Entry/WayPoint/WayPoint.h"
#include "Tools/FogVolume/ESceneFogVolumeTools.h"
#include "Entry/Particles/EParticlesObject.h"
#include "Entry/Sound/ESound_Source.h"
#include "Entry/Sound/ESound_Environment.h"
#include "Tools/Glow/ESceneGlowTools.h"
#include "Tools/StaticObject/ESceneObjectTools.h"
#include "../UI/ObjectList/UIObjectList.h"
#include "../../xrEProps/stdafx.h"
#include "UI_LevelMain.h"
#include "Utils/Cursor3D.h"
#include "../Scene/Scene.h"
#include "../Scene/LEPhysics.h"
#include "../../xrECore/Editor/pick_defs.h"
#include "../../../xrEngine/device.h"
#include "../../../xrSound/Sound.h"
#pragma push_macro("DLL_API")
#undef DLL_API
#define DLL_API
#include "../../../xrEngine/EngineAPI.h"
#pragma pop_macro("DLL_API")
#include "../../../xrEngine/EventAPI.h"
#include "../../../xrEngine/IGame_Level.h"
#include "../../../xrEngine/XR_IOConsole.h"
#include "../../../xrEngine/x_ray.h"
#include "../../../xrEngine/SDKMode.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

CLevelTool* LTools = nullptr;
TShiftState ssRBOnly;

void RetrieveSceneObjPointAndNormal(Fvector&, Fvector*, const SRayPickInfo&, int);

CLevelTool::CLevelTool(EScene& Level) : inherited(Level.GetMaterials()), Scene(Level)
{
    fFogness   = 0.9f;
    dwFogColor = 0xffffffff;
    m_Flags.zero();
    m_ToolForm = nullptr;
    pCurTool = nullptr;
    pObjectListForm = nullptr;
    target = OBJCLASS_DUMMY;
    sub_target = -1;
    LTools = this;
    Tools = this;
}

CLevelTool::~CLevelTool()
{
    if (m_GameProcess.hProcess)
        CloseHandle(m_GameProcess.hProcess);
    if (Tools == this)
        Tools = nullptr;
    if (LTools == this)
        LTools = nullptr;
}

void CLevelTool::RunXrLC()
{
    if (!Run(CompileLevel, *Scene.m_LevelOp.m_FNLevelPath))
        ELog.Msg(mtError, "! Cannot start xrLC");
}

void CLevelTool::RunXrDO()
{
    if (!Run(DetailLighting, *Scene.m_LevelOp.m_FNLevelPath))
        ELog.Msg(mtError, "! Cannot start xrDO_Light");
}

void CLevelTool::RunXrAI_Spawn(bool CurrentLevel, LPCSTR Output)
{
    if (!Run(BuildSpawn, CurrentLevel ? *Scene.m_LevelOp.m_FNLevelPath : "-all_levels", Output))
        ELog.Msg(mtError, "! Cannot start xrAI spawn build");
}

void CLevelTool::RunXrAI_AIMap(bool Draft)
{
    if (!Run(Draft ? DraftAI : BuildAI, *Scene.m_LevelOp.m_FNLevelPath))
        ELog.Msg(mtError, "! Cannot start xrAI navigation build");
}

void CLevelTool::RunXrAI_Verify()
{
    if (!Run(VerifyAI, *Scene.m_LevelOp.m_FNLevelPath))
        ELog.Msg(mtError, "! Cannot start xrAI verification");
}

void CLevelTool::RunFontGenerator(int Height, bool Legacy)
{
    char Font[MAX_PATH] = {}, Output[MAX_PATH] = {};
    OPENFILENAMEA Dialog = {};
    Dialog.lStructSize = sizeof(Dialog);
    Dialog.hwndOwner = Device.m_hWnd;
    Dialog.lpstrFilter = "Font (*.ttf;*.otf)\0*.ttf;*.otf\0";
    Dialog.lpstrFile = Font;
    Dialog.nMaxFile = sizeof(Font);
    Dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameA(&Dialog))
        return;
    Dialog.lpstrFile = Output;
    Dialog.lpstrFilter = "Atlas base name\0*.*\0";
    Dialog.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameA(&Dialog))
        return;
    const char* Suffixes[] = {"_800.ini", "_800.dds", "_1024.ini", "_1024.dds", "_1600.ini", "_1600.dds"};
    for (auto Suffix : Suffixes)
    {
        if (GetFileAttributesA((xr_string(Output) + Suffix).c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Replace existing font atlases?") != mrYes)
                return;
            break;
        }
    }
    if (!GenerateFont(Font, Output, Height, Legacy))
        ELog.Msg(mtError, "! Cannot start xrFontGenerate");
}

bool CLevelTool::BuildPlaySpawn(bool InEditor)
{
    if (PendingPlay != PlayRequest::None || !Run(BuildSpawn, *Scene.m_LevelOp.m_FNLevelPath, "editor"))
        return false;
    PendingPlay = InEditor ? PlayRequest::Editor : PlayRequest::PC;
    return true;
}

void CLevelTool::FinishPlayBuild()
{
    if (IsCompilerRunning() || PendingPlay == PlayRequest::None)
        return;
    const auto Request = PendingPlay;
    PendingPlay = PlayRequest::None;
    if (BuildResult() != ERROR_SUCCESS)
        return;
    string_path File;
    FS.update_path(File, "$sdk_library$", "spawns\\editor.spawn");
    WIN32_FILE_ATTRIBUTE_DATA Info = {};
    if (!GetFileAttributesExA(File, GetFileExInfoStandard, &Info) || (!Info.nFileSizeLow && !Info.nFileSizeHigh))
    {
        ELog.Msg(mtError, "! Missing editor.spawn after build");
        return;
    }
    if (Request == PlayRequest::PC)
    {
        const xr_string Args = xr_string("-sdk_play \"") + FS.get_path("$sdk_library$")->m_Path +
            ".\" -nogameintro -noprefetch -start server(editor/single/alife/new) client(localhost)";
        RunGame(Args.c_str());
        return;
    }
    if (!pApp->BeginSDKLevelPlay(FS.get_path("$sdk_library$")->m_Path, xrGameManager::GetGame() == EGame::SHOC))
    {
        ELog.Msg(mtError, "! Cannot mount SDK play data");
        return;
    }
}

void CLevelTool::RunGame(const char* Params)
{
    if (IsGameRunning() || IsCompilerRunning())
        return;
    string_path Engine;
    DWORD Count = GetModuleFileNameA(nullptr, Engine, sizeof(Engine));
    if (!Count || Count >= sizeof(Engine))
        return;

    // AXR chooses the game from the settings under the selected file system.
    // Keep its -fsltx only. Never propagate the SDK mode to the child.
    xr_string Command = xr_string("\"") + Engine + "\" ";
    string_path FSName = {};
    if (SDKArgument(L"-fsltx", FSName, sizeof(FSName)) && *FSName)
        Command += xr_string("-fsltx \"") + FSName + "\" ";
    Command += Params;
    STARTUPINFOA Startup = {};
    Startup.cb = sizeof(Startup);
    if (!CreateProcessA(Engine, &Command[0], nullptr, nullptr, FALSE, 0, nullptr,
        Core.WorkingPath, &Startup, &m_GameProcess))
    {
        ELog.Msg(mtError, "! Cannot start AXR, error %lu", GetLastError());
        m_GameProcess = {};
        return;
    }
    CloseHandle(m_GameProcess.hThread);
    m_GameProcess.hThread = nullptr;
}

bool CLevelTool::OnCreate()
{
    if (!inherited::OnCreate())
        return false;
    ssRBOnly = ssRight;
    m_Props->SetModifiedEvent(TOnCloseEvent(this, &CLevelTool::OnPropsModified));
    m_WorldProps->SetModifiedEvent(TOnCloseEvent(this, &CLevelTool::OnPropsModified));
    Scene.CreateSceneTools();
    UIWeatherPropForm::Restore();
    if (!Scene.GetOTool(OBJCLASS_SCENEOBJECT))
    {
        OnDestroy();
        return false;
    }
    Scene.RestoreSceneObjects.bind(this, &CLevelTool::RestoreSceneObjects);
    Scene.CommitSceneObjects.bind(this, &CLevelTool::CommitSceneObjects);
    Scene.PickSceneObject.bind(this, &CLevelTool::PickSceneObject);
    RestoreSceneObjects();
    if (!InitializeLayers(false))
    {
        OnDestroy();
        return false;
    }
    Scene.MarkLoaded();
    if (!ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT))
    {
        OnDestroy();
        return false;
    }
    return true;
}

template<class Entry, class Parts>
static void RestoreObjects(ESceneCustomOTool& Tool, Parts& Layers)
{
    Tool.ESceneCustomOTool::Clear(false);
    if (!Tool.IsEnabled())
        return;
    for (u32 Part = 0; Part < Layers.PartCount(); ++Part)
        for (const auto& Data : Layers.Part(Part).Items())
        {
            auto Object = static_cast<Entry*>(Tool.CreateObject(nullptr, *Data.Name));
            Object->Bind(Data, int(Part));
            Tool._AppendObject(Object);
        }
}

template<class Entry, class Parts>
static void CaptureObjects(ESceneCustomOTool& Tool, Parts& Layers)
{
    if (!Tool.IsEnabled() || !Tool.IsEditable())
        return;
    for (u32 Index = 0; Index < Layers.PartCount(); ++Index)
    {
        auto& Layer = Layers.Part(Index);
        if (!Layer.Available())
            continue;
        Layer.Items().clear();
        for (auto Object : Tool.GetObjects())
            if (Object->save_id == int(Index) && !Object->IsDeleted() && !Object->GetOwner())
                static_cast<Entry*>(Object)->Capture(Layer.Items().emplace_back());
        Layer.Modified();
    }
}

// The Level Editor owns live objects. Scene snapshots retain the source part and
// untouched fields, including data from other versions of the level compiler.
void CLevelTool::RestoreSceneObjects()
{
    g_scene_physics.DestroyAll();
    auto Tool = Scene.GetOTool(OBJCLASS_SCENEOBJECT);
    m_Props->ClearProperties();
    m_Props->setModified(FALSE);
    // Release links in reverse dependency order before replacing the editable meshes.
    for (auto Class : {OBJCLASS_PORTAL, OBJCLASS_SECTOR})
        if (auto Layer = Scene.GetOTool(Class))
            Layer->ESceneCustomOTool::Clear(false);
    xr_set<xr_string> Snaps;
    for (auto Object : Scene.m_ESO_SnapObjects)
        Snaps.insert(Object->GetName());
    Scene.ClearSnapList(false);
    Tool->ESceneCustomOTool::Clear(false);
    for (const auto& Item : Scene.Instances)
    {
        auto Object = static_cast<CSceneObject*>(Tool->CreateObject(nullptr, *Item.Name));
        Object->Bind(Item);
        if (Item.Source.size())
        {
            LPCSTR Extension = strext(*Item.Source);
            if (Extension && !strnicmp(Extension, ".part", 5))
                Object->save_id = atoi(Extension + 5);
        }
        Tool->_AppendObject(Object);
        if (Snaps.count(Object->GetName()))
            Scene.m_ESO_SnapObjects.push_back(Object);
    }
    if (auto Shapes = Scene.GetOTool(OBJCLASS_SHAPE))
        RestoreObjects<CEditShape>(*Shapes, Scene.Shapes);
    if (auto Spawns = Scene.GetOTool(OBJCLASS_SPAWNPOINT))
        RestoreObjects<CSpawnPoint>(*Spawns, Scene.Spawns);
    if (auto Lights = static_cast<ESceneLightTool*>(Scene.GetOTool(OBJCLASS_LIGHT)))
    {
        Lights->BindSettings(Scene.Lights);
        RestoreObjects<CLight>(*Lights, Scene.Lights);
    }
    if (auto Routes = Scene.GetOTool(OBJCLASS_WAY))
        RestoreObjects<CWayObject>(*Routes, Scene.Routes);
    if (auto Fog = Scene.GetOTool(OBJCLASS_FOG_VOL))
        RestoreObjects<EFogVolume>(*Fog, Scene.Fog);
    if (auto Effects = Scene.GetOTool(OBJCLASS_PS))
        RestoreObjects<EParticlesObject>(*Effects, Scene.Effects);
    if (auto Sources = Scene.GetOTool(OBJCLASS_SOUND_SRC))
        RestoreObjects<ESoundSource>(*Sources, Scene.Sources);
    if (auto Zones = Scene.GetOTool(OBJCLASS_SOUND_ENV))
        RestoreObjects<ESoundEnvironment>(*Zones, Scene.Zones);
    if (auto Glows = static_cast<ESceneGlowTool*>(Scene.GetOTool(OBJCLASS_GLOW)))
    {
        RestoreObjects<CGlow>(*Glows, Scene.Glows);
        Glows->Options().assign(Scene.Glows.Flags());
    }
    if (auto Groups = Scene.GetOTool(OBJCLASS_GROUP))
        RestoreObjects<CGroupObject>(*Groups, Scene.Groups);
    RestoreSectors();
    if (auto Details = Scene.GetTool(OBJCLASS_DO))
    {
        Details->Clear(false);
        if (Details->IsEnabled() && Scene.Details.Available() &&
            !Scene.Details.Restore([&](IReader& Stream) { return Details->LoadStream(Stream); }))
        {
            Details->Clear(false);
            Msg("! Could not restore detail_object.part, preserving its source data");
        }
        Details->SetChanged(FALSE);
    }
    if (auto Navigation = Scene.GetTool(OBJCLASS_AIMAP))
    {
        Navigation->Clear(false);
        if (Navigation->IsEnabled() && Scene.AIMap.Available() &&
            !Scene.AIMap.Restore([&](IReader& Stream) { return Navigation->LoadStream(Stream); }))
            Msg("! AI map: cannot restore navigation for this scene");
    }
    if (auto ToolWM = Scene.GetTool(OBJCLASS_WM))
    {
        ToolWM->Clear(false);
        if (ToolWM->IsEnabled() && Scene.Wallmarks.Available() &&
            !Scene.Wallmarks.Restore([&](IReader& Stream) { return ToolWM->LoadStream(Stream); }))
            Msg("! Could not load wallmark.part");
    }
    SoundManager.RefreshEnvGeometry();
    UIObjectList::Refresh();
    UpdateProperties(FALSE);
    UI->RedrawScene();
}

void CLevelTool::RestoreSectors()
{
    if (auto Sectors = Scene.GetOTool(OBJCLASS_SECTOR))
        RestoreObjects<CSector>(*Sectors, Scene.Sectors);
    if (auto Portals = Scene.GetOTool(OBJCLASS_PORTAL))
        RestoreObjects<CPortal>(*Portals, Scene.Portals);
}

void CLevelTool::CommitSceneObjects()
{
    if (auto Details = Scene.GetTool(OBJCLASS_DO); Details && Details->IsEnabled() && Details->IsEditable() && Scene.Details.Available() && Details->IsChanged())
    {
        CMemoryWriter Body;
        Details->SaveStream(Body);
        IReader Check(Body.pointer(), Body.size());
        if (ValidateDetailPart(Check))
        {
            Scene.Details.Modified(Body);
            Details->SetChanged(FALSE);
        }
        else
            Msg("! Detail Objects: refused invalid slot data");
    }
    if (auto Navigation = Scene.GetTool(OBJCLASS_AIMAP); Navigation && Navigation->IsEnabled() && Navigation->IsEditable() && Scene.AIMap.Available() && Navigation->IsChanged())
    {
        CMemoryWriter Body;
        Navigation->SaveStream(Body);
        if (Scene.AIMap.Commit(Body))
            Navigation->SetChanged(FALSE);
        else
            Msg("! AI map: refused invalid navigation data");
    }
    if (auto ToolWM = Scene.GetTool(OBJCLASS_WM); ToolWM && ToolWM->IsEnabled() && ToolWM->IsEditable() && Scene.Wallmarks.Available() && ToolWM->IsChanged())
    {
        CMemoryWriter Body;
        ToolWM->SaveStream(Body);
        IReader Check(Body.pointer(), int(Body.size()));
        if (ValidateWallmarkPart(Check))
        {
            Scene.Wallmarks.Modified(Body);
            ToolWM->SetChanged(FALSE);
        }
        else
            Msg("! Wallmarks: refused invalid layer data");
    }
    const auto& Objects = Scene.ListObj(OBJCLASS_SCENEOBJECT);
    Scene.Instances.clear();
    Scene.Instances.reserve(Objects.size());
    for (auto Entry : Objects)
    {
        auto Object = static_cast<CSceneObject*>(Entry);
        if (Object->IsDeleted() || Object->GetOwner())
            continue;
        const auto& Item = Object->Capture();
        if (Item.Template == u32(-1))
        {
            if (!Item.Source.size() && !Scene.SavedParts.empty())
                Object->Placement.Source = Scene.SavedParts.begin()->first.c_str();
            Object->Placement.Template = u32(Scene.Templates.size());
            Scene.Templates.push_back({ Item, {} });
        }
        Scene.Instances.push_back(Item);
    }
    if (auto Shapes = Scene.GetOTool(OBJCLASS_SHAPE))
        CaptureObjects<CEditShape>(*Shapes, Scene.Shapes);
    if (auto Spawns = Scene.GetOTool(OBJCLASS_SPAWNPOINT))
        CaptureObjects<CSpawnPoint>(*Spawns, Scene.Spawns);
    if (auto Sectors = Scene.GetOTool(OBJCLASS_SECTOR))
        CaptureObjects<CSector>(*Sectors, Scene.Sectors);
    if (auto Groups = Scene.GetOTool(OBJCLASS_GROUP))
        CaptureObjects<CGroupObject>(*Groups, Scene.Groups);
    if (auto Portals = Scene.GetOTool(OBJCLASS_PORTAL))
        CaptureObjects<CPortal>(*Portals, Scene.Portals);
    if (auto Lights = static_cast<ESceneLightTool*>(Scene.GetOTool(OBJCLASS_LIGHT)))
    {
        if (Lights->IsEnabled() && Lights->IsEditable())
            Lights->CaptureSettings(Scene.Lights);
        CaptureObjects<CLight>(*Lights, Scene.Lights);
    }
    if (auto Routes = Scene.GetOTool(OBJCLASS_WAY))
        CaptureObjects<CWayObject>(*Routes, Scene.Routes);
    if (auto Fog = Scene.GetOTool(OBJCLASS_FOG_VOL))
        CaptureObjects<EFogVolume>(*Fog, Scene.Fog);
    if (auto Effects = Scene.GetOTool(OBJCLASS_PS))
        CaptureObjects<EParticlesObject>(*Effects, Scene.Effects);
    if (auto Sources = Scene.GetOTool(OBJCLASS_SOUND_SRC))
        CaptureObjects<ESoundSource>(*Sources, Scene.Sources);
    if (auto Zones = Scene.GetOTool(OBJCLASS_SOUND_ENV))
        CaptureObjects<ESoundEnvironment>(*Zones, Scene.Zones);
    if (auto Glows = static_cast<ESceneGlowTool*>(Scene.GetOTool(OBJCLASS_GLOW)))
    {
        if (Glows->IsEnabled() && Glows->IsEditable())
            Scene.Glows.Flags() = Glows->Options().get();
        CaptureObjects<CGlow>(*Glows, Scene.Glows);
    }
}

bool CLevelTool::PickSceneObject(float& Range, const Fvector& Start, const Fvector& Direction, SRayPickInfo* Info)
{
    auto Tool = Scene.GetOTool(OBJCLASS_SCENEOBJECT);
    CCustomObject* Object = nullptr;
    return Tool && Tool->IsEnabled() && Tool->IsVisible() && Tool->RayPick(Object, Range, Start, Direction, Info);
}

void CLevelTool::OnPropsModified()
{
    Scene.UndoSave();
    UI->RedrawScene();
}

void CLevelTool::RealUpdateProperties()
{
    if (m_WorldProps->IsModified() || m_Props->IsModified())
        Scene.UndoSave();
    m_WorldProps->ClearProperties();
    m_Props->ClearProperties();
    {

        PropItemVec items;

        // scene common props
        Scene.FillProp("", items, CurrentClassID());

        m_WorldProps->AssignItems(items);
    }
    {
        PropItemVec items;
        Scene.FillPropObjects("", items, CurrentClassID());
        m_Props->AssignItems(items);
    }

    if (!m_Props->IsClosed())
        m_Props->SetFocusOnMe();

    m_Flags.set(flUpdateProperties, FALSE);
    m_Props->setModified(FALSE);
    m_WorldProps->setModified(FALSE);
}

void CLevelTool::RefreshProperties()
{
    m_Flags.set(flUpdateProperties, TRUE);
}

bool CLevelTool::IsModified()
{
    return Scene.IsModified();
}

bool EScene::IfModified()
{
    if (TUI::SessionClose == TUI::ShuttingDown)
        return true;
    if (locked())
    {
        ELog.DlgMsg(mtError, "& Scene sharing violation");
        return false;
    }
    if (!IsModified())
        return true;
    int Answer = ELog.DlgMsg(mtConfirmation, mbYes | mbNo | mbCancel,
        "& The scene has been modified. Do you want to save your changes?");
    if (Answer == mrYes)
        return ExecCommand(COMMAND_SAVE) && !IsModified();
    // Keep dirty state until the requested operation actually succeeds.
    return Answer == mrNo;
}

bool CLevelTool::IfModified()
{
    return Scene.IfModified();
}

void CLevelTool::Modified()
{
    Scene.UndoSave();
}

void CLevelTool::OnDeviceCreate()
{
    for (auto It = Scene.FirstTool(); It != Scene.LastTool(); ++It)
        It->second->OnDeviceCreate();
}

void CLevelTool::OnDeviceDestroy()
{
    for (auto It = Scene.FirstTool(); It != Scene.LastTool(); ++It)
        It->second->OnDeviceDestroy();
}

bool CLevelTool::UpdateCamera()
{
    if (!g_pGameLevel)
        return false;
    g_pGameLevel->ApplyCamera();
    return true;
}

LPCSTR CLevelTool::GetInfo()
{
    static string64 Selection;
    xr_sprintf(Selection, " Sel: %d", Scene.SelectionCount(true, CurrentClassID()));
    return Selection;
}

bool CLevelTool::GetSelectionPosition(Fmatrix& result)
{
    if (pCurTool)
    {
        Fvector center;
        Fbox    BB;
        BB.invalidate();
        //    	pCurTool->GetBBox	(BB, true);

        const CCustomObject* object = pCurTool->LastSelected();
        if (!object)
            return false;

        if (!const_cast<CCustomObject*>(object)->GetBox(BB))
            return false;

        BB.getcenter(center);
        center.y = BB.max.y;

        Fvector2 pt_ss;
        pt_ss.set(10000, -10000);
        Fvector pt_ss_3d;
        BB.setb(center, Fvector().set(1.0f, 1.0f, 1.0f));
        for (int k = 0; k < 8; ++k)
        {
            Fvector pt;
            BB.getpoint(k, pt);
            Device.mFullTransform.transform(pt_ss_3d, pt);

            pt_ss.x = _min(pt_ss.x, pt_ss_3d.y);
            pt_ss.y = _max(pt_ss.y, pt_ss_3d.y);
        }

        float r_bb_ss = pt_ss.y - pt_ss.x;
        clamp(r_bb_ss, EPS_S, 0.10f);
        float des_radius = 0.2f;
        float csale      = des_radius / r_bb_ss;

        result.scale(csale, csale, csale);
        result.c = center;
        return true;
    }
    else
        return false;
}

void CLevelTool::RenderRespawn(const CEditableObject& Model, const Fmatrix& Transform)
{
    if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
        static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode),
        UI->ViewFlags.is(rsRenderTextures), UI->ViewFlags.is(rsFilterLinear)))
    {
        Model.Render(Graphics, Transform);
        Graphics.End();
    }
}

bool CLevelTool::RenderGameScene()
{
    const auto Commands = UI->GetViewportCommands();
    if (!Commands || !Commands->RenderScene)
        return false;

    xr_vector<xrSDKSceneInstance> Models;
    xr_vector<IRender_Light*> Lights;
    const auto Gather = [&](const auto& Self, CCustomObject* Object) -> void
    {
        if (!Object->Visible() || Object->IsDeleted())
            return;
        if (Object->FClassID == OBJCLASS_SCENEOBJECT)
        {
            auto Mesh = static_cast<CSceneObject*>(Object);
            if (auto Visual = Mesh->GameVisual())
                Models.push_back({Visual, &Mesh->_Transform()._11});
        }
        else if (Object->FClassID == OBJCLASS_GROUP)
        {
            ObjectList Children;
            static_cast<CGroupObject*>(Object)->GetObjects(Children);
            for (auto Child : Children)
                Self(Self, Child);
        }
        else if (Object->FClassID == OBJCLASS_SPAWNPOINT)
        {
            const Fmatrix* Transform;
            if (auto Visual = static_cast<CSpawnPoint*>(Object)->GameVisual(Transform))
                Models.push_back({Visual, &Transform->_11});
        }
        else if (Object->FClassID == OBJCLASS_PS)
        {
            if (auto Visual = static_cast<EParticlesObject*>(Object)->GameVisual())
                Models.push_back({Visual, &Object->_Transform()._11});
        }
        else if (Object->FClassID == OBJCLASS_LIGHT)
        {
            auto Source = static_cast<CLight*>(Object);
            if (Source->m_Type != ELight::ltPoint && Source->m_Type != ELight::ltSpot)
                return;
            if (!Source->PreviewLight)
                Source->PreviewLight = ::Render->light_create();
            auto Light = Source->PreviewLight._get();
            const bool Spot = Source->m_Type == ELight::ltSpot;
            Light->set_type(Spot ? IRender_Light::SPOT : IRender_Light::POINT);
            Light->set_position(Source->_Transform().c);
            Light->set_rotation(Source->_Transform().k, Source->_Transform().i);
            Light->set_range(Source->m_Range);
            Light->set_shadow(!!Source->m_Flags.is(ELight::flCastShadow));
            Light->set_color(Source->m_Color.r * Source->m_Brightness,
                Source->m_Color.g * Source->m_Brightness, Source->m_Color.b * Source->m_Brightness);
            if (Spot)
            {
                Light->set_cone(Source->m_Cone);
                Light->set_texture(Source->m_FalloffTex.c_str());
            }
            Lights.push_back(Light);
        }
    };
    for (auto Class : {OBJCLASS_SCENEOBJECT, OBJCLASS_GROUP, OBJCLASS_SPAWNPOINT, OBJCLASS_PS, OBJCLASS_LIGHT})
    {
        auto Tool = Scene.GetOTool(Class);
        if (Tool && Tool->IsEnabled() && Tool->IsVisible())
            for (auto Object : Tool->GetObjects())
                if (!Object->GetOwner())
                    Gather(Gather, Object);
    }
    const auto Pick = [](const float* Origin, const float* Direction, float* Range, float* Normal)
    {
        Fvector Start = {Origin[0], Origin[1], Origin[2]};
        Fvector Ray = {Direction[0], Direction[1], Direction[2]};
        SRayPickInfo Hit;
        if (!LTools->Scene.RayPick(*Range, Start, Ray, &Hit))
            return false;
        if (Normal)
        {
            Fvector Point, FaceNormal;
            RetrieveSceneObjPointAndNormal(Point, &FaceNormal, Hit, FALSE);
            CopyMemory(Normal, &FaceNormal.x, sizeof(FaceNormal));
        }
        return true;
    };
    const bool Rendered = Commands->RenderScene({Models.data(), (u32)Models.size(), Lights.data(), (u32)Lights.size(), Pick});
    static const bool CheckGameImage = SDKArgument(L"-sdk_check_game_image") || SDKArgument(L"-sdk_check_level_play");
    if (CheckGameImage)
        Msg("* SDK R4 source frame: %s, %zu models, %zu lights", Rendered ? "OK" : "FAILED", Models.size(), Lights.size());
    return Rendered;
}

void CLevelTool::Render()
{
    const EEditorState State = UI->GetEState();
    if (State == esEditScene || State == esEditLightAnim || State == esEditLibrary)
    {
        u32 FogColor;
        float FogStart, FogEnd;
        GetCurrentFog(FogColor, FogStart, FogEnd);
        Graphics.SetFog(FogColor, FogStart, UI->ViewFlags.is(rsFog) ? FogEnd : FogStart, UI->ShadeMode == TUI::Flat);
        auto Lights = static_cast<ESceneLightTool*>(Scene.GetOTool(OBJCLASS_LIGHT));
        const bool LightVisible = Lights && Lights->IsEnabled() && Lights->IsVisible();
        const bool Library = State == esEditLibrary;
        SEditorLighting Preview;
        if (Library && UI->ViewFlags.is(rsLighting))
        {
            Preview.PrepareModel();
            Graphics.SetLighting(&Preview);
        }
        else if (LightVisible && UI->ViewFlags.is(rsLighting))
        {
            Lights->BeforeRender();
            Graphics.SetLighting(&Lights->Lighting);
        }
        auto Tool = Scene.GetOTool(OBJCLASS_SCENEOBJECT);
        auto Details = static_cast<EDetailManager*>(Scene.GetTool(OBJCLASS_DO));
        const bool DrawDetails = Details && Details->IsEnabled() && Details->IsVisible() && Details->DrawObjects();
        const bool DrawStatic = Tool && Tool->IsEnabled() && Tool->IsVisible();
        const bool GamePreview = UI->GamePreviewActive();
        if (GamePreview)
            RenderGameScene();
        if (Library || (!GamePreview && (DrawStatic || DrawDetails)))
        {
            const auto Draw = [this, Tool, Library, Details, DrawDetails, DrawStatic](CEditorRenderDevice::EFillMode Mode, bool Textured)
            {
                if (!Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
                    Mode, Textured, UI->ViewFlags.is(rsFilterLinear)))
                    return false;
                if (Library)
                {
                    const bool Rendered = UIEditLibrary::OnRender(Graphics);
                    return Graphics.End() && Rendered;
                }
                bool Complete = true;
                if (DrawStatic)
                    for (auto Object : Tool->GetObjects())
                        if (!static_cast<CSceneObject*>(Object)->RenderMesh(Graphics))
                            Complete = false;
                if (DrawDetails && !Details->Render(Graphics))
                    Complete = false;
                return Graphics.End() && Complete;
            };
            const auto Mode = static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode);
            if (Draw(Mode, UI->ViewFlags.is(rsRenderTextures)) &&
                Mode == CEditorRenderDevice::Solid && UI->ViewFlags.is(rsEdgedFaces))
                Draw(CEditorRenderDevice::Wireframe, false);
        }
        if (!Library && Tool && Tool->IsEnabled() && Tool->IsVisible())
        {
            for (auto Object : Tool->GetObjects())
                if (Object->Visible() && Object->Selected() && !Object->IsDeleted() && Object->IsRender())
                    Object->RenderRoot(1, false);
        }
        Graphics.SetLighting(nullptr);
        Graphics.SetFog(0, 0.f, 0.f);
        auto Sectors = Scene.GetOTool(OBJCLASS_SECTOR);
        if (Sectors && Sectors->IsEnabled() && Sectors->IsVisible() && !Sectors->GetObjects().empty() &&
            Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
                CEditorRenderDevice::Solid, false, false))
        {
            for (bool Transparent : {false, true})
                for (auto Object : Sectors->GetObjects())
                    if (Object->Visible() && !Object->IsDeleted() && Object->IsRender())
                        static_cast<CSector*>(Object)->DrawMeshes(Graphics, Transparent);
            Graphics.End();
            for (auto Object : Sectors->GetObjects())
                if (Object->Visible() && !Object->IsDeleted() && Object->IsRender())
                    Object->RenderRoot(2, false);
        }
        if (LightVisible)
            Lights->OnRenderRoot(1, true);
        if (auto Navigation = Scene.GetTool(OBJCLASS_AIMAP))
            if (Navigation->IsEnabled() && Navigation->IsVisible())
                Navigation->OnRenderRoot(1, false);
        if (Details && Details->IsEnabled() && Details->IsVisible())
        {
            Details->OnRenderRoot(1, false);
            if (Details->DrawBase())
            {
                // CCustom2DProjector::RenderNearer in HybridXRay. Only offset this pass.
                Fmatrix Projection = Device.mProject, Full;
                Projection._43 -= 0.001f;
                Full.mul(Projection, Device.mView);
                if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Full,
                    CEditorRenderDevice::Solid, true, UI->ViewFlags.is(rsFilterLinear)))
                {
                    Details->m_Base.Render(Graphics, Details->BlendBase());
                    Graphics.End();
                }
            }
        }
        if (auto Wallmarks = Scene.GetTool(OBJCLASS_WM))
            if (Wallmarks->IsEnabled())
                Wallmarks->OnRenderRoot(1, false);
        for (auto Class : {OBJCLASS_PS, OBJCLASS_SPAWNPOINT})
            if (auto Particles = Scene.GetOTool(Class); Particles && Particles->IsEnabled() && Particles->IsVisible())
                for (int Pass = 0; Pass < 4; ++Pass)
                    for (bool Transparent : {false, true})
                        for (auto Object : Particles->GetObjects())
                            if (Object->Visible() && !Object->IsDeleted() && Object->IsRender())
                                Object->RenderRoot(Pass, Transparent);
        for (bool Transparent : {false, true})
            for (auto Class : {OBJCLASS_SHAPE, OBJCLASS_GLOW, OBJCLASS_GROUP, OBJCLASS_PORTAL, OBJCLASS_LIGHT, OBJCLASS_WAY, OBJCLASS_FOG_VOL, OBJCLASS_SOUND_SRC, OBJCLASS_SOUND_ENV})
            {
                auto Layer = Scene.GetOTool(Class);
                if (!Layer || !Layer->IsEnabled() || !Layer->IsVisible())
                    continue;
                for (auto Object : Layer->GetObjects())
                    if (Object->Visible() && !Object->GetOwner() && !Object->IsDeleted() && Object->IsRender())
                        Object->RenderRoot(1, Transparent);
            }
    }
    RenderWeatherRain();
    LUI->m_Cursor->Render();
    inherited::Render();
}

bool CLevelTool::RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n)
{
    SRayPickInfo Hit;
    if (UI->GetEState() == esEditScene && Scene.RayPick(dist, start, dir, &Hit))
    {
        Fvector Point;
        RetrieveSceneObjPointAndNormal(Point, n, Hit, FALSE);
        if (pt)
            pt->set(Point);
        return true;
    }
    Fvector N = {0.f, -1.f, 0.f};
    Fvector P = {0.f, 0.f, 0.f};
    Fplane  PL;
    PL.build(P, N);
    float d;
    if (PL.intersectRayDist(start, dir, d) && d >= 0.f && (d <= dist))
    {
        dist = d;
        if (pt)
            pt->mad(start, dir, dist);
        if (n)
            n->set(N);
        return true;
    }
    else
        return false;
}
