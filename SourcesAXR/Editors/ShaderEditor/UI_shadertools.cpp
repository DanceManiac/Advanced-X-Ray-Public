// Roman-n/HybridXRay e9e52c53, ShaderEditor/UI_shadertools.cpp
//---------------------------------------------------------------------------

#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"


#include "../xrECore/Editor/EditObject.h"


//------------------------------------------------------------------------------
CShaderTool* STools = nullptr;
//------------------------------------------------------------------------------

CShaderTool::CShaderTool(xrGameMaterialLibraryEditors& Owner) : CToolCustom(Owner), Materials(Owner)
{
    m_Current      = 0;
    m_Items        = 0;
    m_ItemProps    = 0;
    m_PreviewProps = 0;
    fFogness       = 0.9f;
    dwFogColor     = 0xffffffff;
    m_Flags.zero();
}
//---------------------------------------------------------------------------

CShaderTool::~CShaderTool() {}
//---------------------------------------------------------------------------

void CShaderTool::OnChangeEditor(ISHPanel* tools)
{
    if (m_Current)
    {
        Document()->CaptureHistory(false);
        m_Current->OnDeactivate();
    }
    m_Current = tools;
    R_ASSERT(m_Current);
    m_Current->OnActivate();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    ExecCommand(COMMAND_UPDATE_CAPTION);
}
//---------------------------------------------------------------------------

bool CShaderTool::IfModified()
{
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        if (!it->second->IfModified())
            return false;
    return true;
}

bool CShaderTool::IsModified()
{
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        if (it->second->IsModified())
            return true;
    return false;
}

void CShaderTool::Modified()
{
    Current()->Modified();
}
//---------------------------------------------------------------------------

bool CShaderTool::OnCreate()
{
    // create props
    m_Items = xr_new<UIItemListForm>(); /*TItemList::CreateForm		("Items",				fraLeftBar->paItemList,
                              alClient,TItemList::ilEditMenu|TItemList::ilDragAllowed|TItemList::ilFolderStore);*/
    m_Items->SetOnItemFocusedEvent(TOnILItemFocused(this, &CShaderTool::OnItemFocused));
    m_Items->m_Flags.set(UIItemListForm::fMenuEdit, true);
    m_ItemProps    = xr_new<UIPropertiesForm>();   // TProperties::CreateForm	("Item Properties",
                                                   // fraLeftBar->paShaderProps,	alClient);
    m_PreviewProps = xr_new<UIPropertiesForm>();   //  	= TProperties::CreateForm	("Preview Properties",
                                                   //  fraLeftBar->paPreviewProps,	alClient);

    // create tools
    RegisterTools();

    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        if (!it->second->OnCreate())
        {
            OnDestroy();
            return false;
        }

    for (auto& Entry : m_Tools)
        if (Entry.first != aeMtlPair)
            Entry.second->CaptureHistory(true);
    OnChangeEditor(m_Current);
    return true;
}

void CShaderTool::OnDestroy()
{
    // destroy props
    xr_delete(m_PreviewProps);
    xr_delete(m_ItemProps);
    xr_delete(m_Items);

    //
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        it->second->OnDestroy();

    m_Current = nullptr;
    UnregisterTools();
}



void CShaderTool::RenderEnvironment()
{
    /*    if (psDeviceFlags.is(rsEnvironment)){
            g_pGamePersistent->Environment().RenderSky	();
            g_pGamePersistent->Environment().RenderClouds	();
        }
    */
}

void CShaderTool::Render()
{
    PrepareLighting();
    Current()->OnRender();
    Graphics.SetLighting(nullptr);
    //    if (psDeviceFlags.is(rsEnvironment)) g_pGamePersistent->Environment().RenderLast	();
    inherited::Render();
}

void CShaderTool::OnFrame()
{
    if (m_Flags.is(flRefreshList))
        RealUpdateList();
    if (m_Flags.is(flRefreshProps))
        RealUpdateProperties();
    Current()->OnFrame();
    if (Document()->History.Pending && !ImGui::IsMouseDown(0))
        Document()->CaptureHistory(false);
}

void CShaderTool::ZoomObject(BOOL bOnlySel)
{
    Current()->ZoomObject(bOnlySel);
}

void CShaderTool::PrepareLighting()
{
    Lighting.Ambient.set(0.f, 0.f, 0.f, 1.f);
    Fvector Direction;
    Direction.set(1.f, -1.f, 1.f).normalize();
    Lighting.SunDirection.set(Direction.x, Direction.y, Direction.z, 0.f);
    Lighting.SunColor.set(1.f, 1.f, 1.f, 1.f);
    Lighting.Local.clear();
    Lighting.AddDirectional(-1.f, -1.f, -1.f, 0.3f, 0.3f, 0.3f);
    Lighting.AddDirectional(1.f, -1.f, -1.f, 0.3f, 0.3f, 0.3f);
    Lighting.AddDirectional(-1.f, -1.f, 1.f, 0.3f, 0.3f, 0.3f);
    Lighting.AddDirectional(0.f, 1.f, 0.f, 1.f, 0.8f, 0.7f);
    Graphics.SetLighting(UI->ViewFlags.is(rsLighting) ? &Lighting : nullptr);
}

void CShaderTool::RenderObject(CEditableObject& Object, const xr_vector<CSurface>& Surfaces)
{
    if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
        static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode),
        UI->ViewFlags.is(rsRenderTextures), UI->ViewFlags.is(rsFilterLinear)))
    {
        Object.Render(Graphics, Fidentity, &Surfaces);
        Graphics.End();
    }
}

void CShaderTool::OnDeviceCreate()
{
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        if (it->second)
            it->second->OnDeviceCreate();
}

void CShaderTool::OnDeviceDestroy()
{
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        if (it->second)
            it->second->OnDeviceDestroy();
}

void CShaderTool::OnShowHint(SStringVec& ss)
{
    Current()->OnShowHint(ss);
}

void CShaderTool::ApplyChanges()
{
    Current()->ApplyChanges();
}

void CShaderTool::ShowProperties(LPCSTR focused_item)
{
    // m_ItemProps->ShowProperties();
}

LPCSTR CShaderTool::CurrentToolsName()
{
    return Current() ? Current()->ToolsName() : "";
}

LPCSTR CShaderTool::GetInfo()
{
    return 0;
}

ISHPanel* CShaderTool::FindTools(EToolsID id)
{
    ToolsPairIt it = m_Tools.find(id);
    R_ASSERT(it != m_Tools.end());
    return it->second;
}
/*
ISHPanel* CShaderTool::FindTools(TElTabSheet* sheet)
{
    for (ToolsPairIt it=m_Tools.begin(); it!=m_Tools.end(); it++)
        if (it->second->Sheet()==sheet) return it->second;
    return 0;
}*/

bool CShaderTool::Load(LPCSTR name)
{
    if (!name || stricmp(name, GAMEMTL_FILENAME))
        return false;
    return FindTools(aeMtl)->IfModified() && ReloadMaterials();
}

bool CShaderTool::Save(LPCSTR name, bool bInternal)
{
    bool bRes = true;
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
    {
        // Both tools edit the same gamemtl.xr. A second save overwrites its original backup.
        if (it->first == aeMtlPair)
            continue;
        if (!it->second->IsModified())
            continue;
        if (!it->second->SaveDocument())
            bRes = false;
        else if (it->first == aeMtl)
            FindTools(aeMtlPair)->MarkSaved();
    }
    return bRes;
}

ISHPanel* CShaderTool::Document()
{
    return Current()->ID() == aeMtlPair ? FindTools(aeMtl) : Current();
}

bool CShaderTool::StepHistory(bool Forward)
{
    auto Doc = Document();
    Doc->CaptureHistory(false);
    if (!Doc->History.CanStep(Forward))
        return false;

    const xr_string Selected = Current()->ViewGetCurrentItem(false);
    m_ItemProps->ClearProperties();
    Current()->ClearSelection();
    m_Items->ClearList();
    if (Doc->ID() == aeMtl)
        FindTools(Current()->ID() == aeMtl ? aeMtlPair : aeMtl)->ClearSelection();
    const bool Restored = Doc->History.Step(Forward, [Doc](IReader& Stream)
    {
        return Doc->ReadHistory(Stream);
    });
    Doc->SyncDirty();
    Current()->FillItemList();
    if (!Selected.empty())
        m_Items->SelectItem(Selected.c_str());
    UpdateProperties();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    UI->RedrawScene();
    return Restored;
}

void CShaderTool::Reload()
{
    RequestReload();
}

bool CShaderTool::RequestReload()
{
    if (ELog.DlgMsg(mtConfirmation, "Reload current items?") != mrYes)
        return false;

    const bool Materials = Current()->ID() == aeMtl || Current()->ID() == aeMtlPair;
    if (Materials)
        return Load(GAMEMTL_FILENAME);
    if (!Current()->IfModified())
        return false;
    return Current()->Reload();
}

bool CShaderTool::ReloadMaterials()
{
    const bool Visible = Current()->ID() == aeMtl || Current()->ID() == aeMtlPair;
    if (Visible)
    {
        m_ItemProps->ClearProperties();
        m_PreviewProps->ClearProperties();
        m_Items->ClearList();
    }
    auto Materials = FindTools(aeMtl);
    Materials->ClearSelection();
    FindTools(aeMtlPair)->ClearSelection();
    const bool Loaded = this->Materials.TryReload();
    if (Loaded)
        Materials->CaptureHistory(true);
    if (Visible)
    {
        Current()->FillItemList();
        UpdateProperties();
    }
    return Loaded;
}

#include "SHEngineTools.h"
#include "SHGameMtlPanel.h"
#include "SHGameMtlPairTools.h"
#include "SHCompilerPanel.h"
#include "SHSoundEnvPanel.h"



#ifdef SDK_CHECK_WORKSPACES
bool CheckSoundPreview(bool Select, bool Focused)
{
    auto SoundTool = static_cast<CSHSoundEnvPanel*>(STools->FindTools(aeSoundEnv));
    if (Select)
    {
        if (!FS.exist("$sdk_sounds$", "ambient\\fire1.ogg"))
            return false;
        SoundTool->m_SoundName = "ambient\\fire1";
        SoundTool->OnChangeWAV(nullptr);
        STools->OnChangeEditor(SoundTool);
    }
    return STools->Current() == SoundTool && SoundTool->PreviewFocused == Focused &&
        SoundTool->m_PreviewSnd._handle() && !!SoundTool->m_PreviewSnd._feedback() == Focused;
}

bool CheckShaderTemplate(u32 Step)
{
    auto Tool = static_cast<CSHEngineTools*>(STools->FindTools(aeEngine));
    if (!Tool)
        return false;
    if (!Step)
    {
        STools->OnChangeEditor(Tool);
        UI->RedrawScene();
        return true;
    }
    const char* Name = "sdk_model_template";
    if (Step == 1)
    {
        Msg("* SDK R4 shader templates: %u", u32(Tool->m_TemplatePalette.size()));
        if (Tool->m_TemplatePalette.empty())
            return false;
        Tool->AppendItem(Name, CLASS_ID(B_MODEL));
        STools->OnFrame();
        Tool->SetCurrentItem(Name, true);
        if (!Tool->m_CurrentBlender || Tool->m_CurrentBlender->getDescription().CLS != B_MODEL)
            return false;
        Tool->RealUpdateProperties();
        auto Reference = STools->m_PreviewProps->FindItem("Object\\Reference");
        u32 Shape = pvoSphere;
        if (!Reference || !Reference->AfterEdit<TokenValue<u32>, u32>(Shape) ||
            !Reference->ApplyValue<TokenValue<u32>, u32>(Shape))
            return false;
        auto Priority = STools->m_ItemProps->FindItem("General\\Priority");
        if (!Priority || !Priority->ApplyValue<NumericValue<s32>, s32>(2))
            return false;
        Tool->ApplyChanges(true);
        Tool->RealUpdateProperties();
        Priority = STools->m_ItemProps->FindItem("General\\Priority");
        if (!Priority || Priority->ApplyValue<NumericValue<s32>, s32>(2))
            return false;
        Tool->ZoomObject(false);
        return STools->m_ItemProps->FindItem("Type") && STools->m_ItemProps->FindItem("Owner") &&
            Tool->m_PreviewObject && !Tool->PreviewSurfaces.empty() &&
            !stricmp(*Tool->PreviewSurfaces.front().Shader, Name);
    }
    auto Reference = STools->m_PreviewProps->FindItem("Object\\Reference");
    u32 Shape = pvoNone;
    if (!Reference || !Reference->AfterEdit<TokenValue<u32>, u32>(Shape) ||
        !Reference->ApplyValue<TokenValue<u32>, u32>(Shape) || Tool->m_PreviewObject)
        return false;
    return Tool->IsModified() && !!ExecCommand(COMMAND_UNDO) && !Tool->IsModified() && !Tool->FindItem(Name);
}

bool CheckShaderHistory()
{
    for (auto Id : { aeCompiler, aeSoundEnv, aeEngine })
    {
        auto Tool = STools->FindTools(Id);
        STools->OnChangeEditor(Tool);
        CMemoryWriter Before;
        Tool->WriteHistory(Before);
        string256 Parent = {};
        if (Id == aeEngine)
        {
            IReader Data(Before.pointer(), Before.size());
            if (!Data.find_chunk(3) || !Data.r_u32())
                return false;
            Data.r_stringZ(Parent, sizeof(Parent));
        }
        Tool->AppendItem("sdk_history_test", *Parent ? Parent : nullptr);
        STools->OnFrame();
        Tool->ViewSetCurrentItem("sdk_history_test");
        CMemoryWriter After;
        Tool->WriteHistory(After);
        auto Matches = [Tool](CMemoryWriter& Expected)
        {
            CMemoryWriter Actual;
            Tool->WriteHistory(Actual);
            if (Expected.size() == Actual.size() && !memcmp(Actual.pointer(), Expected.pointer(), Actual.size()))
                return true;
            u32 Offset = 0;
            while (Offset < Expected.size() && Offset < Actual.size() && Expected.pointer()[Offset] == Actual.pointer()[Offset])
                ++Offset;
            Msg("! SDK history: expected %u got %u, first difference %u", Expected.size(), Actual.size(), Offset);
            return false;
        };
        Msg("* SDK check %s history: %u -> %u", Tool->ToolsName(), Before.size(), After.size());
        if (Before.size() >= After.size() || !Tool->IsModified() ||
            !ExecCommand(COMMAND_UNDO) || Tool->IsModified() || !Matches(Before) ||
            !ExecCommand(COMMAND_REDO) || !Tool->IsModified() || !Matches(After) ||
            Tool->ReadDocument("sdk_absent.xr") || !Tool->IsModified() || !Matches(After) ||
            !ExecCommand(COMMAND_UNDO) || Tool->IsModified() || !Matches(Before) ||
            !Tool->Reload() || Tool->IsModified() || Tool->History.CanStep(true) || !Matches(Before))
            return false;
    }
    return true;
}

bool CheckPairModification()
{
    STools->OnChangeEditor(STools->FindTools(aeMtl));
    STools->OnChangeEditor(STools->FindTools(aeMtlPair));
    STools->Modified();
    return STools->FindTools(aeMtl)->IsModified() && !STools->FindTools(aeMtlPair)->IsModified();
}
#endif

void CShaderTool::RegisterTools()
{
    for (int k = aeFirstTool; k < aeMaxTools; k++)
    {
        ISHPanel* tools = 0;
        switch (k)
        {
            case aeEngine:
                tools = xr_new<CSHEngineTools>(ISHInit(EToolsID(k), m_Items, m_ItemProps, m_PreviewProps));
                break;
            case aeCompiler:
                tools = xr_new<CSHCompilerPanel>(ISHInit(EToolsID(k), m_Items, m_ItemProps, m_PreviewProps));
                break;
            case aeMtl:
                tools = xr_new<CSHGameMtlPanel>(ISHInit(EToolsID(k), m_Items, m_ItemProps, m_PreviewProps));
                break;
            case aeMtlPair:
                tools = xr_new<CSHGameMtlPairTools>(ISHInit(EToolsID(k), m_Items, m_ItemProps, m_PreviewProps));
                break;
            case aeSoundEnv:
                tools = xr_new<CSHSoundEnvPanel>(ISHInit(EToolsID(k), m_Items, m_ItemProps, m_PreviewProps));
                break;
        }
        R_ASSERT(tools);
        m_Tools.insert(std::make_pair(static_cast<EToolsID>(k), tools));
    }
    m_Current = m_Tools[aeCompiler];
}

void CShaderTool::UnregisterTools()
{
    for (ToolsPairIt it = m_Tools.begin(); it != m_Tools.end(); it++)
        xr_delete(it->second);
    m_Tools.clear();
}

bool CShaderTool::RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n)
{
    /*
    if (m_EditObject)
    {
        SRayPickInfo pinf;
        if (m_EditObject->RayPick(dist, start, dir, Fidentity, &pinf))
        {
            if (pt)
                pt->set(pinf.pt);
            if (n)
            {
                const Fvector* PT[3];
                pinf.e_mesh->GetFacePT(pinf.inf.id, PT);
                n->mknormal(*PT[0], *PT[1], *PT[2]);
            }
            return true;
        }
        else
            return false;
    }
    else
    */
    {
        Fvector np;
        np.mad(start, dir, dist);
        if ((start.y > 0) && (np.y < 0.f))
        {
            if (pt)
                pt->set(start);
            if (n)
                n->set(0.f, 1.f, 0.f);
            return true;
        }
        else
            return false;
    }
}

void CShaderTool::RealUpdateProperties()
{
    Current()->RealUpdateProperties();
    m_Flags.set(flRefreshProps, FALSE);
}

void CShaderTool::RealUpdateList()
{
    Current()->RealUpdateList();
    m_Flags.set(flRefreshList, FALSE);
}

void CShaderTool::OnItemFocused(ListItem* items)
{
    if (!items)
        return;
    LPCSTR name              = 0;
    Current()->m_CurrentItem = 0;

    Current()->m_CurrentItem = items;
    name                     = Current()->m_CurrentItem->Key();
    Current()->SetCurrentItem(name, false);
    m_ItemProps->ClearProperties();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

bool CShaderTool::GetSelectionPosition(Fmatrix& result)
{
    result = Fidentity;
    return true;
}

//------------------------------------------------------------------------------
