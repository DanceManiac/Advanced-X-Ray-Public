// Roman-n/HybridXRay e9e52c53, ParticleEditor/UI_ParticleTools.cpp
#include "UI_ParticleTools.h"
#include "UI_ParticleMain.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/EditObject.h"
#include "../xrECore/Editor/pick_defs.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/ObjectAnimator.h"
#include "../../xrEngine/Render.h"
#include "../../Include/xrRender/DebugRender.h"
#include "../../Include/xrRender/DrawUtils.h"
#include "../../Include/xrRender/RenderVisual.h"
#include "../../Include/xrRender/ParticleCustom.h"

CParticleTool* PTools = nullptr;

CParticleTool::CParticleTool(xrGameMaterialLibraryInterface& Materials)
    : CToolCustom(Materials), Document(EditorParticleDocument()), History(Document.History), Library(Document.Library)
{
    m_CreatingParticle = false;
    m_EditMode         = emNone;
    m_ItemProps        = 0;
    m_EditObject       = 0;
    m_bModified        = false;
    m_bReady           = false;
    m_Transform.identity();
    m_Vel.set(0, 0, 0);
    fFogness   = 0.9f;
    dwFogColor = 0xffffffff;
    m_Flags.zero();
    m_LibPGD       = nullptr;
    m_LibPED       = 0;
    m_RList = nullptr;
}
//---------------------------------------------------------------------------

CParticleTool::~CParticleTool() {}
//---------------------------------------------------------------------------

bool CParticleTool::OnCreate()
{
    m_bReady = true;

    UpdateProperties();

    SetAction(etaSelect);

    m_ItemProps = xr_new<UIPropertiesForm>();
    m_ItemProps->SetModifiedEvent(TOnModifiedEvent(this, &CParticleTool::OnItemModified));

    // item list
    m_PList = xr_new<UIItemListForm>();
    m_PList->m_Flags.set(UIItemListForm::fMenuEdit, true);
    m_PList->SetOnItemFocusedEvent(TOnILItemFocused(this, &CParticleTool::OnParticleItemFocused));
    m_PList->SetOnItemCloneEvent(TOnItemClone(this, &CParticleTool::OnParticleCloneItem));
    m_PList->SetOnItemCreaetEvent(TOnItemCreate(this, &CParticleTool::OnParticleCreateItem));
    m_PList->SetOnItemRenameEvent(TOnItemRename(this, &CParticleTool::OnParticleItemRename));
    m_PList->SetOnItemRemoveEvent(TOnItemRemove(this, &CParticleTool::OnParticleItemRemove));

    m_ParentAnimator = xr_new<CObjectAnimator>();

    m_ObjectProps    = xr_new<UIPropertiesForm>();
    FillObjectPrefs();
    CaptureHistory(true);
    return true;
}

void CParticleTool::OnDestroy()
{
    VERIFY(m_bReady);
    m_bReady = false;

    xr_delete(m_ParentAnimator);

    xr_delete(m_EditObject);

    xr_delete(m_ObjectProps);
    xr_delete(m_ItemProps);
    xr_delete(m_PList);
    ReleasePreview();
}
//---------------------------------------------------------------------------

bool CParticleTool::IfModified()
{
    if (TUI::SessionClose == TUI::ShuttingDown)
        return true;
    if (m_bModified)
    {
        int mr = ELog.DlgMsg(mtConfirmation, "The particles has been modified.\nDo you want to save your changes?");
        switch (mr)
        {
            case mrYes:
                if (!ExecCommand(COMMAND_SAVE))
                    return false;
                else
                    m_bModified = FALSE;
                break;
            case mrNo:
                // The current document stays dirty until the incoming library loads.
                return true;
            case mrCancel:
                return false;
        }
    }
    return true;
}

void CParticleTool::Modified()
{
    Document.Modified();
    PreviewDirty = true;
    m_bModified = true;
    ExecCommand(COMMAND_UPDATE_CAPTION);
}
//---------------------------------------------------------------------------

void CParticleTool::OnItemModified()
{
    Modified();
    if (m_LibPED)
        CompileEffect();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}


void CParticleTool::RenderEnvironment()
{
    // The original particle workspace has no sky pass.
}

void CParticleTool::Render()
{
    if (!m_bReady)
        return;
    if (m_EditObject)
    {
        PrepareLighting();
        if (Graphics.Begin(UI->Viewport.RT.Get(), UI->Viewport.ZB.Get(), Device.mFullTransform,
            static_cast<CEditorRenderDevice::EFillMode>(UI->FillMode),
            UI->ViewFlags.is(rsRenderTextures), UI->ViewFlags.is(rsFilterLinear)))
        {
            m_EditObject->Render(Graphics, Fidentity);
            Graphics.End();
        }
        Graphics.SetLighting(nullptr);
    }
    DU->DrawObjectAxis(m_Transform, 0.05f, true);
    DrawPreview();
    if (m_Flags.is(flAnimatedPath) && m_ParentAnimator->m_Current)
    {
        auto Motion = m_ParentAnimator->m_Current;
        if (Motion->FPS() > EPS_S)
        {
            Fvector Last, Position, Rotation;
            const float First = Motion->FrameStart() / Motion->FPS();
            const float End = Motion->FrameEnd() / Motion->FPS();
            Motion->_Evaluate(First, Last, Rotation);
            for (float Time = First + 1.f / 30.f; Time <= End; Time += 1.f / 30.f)
            {
                Motion->_Evaluate(Time, Position, Rotation);
                DU->DrawLine(Last, Position, 0xffffffff);
                Last = Position;
            }
        }
    }
    inherited::Render();
}

void CParticleTool::OnFrame()
{
    if (!m_bReady)
        return;


    if (m_Flags.is(flAnimatedParent))
    {
        m_ParentAnimator->Update(Device.fTimeDelta);
        if (m_ParentAnimator->IsPlaying() && Device.fTimeDelta > EPS_S)
        {
            Fvector new_vel;
            new_vel.sub(m_ParentAnimator->XFORM().c, m_Transform.c);
            new_vel.div(Device.fTimeDelta);
            m_Vel.lerp(m_Vel, new_vel, 0.9f);
            m_Transform = m_ParentAnimator->XFORM();
            m_Flags.set(flApplyParent, TRUE);
        }
    }

    if (m_Flags.is(flRemoveAction))
        RealRemoveAction();
    if (m_Flags.is(flApplyParent))
        RealApplyParent();
    if (m_Flags.is(flCompileEffect))
        RealCompileEffect();

    if (History.Pending && !ImGui::IsMouseDown(0))
        CaptureHistory(false);
    // PlayCurrent queues a fresh R4 visual. The stopped visual must not
    // consume the new play request between the toolbar click and DrawPreview.
    if (Preview && !PreviewDirty)
    {
        auto Particle = Preview->dcast_ParticleCustom();
        Particle->OnFrame(Device.dwTimeDelta);
        if (Particle->IsPlaying())
            UI->RedrawScene();
        else
            Playing = false;
    }

    if (m_Flags.is(flRefreshProps))
        RealUpdateProperties();

    if (m_Flags.is(flSelectEffect))
    {
        m_PList->SelectItem(sel_eff_name.c_str());
        m_Flags.set(flSelectEffect, FALSE);
        sel_eff_name = "";
    }

    string64 Status;
    if (Preview && Preview->dcast_ParticleCustom()->IsPlaying())
        xr_sprintf(Status, " PE Playing...[%u]", Preview->dcast_ParticleCustom()->ParticlesCount());
    else
        xr_strcpy(Status, " Stopped.");
    UI->SetStatus(Status, false);
}

void CParticleTool::ZoomObject(BOOL bSelOnly)
{
    if (!bSelOnly && m_EditObject)
        UI->Camera.ZoomExtents(m_EditObject->GetBox());
    else if (Preview)
    {
        Fbox Box = Preview->getVisData().box;
        if (Box.is_valid())
        {
            Box.grow(1.f);
            UI->Camera.ZoomExtents(Box);
        }
    }
}

void CParticleTool::PrepareLighting()
{
    Lighting.Ambient.set(0.3f, 0.3f, 0.3f, 1.f);
    Fvector Direction;
    Direction.set(1.f, -1.f, 1.f).normalize();
    Lighting.SunDirection.set(Direction.x, Direction.y, Direction.z, 0.f);
    Lighting.SunColor.set(1.f, 1.f, 1.f, 1.f);
    Graphics.SetLighting(UI->ViewFlags.is(rsLighting) ? &Lighting : nullptr);
}

void CParticleTool::OnDeviceCreate() {}

void CParticleTool::OnDeviceDestroy() {}

void CParticleTool::SelectPreviewObject(int p) {}

void CParticleTool::ResetPreviewObject()
{
    VERIFY(m_bReady);
    UI->RedrawScene();
}

bool CParticleTool::Load(LPCSTR name)
{
    if (!(name && *name ? Document.Load(name) : Document.LoadProject()))
        return false;
    m_bModified = false;
    UpdateProperties();
    return true;
}

bool CParticleTool::Save(bool bAsXR, LPCSTR Output)
{
    VERIFY(m_bReady);

    CaptureHistory(false);
    // validate
    if (!Validate(false))
    {
        ELog.DlgMsg(mtError, "& Invalid particle's found. Validate library and try again.");
        return false;
    }
    bool bRes = false;
    if (bAsXR)
    {
        string_path Path;
        if (!Output)
        {
            FS.update_path(Path, "$sdk_library$", "particles.xr");
            Output = Path;
        }
        bRes = Document.Save(Output);
    }
    else
    {
        bRes = PTools->Library.Save2();
    }

    if (bRes)
    {
        History.MarkSaved();
        m_bModified = false;
    }

    return bRes;
}

void CParticleTool::CaptureHistory(bool Reset)
{
    if (m_Flags.is(flRemoveAction))
        RealRemoveAction();
    if (m_Flags.is(flCompileEffect))
        RealCompileEffect();
    Document.UndoLimit = EPrefs->scene_undo_level;
    Document.CaptureHistory(Reset);
    m_bModified = History.Dirty();
}

void CParticleTool::DetachPreview()
{
    ResetCurrent();

    m_ItemProps->ClearProperties();
    m_PList->ClearList();
    m_Flags.set(flRemoveAction | flCompileEffect | flSelectEffect, FALSE);
}

bool CParticleTool::StepHistory(bool Forward)
{
    CaptureHistory(false);
    if (!History.CanStep(Forward))
        return false;
    const shared_str Selection = m_LibPED ? m_LibPED->m_Name : (m_LibPGD ? m_LibPGD->m_Name : shared_str());
    DetachPreview();
    const bool Restored = Document.StepHistory(Forward);
    m_bModified = History.Dirty();
    UpdateProperties(true);
    if (Selection.size() && (FindPE(*Selection) || FindPG(*Selection)))
        m_PList->SelectItem(*Selection);
    ExecCommand(COMMAND_UPDATE_CAPTION);
    UI->RedrawScene();
    return Restored;
}

bool CParticleTool::ReloadLibrary()
{
    VERIFY(m_bReady);
    CaptureHistory(false);
    DetachPreview();
    const bool Loaded = Load(nullptr);
    if (Loaded)
        CaptureHistory(true);
    UpdateProperties(true);
    return Loaded;
}

void CParticleTool::Reload()
{
    ReloadLibrary();
}

static void CheckEffect(const xr_string& GroupPath, const shared_str& Name, xr_string& Result)
{
    auto Effect = PTools->FindPE(*Name);
    Result = Name.size() ? *Name : "";
    if (!Effect)
        return;
    const xr_string Target = GroupPath + "effects\\" + Result.substr(Result.find_last_of('\\') + 1);
    if (!stricmp(Target.c_str(), Result.c_str()) || PTools->FindPG(Target.c_str()))
        return;
    auto Existing = PTools->FindPE(Target.c_str());
    if (Existing && !Effect->Equal(Existing))
    {
        Msg("! Compact: different effect already exists at %s", Target.c_str());
        return;
    }
    if (!Existing)
    {
        auto Copy = PTools->Library.AppendPED(Effect);
        if (!Copy)
            return;
        Copy->SetName(Target.c_str());
    }
    Result = Target;
}

CCommandVar CParticleTool::CreateGroupFromSelected(CCommandVar p1, CCommandVar p2)
{
    if (!m_LibPED)
        return FALSE;
    CaptureHistory(false);
    const xr_string Name = *m_LibPED->m_Name;
    const size_t Offset = Name.find_last_of('\\') + 1;
    const xr_string Target = Name.substr(0, Offset) + "effects\\" + Name.substr(Offset);
    if (FindPG(Name.c_str()) || FindPE(Target.c_str()) || FindPG(Target.c_str()))
        return FALSE;
    Library.RenamePED(m_LibPED, Target.c_str());
    auto Group = Library.AppendPGD();
    Group->SetName(Name.c_str());
    auto Entry = xr_new<PS::CPGDef::SEffect>();
    Entry->m_EffectName = m_LibPED->m_Name;
    Entry->m_Flags.set(PS::CPGDef::SEffect::flEnabled, TRUE);
    Group->m_Effects.push_back(Entry);
    ResetCurrent();
    Modified();
    UpdateProperties(true);
    SelectEffect(Name.c_str());
    return TRUE;
}

CCommandVar CParticleTool::Compact(CCommandVar p1, CCommandVar p2)
{
    if (!Validate(false))
    {
        ELog.DlgMsg(mtError, "& Invalid particle's found. Validate library and try again.");
        return false;
    }

    for (PS::PGDIt g_it = PTools->Library.FirstPGD(); g_it != PTools->Library.LastPGD(); ++g_it)
    {
        PS::CPGDef*                                     pg         = (*g_it);
        shared_str&                                     group_name = pg->m_Name;
        xr_string                                       group_path = xr_string(*group_name).substr(0, xr_string(*group_name).find_last_of("\\/") + 1);

        xr_vector<PS::CPGDef::SEffect*>::const_iterator pe_it      = pg->m_Effects.begin();
        xr_vector<PS::CPGDef::SEffect*>::const_iterator pe_it_e    = pg->m_Effects.end();

        xr_string                                       tmp;

        for (; pe_it != pe_it_e; ++pe_it)
        {
            PS::CPGDef::SEffect* Eff = (*pe_it);
            CheckEffect(group_path, Eff->m_EffectName, tmp);
            Eff->m_EffectName = tmp.c_str();

            if (Eff->m_Flags.test(PS::CPGDef::SEffect::flOnPlayChild))
            {
                CheckEffect(group_path, Eff->m_OnPlayChildName, tmp);
                Eff->m_OnPlayChildName = tmp.c_str();
            }
            if (Eff->m_Flags.test(PS::CPGDef::SEffect::flOnBirthChild))
            {
                CheckEffect(group_path, Eff->m_OnBirthChildName, tmp);
                Eff->m_OnBirthChildName = tmp.c_str();
            }
            if (Eff->m_Flags.test(PS::CPGDef::SEffect::flOnDeadChild))
            {
                CheckEffect(group_path, Eff->m_OnDeadChildName, tmp);
                Eff->m_OnDeadChildName = tmp.c_str();
            }
        }
    }

    ResetCurrent();
    UpdateProperties(true);
    Modified();

    return TRUE;
}

bool CParticleTool::Validate(bool bMsg)
{
    if (bMsg)
        ELog.Msg(mtInformation, "# Begin validation...");
    PS::PEDIt _eI       = PTools->Library.FirstPED();
    PS::PEDIt _eE       = PTools->Library.LastPED();
    u32       error_cnt = 0;
    for (; _eI != _eE; ++_eI)
    {
        if (!(*_eI)->Validate(bMsg))
            error_cnt++;
    }
    for (PS::PGDIt g_it = PTools->Library.FirstPGD(); g_it != PTools->Library.LastPGD(); ++g_it)
    {
        PS::CPGDef* pg = (*g_it);
        if (!pg->Validate(bMsg))
            error_cnt++;
    }

    if (bMsg)
    {
        if (error_cnt > 0)
            ELog.DlgMsg(mtError, "! Validation FAILED! Found %d error's.", error_cnt);
        else
            ELog.DlgMsg(mtInformation, "+ Validation OK.");
    }
    return error_cnt == 0;
}

void CParticleTool::Rename(LPCSTR old_full_name, LPCSTR ren_part, int level)
{
    if (!old_full_name || !ren_part || !*ren_part || level < 0 || level >= _GetItemCount(old_full_name, '\\'))
        return;
    xr_string Name = old_full_name;
    size_t Offset = 0;
    for (int Index = 0; Index < level; ++Index)
        Offset = Name.find('\\', Offset) + 1;
    Name.replace(Offset, Name.find('\\', Offset) - Offset, ren_part);
    Rename(old_full_name, Name.c_str());
}

void CParticleTool::Rename(LPCSTR old_full_name, LPCSTR new_full_name)
{
    VERIFY(m_bReady);
    // is effect
    PS::CPEDef* E = PTools->Library.FindPED(old_full_name);
    if (E)
    {
        PTools->Library.RenamePED(E, new_full_name);
        return;
    }
    // is group
    PS::CPGDef* G = PTools->Library.FindPGD(old_full_name);
    if (G)
    {
        PTools->Library.RenamePGD(G, new_full_name);
        return;
    }
}

void CParticleTool::Remove(LPCSTR name)
{
    if (PTools->Library.FindPED(name) == m_LibPED || PTools->Library.FindPGD(name) == m_LibPGD)
    {
        m_ItemProps->ClearProperties();
    }

    VERIFY(m_bReady);
    SetCurrentPE(0);
    SetCurrentPG(0);
    PTools->Library.Remove(name);
}

void CParticleTool::RemoveCurrent()
{
    shared_str Name = m_LibPED ? m_LibPED->m_Name : (m_LibPGD ? m_LibPGD->m_Name : shared_str());
    if (!Name.size())
        return;
    m_PList->RemoveSelectItem();
    OnParticleItemRemove(*Name, TYPE_OBJECT);
    UpdateProperties();
}

void CParticleTool::CloneCurrent()
{
    shared_str Name = m_LibPED ? m_LibPED->m_Name : (m_LibPGD ? m_LibPGD->m_Name : shared_str());
    if (!Name.size())
        return;
    xr_string Copy = xr_string(*Name) + "_clone";
    for (u32 Index = 1; FindPE(Copy.c_str()) || FindPG(Copy.c_str()); ++Index)
        Copy = make_string("%s_clone_%u", *Name, Index).c_str();
    OnParticleCloneItem(*Name, Copy.c_str());
}

void CParticleTool::ResetCurrent()
{
    VERIFY(m_bReady);
    if (m_Flags.is(flRemoveAction))
        RealRemoveAction();
    if (m_Flags.is(flCompileEffect))
        RealCompileEffect();
    ReleasePreview();
    Playing = false;
    PreviewDirty = false;
    PreviewIndex = -1;
    SelectedReference = nullptr;
    Actions.Clear();
    Editable = false;
    m_EditMode = emNone;
    m_LibPED = nullptr;
    m_LibPGD = nullptr;
}

void CParticleTool::SetCurrentPE(PS::CPEDef* P)
{
    VERIFY(m_bReady);
    if (P != m_LibPED)
    {
        ResetCurrent();
        m_LibPED = P;
        if (P)
        {
            Editable = Actions.Load(*P);
            if (!Editable)
                Msg("! '%s': no editable action stream", P->Name());
            m_EditMode = emEffect;
            PreviewDirty = true;
        }
    }
}

void CParticleTool::SetCurrentPG(PS::CPGDef* P)
{
    VERIFY(m_bReady);
    if (P != m_LibPGD)
    {
        ResetCurrent();
        m_LibPGD = P;
        if (P)
        {
            m_EditMode = emGroup;
            PreviewDirty = true;
        }
    }
}

void CParticleTool::DrawReferenceList()
{
    int Index = 0;
    auto Draw = [&](const shared_str& Name)
    {
        if (!Name.size())
            return;
        ImGui::PushID(Index++);
        if (ImGui::Selectable(*Name, SelectedReference == Name, ImGuiSelectableFlags_AllowDoubleClick))
        {
            SelectedReference = Name;
            if (ImGui::IsMouseDoubleClicked(0))
                CommandJumpToItem();
        }
        ImGui::PopID();
    };
    using Entry = PS::CPGDef::SEffect;
    if (m_LibPGD)
    {
        for (auto Item : m_LibPGD->m_Effects)
        {
            Draw(Item->m_EffectName);
            if (Item->m_Flags.is(Entry::flOnPlayChild))
                Draw(Item->m_OnPlayChildName);
            if (Item->m_Flags.is(Entry::flOnBirthChild))
                Draw(Item->m_OnBirthChildName);
            if (Item->m_Flags.is(Entry::flOnDeadChild))
                Draw(Item->m_OnDeadChildName);
        }
    }
    else if (m_LibPED)
    {
        for (auto It = Library.FirstPGD(); It != Library.LastPGD(); ++It)
            for (auto Item : (*It)->m_Effects)
                if (Item->m_EffectName == m_LibPED->m_Name ||
                    (Item->m_Flags.is(Entry::flOnPlayChild) && Item->m_OnPlayChildName == m_LibPED->m_Name) ||
                    (Item->m_Flags.is(Entry::flOnBirthChild) && Item->m_OnBirthChildName == m_LibPED->m_Name) ||
                    (Item->m_Flags.is(Entry::flOnDeadChild) && Item->m_OnDeadChildName == m_LibPED->m_Name))
                {
                    Draw((*It)->m_Name);
                    break;
                }
    }
}

void CParticleTool::CommandJumpToItem()
{
    if (SelectedReference.size() && (FindPE(*SelectedReference) || FindPG(*SelectedReference)))
        SelectEffect(*SelectedReference);
}

PS::CPEDef* CParticleTool::FindPE(LPCSTR name)
{
    return PTools->Library.FindPED(name);
}

PS::CPGDef* CParticleTool::FindPG(LPCSTR name)
{
    return PTools->Library.FindPGD(name);
}

void CParticleTool::PlayCurrent(int idx)
{
    VERIFY(m_bReady);
    if ((!m_LibPED && !m_LibPGD) || idx < -1 ||
        (idx >= 0 && (!m_LibPGD || size_t(idx) >= m_LibPGD->m_Effects.size())))
        return;
    StopCurrent(false);
    PreviewIndex = idx;
    Playing = PreviewDirty = true;
    UI->RedrawScene();
}

void CParticleTool::StopCurrent(bool bFinishPlaying)
{
    Playing = false;
    if (Preview)
        Preview->dcast_ParticleCustom()->Stop(bFinishPlaying);
    UI->RedrawScene();
}

void CParticleTool::SelectEffect(LPCSTR name)
{
    sel_eff_name = name;
    m_Flags.set(flSelectEffect, TRUE);
}

void CParticleTool::OnShowHint(SStringVec& SS) {}

bool CParticleTool::MouseStart(TShiftState Shift)
{
    inherited::MouseStart(Shift);
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
        {
            if (Shift & ssCtrl)
            {
                if (m_EditObject)
                {
                    float        dist = UI->ZFar();
                    SRayPickInfo pinf;
                    if (m_EditObject->RayPick(dist, UI->m_CurrentRStart, UI->m_CurrentRDir, Fidentity, &pinf))
                        m_Transform.c.set(pinf.pt);
                }
                else
                {
                    // pick grid
                    Fvector normal  = {0.f, 1.f, 0.f};
                    float   clcheck = UI->m_CurrentRDir.dotproduct(normal);
                    if (fis_zero(clcheck))
                        return false;
                    float alpha = -UI->m_CurrentRStart.dotproduct(normal) / clcheck;
                    if (alpha <= 0)
                        return false;

                    m_Transform.c.mad(UI->m_CurrentRStart, UI->m_CurrentRDir, alpha);

                    if (m_Settings.is(etfGSnap))
                    {
                        m_Transform.c.x = snapto(m_Transform.c.x, m_MoveSnap);
                        m_Transform.c.z = snapto(m_Transform.c.z, m_MoveSnap);
                        m_Transform.c.y = 0.f;
                    }
                }
            }
        }
        break;
        case etaRotate:
            break;
        case etaScale:
            break;
    }
    ApplyParent();
    return m_bHiddenMode;
}

bool CParticleTool::MouseEnd(TShiftState Shift)
{
    inherited::MouseEnd(Shift);
    return true;
}

void CParticleTool::MouseMove(TShiftState Shift)
{
    inherited::MouseMove(Shift);
    switch (m_Action)
    {
        case etaSelect:
            break;
        case etaAdd:
            break;
        case etaMove:
            m_Transform.c.add(m_MovedAmount);
            break;
        case etaRotate:
        {
            Fmatrix mR;
            mR.identity();
            if (!fis_zero(m_RotateVector.x))
                mR.rotateX(m_RotateAmount);
            else if (!fis_zero(m_RotateVector.y))
                mR.rotateY(m_RotateAmount);
            else if (!fis_zero(m_RotateVector.z))
                mR.rotateZ(m_RotateAmount);
            m_Transform.mulB_43(mR);
        }
        break;
        case etaScale:
            break;
    }
    ApplyParent();
}
//------------------------------------------------------------------------------

void CParticleTool::RealApplyParent()
{
    if (Preview)
        Preview->dcast_ParticleCustom()->UpdateParent(m_Transform, m_Vel, m_Flags.is(flSetXFORM));
    m_Flags.set(flApplyParent, FALSE);
}

void CParticleTool::RealCompileEffect()
{
    if (m_LibPED && Editable)
    {
        Actions.Compile(*m_LibPED);
        PreviewDirty = true;
    }
    m_Flags.set(flCompileEffect, FALSE);
}

void CParticleTool::RealRemoveAction()
{
    if (m_LibPED && Editable && Actions.Remove(remove_action_num))
    {
        CompileEffect();
        Modified();
    }
    m_Flags.set(flRemoveAction, FALSE);
}

LPCSTR CParticleTool::GetInfo()
{
    return 0;
}
//------------------------------------------------------------------------------

void CParticleTool::SelectListItem(LPCSTR pref, LPCSTR name, bool bVal, bool bLeaveSel, bool bExpand)
{
    xr_string nm = (name && name[0]) ? PrepareKey(pref, name).c_str() : pref;
    m_PList->SelectItem(nm.c_str());
    if (pref)
    {
        m_PList->SelectItem(pref);
    }
}
//------------------------------------------------------------------------------

PS::CPEDef* CParticleTool::AppendPE(PS::CPEDef* src, const char* path)
{
    VERIFY(m_bReady);
    PS::CPEDef* S = PTools->Library.AppendPED(src);
    if (!S)
        return nullptr;
    S->m_Name = path;
    if (!src)
    {
        CParticleActions NewActions;
        NewActions.Compile(*S);
    }
    Modified();
    ExecCommand(COMMAND_UPDATE_PROPERTIES, true);
    SelectListItem(0, path, true, false, true);
    return S;
}

PS::CPGDef* CParticleTool::AppendPG(PS::CPGDef* src, const char* path)
{
    VERIFY(m_bReady);
    PS::CPGDef* S = PTools->Library.AppendPGD(src);
    S->m_Name     = path;
    Modified();

    ExecCommand(COMMAND_UPDATE_PROPERTIES, true);
    SelectListItem(0, path, true, false, true);
    return S;
}

#include "../xrECore/Editor/EditMesh.h"

bool CParticleTool::RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n)
{
    if (m_EditObject)
    {
        SRayPickInfo pinf;
        if (m_EditObject->RayPick(dist, start, dir, Fidentity, &pinf))
        {
            if (pt)
                pt->set(pinf.pt);
            if (n)
            {
                const auto& Face = pinf.e_mesh->Faces()[pinf.inf.id];
                const auto& V = pinf.e_mesh->Vertices();
                n->mknormal(V[Face.pv[0].pindex], V[Face.pv[1].pindex], V[Face.pv[2].pindex]);
            }
            return true;
        }
        else
            return false;
    }
    else
    {
        Fvector np;
        np.mad(start, dir, dist);
        if ((start.y > 0) && (np.y < 0.f))
        {
            if (pt)
                pt->mad(start, dir, -start.y / dir.y);
            if (n)
                n->set(0.f, 1.f, 0.f);
            return true;
        }
        else
            return false;
    }
}

void CParticleTool::OnChangeMotion(PropValue* sender)
{
    ChooseValue* V = dynamic_cast<ChooseValue*>(sender);
    if (V)
    {
        m_ParentAnimator->Clear();
        if (V->value->size())
        {
            string_path File;
            if (FS.exist(File, "$game_anims$", V->value->c_str()))
                m_ParentAnimator->Load(V->value->c_str());
        }
    }
    if (m_Flags.is(flAnimatedParent) && !m_ParentAnimator->m_Motions.empty())
        m_ParentAnimator->Play(true);
    FillObjectPrefs();
}

void CParticleTool::OnChangeObject(PropValue* sender)
{
    ChooseValue* V = dynamic_cast<ChooseValue*>(sender);
    if (V)
    {
        xr_delete(m_EditObject);
        if (V->value->size())
        {
            string_path Path;
            xr_string Name = xr_string(V->value->c_str()) + ".object";
            if (FS.exist(Path, "$objects$", Name.c_str()))
            {
                m_EditObject = xr_new<CEditableObject>(std::ref(MaterialLibrary));
                if (!m_EditObject->Load(Path))
                    xr_delete(m_EditObject);
            }
        }

        UI->RedrawScene();
    }
    FillObjectPrefs();
}

void CParticleTool::FillObjectPrefs()
{
    PropItemVec items;
    m_MotionName = m_ParentAnimator->Name();
    PropValue* V;
    V = PHelper().CreateChoose(items, "Object", &m_ObjectName, smObject);
    V->OnChangeEvent.bind(this, &CParticleTool::OnChangeObject);
    V = PHelper().CreateFlag32(items, "Parent\\Allow Animated", &m_Flags, flAnimatedParent);
    V->OnChangeEvent.bind(this, &CParticleTool::OnChangeMotion);
    PHelper().CreateFlag32(items, "Parent\\Draw Path", &m_Flags, flAnimatedPath);
    V = PHelper().CreateChoose(items, "Parent\\Motion", &m_MotionName, smGameAnim);
    V->OnChangeEvent.bind(this, &CParticleTool::OnChangeMotion);
    PHelper().CreateFloat(items, "Parent\\Motion Speed", &m_ParentAnimator->Speed(), 0.f, 10000.f);
    m_ObjectProps->AssignItems(items);
}

bool CParticleTool::GetSelectionPosition(Fmatrix& result)
{
    result = m_Transform;
    return true;
}

void CParticleTool::ReleasePreview()
{
    if (Preview)
        ::Render->model_Delete(Preview, FALSE);
    PreviewDomains.clear();
}

static bool __cdecl ParticlePreviewPick(const float* Start, const float* Direction, float Range, float* Point, float* Normal)
{
    Fvector From, Dir, Hit, Norm;
    From.set(Start[0], Start[1], Start[2]);
    Dir.set(Direction[0], Direction[1], Direction[2]);
    if (!PTools || !PTools->RayPick(From, Dir, Range, &Hit, &Norm))
        return false;
    CopyMemory(Point, &Hit.x, 3 * sizeof(float));
    CopyMemory(Normal, &Norm.x, 3 * sizeof(float));
    return true;
}

void CParticleTool::DrawPreview()
{
    auto Commands = UI->GetViewportCommands();
    if (!Commands || (!m_LibPED && !m_LibPGD))
        return;
    if (PreviewDirty)
    {
        ReleasePreview();
        PreviewDirty = false;
        SParticlePreviewData Data;
        if (Data.Build(Library, m_LibPED, m_LibPGD, PreviewIndex))
        {
            Preview = Commands->CreateEditedParticles(Data.Source(ParticlePreviewPick));
            if (m_LibPGD)
            {
                for (auto Item : m_LibPGD->m_Effects)
                {
                    if (!Item->m_Flags.is(PS::CPGDef::SEffect::flEnabled))
                        continue;
                    auto Def = Library.FindPED(*Item->m_EffectName);
                    if (!Def)
                        continue;
                    auto Local = std::make_unique<CParticleActions>();
                    if (Local->Load(*Def))
                        PreviewDomains.push_back(std::move(Local));
                }
            }
        }
        if (Preview)
        {
            RealApplyParent();
            if (Playing)
                Preview->dcast_ParticleCustom()->Play();
        }
        else
        {
            Playing = false;
            Msg("! Cannot preview particle '%s'", m_LibPED ? *m_LibPED->m_Name : *m_LibPGD->m_Name);
        }
    }
    const SParticleView View{*DU, *DRender, Device.vCameraPosition, Device.fTimeDelta};
    for (auto Action : Actions.Items())
        Action->Render(m_Transform, View);
    for (auto& Local : PreviewDomains)
        for (auto Action : Local->Items())
            Action->Render(m_Transform, View);
    if (Preview)
    {
        for (bool Strict : {false, true})
            for (int Priority = 0; Priority < 4; ++Priority)
                Commands->DrawVisual(Preview, &Fidentity._11, Priority, Strict);
    }
}

#ifdef SDK_CHECK_WORKSPACES
// Exercise the actual command table and the particle visual owned by R4.
bool CheckParticleWorkspace(u32 Step, shared_str& Effect, u32& ActionCount)
{
    auto& Library = PTools->Library;
    auto Particle = PTools->Preview ? PTools->Preview->dcast_ParticleCustom() : nullptr;
    Msg("* SDK particle step=%u mode=%d ready=%d dirty=%d requested=%d playing=%d", Step,
        int(PTools->m_EditMode), int(Particle != nullptr), int(PTools->PreviewDirty), int(PTools->Playing),
        int(Particle && Particle->IsPlaying()));
    switch (Step)
    {
    case 0:
    {
        if (Library.FirstPGD() == Library.LastPGD())
            return false;
        using Entry = PS::CPGDef::SEffect;
        auto Nested = std::find_if(Library.FirstPGD(), Library.LastPGD(), [](const auto Group)
        {
            for (const auto Item : Group->m_Effects)
                if (Item->m_Flags.is(Entry::flEnabled) && Item->m_Flags.is_any(
                    Entry::flOnPlayChild | Entry::flOnBirthChild | Entry::flOnDeadChild))
                    return true;
            return false;
        });
        if (Nested == Library.LastPGD())
            return false;
        auto Group = *Nested;
        Msg("* SDK particle group %s", *Group->m_Name);
        if (Group->m_Effects.empty())
            return false;
        PTools->SetCurrentPG(Group);
        return !!ExecCommand(COMMAND_PLAY_CURRENT);
    }
    case 1:
    {
        if (Particle)
            Msg("* SDK particle group count=%u time=%.2f", Particle->ParticlesCount(), Particle->GetTimeLimit());
        if (!PTools->m_LibPGD || !Particle || !Particle->IsPlaying() || !Particle->ParticlesCount() ||
            !ExecCommand(COMMAND_STOP_CURRENT, 0, 0) || Particle->IsPlaying())
            return false;
        Msg("* SDK particle group stopped");
        for (auto It = Library.FirstPED(); It != Library.LastPED(); ++It)
        {
            if (!(*It)->m_Flags.is(PS::CPEDef::dfCollision))
                continue;
            PTools->SetCurrentPE(*It);
            if (!PTools->Editable || PTools->Actions.Items().size() < 2)
                continue;
            Effect = (*It)->m_Name;
            ActionCount = u32(PTools->Actions.Items().size());
            Msg("* SDK particle effect %s actions=%u", *Effect, ActionCount);
            return !!ExecCommand(COMMAND_PLAY_CURRENT);
        }
        return false;
    }
    case 2:
    {
        if (!Particle || !Particle->IsPlaying())
            return false;
        const float Start[] = {0, 1, 0}, Down[] = {0, -1, 0};
        float Point[3], Normal[3];
        if (ParticlePreviewPick(Start, Down, 0.5f, Point, Normal) ||
            !ParticlePreviewPick(Start, Down, 2.f, Point, Normal) ||
            !fis_zero(Point[1]) || !fsimilar(Normal[1], 1.f))
            return false;
        auto Reference = PTools->m_ObjectProps->FindItem("Object");
        shared_str Model = "editor\\pcube";
        if (!Reference || !Reference->ApplyValue<ChooseValue, shared_str>(Model) || !PTools->m_EditObject)
            return false;
        const auto Box = PTools->m_EditObject->GetBox();
        const float Top[] = { Box.min.x * 0.38f + Box.max.x * 0.62f, Box.max.y + 1.f,
            Box.min.z * 0.43f + Box.max.z * 0.57f };
        const bool Hit = !ParticlePreviewPick(Top, Down, 0.5f, Point, Normal) &&
            ParticlePreviewPick(Top, Down, 2.f, Point, Normal) && fsimilar(Point[1], Box.max.y, EPS_L) &&
            fsimilar(_abs(Normal[1]), 1.f, EPS_L);
        Msg("* SDK particle model ray hit=%d y=%.3f max=%.3f", int(Hit), Point[1], Box.max.y);
        Reference = PTools->m_ObjectProps->FindItem("Object");
        shared_str Empty = "";
        if (!Reference || !Reference->ApplyValue<ChooseValue, shared_str>(Empty) || PTools->m_EditObject || !Hit)
            return false;
        return !!ExecCommand(COMMAND_STOP_CURRENT, 0, 0) && !Particle->IsPlaying() &&
            !!ExecCommand(COMMAND_PLAY_CURRENT);
    }
    case 3:
        if (!Particle || !Particle->IsPlaying() || !ExecCommand(COMMAND_STOP_CURRENT, 0, 0))
            return false;
        PTools->RemoveAction(ActionCount - 1, true);
        PTools->CaptureHistory(false);
        return PTools->IsModified() && PTools->Actions.Items().size() + 1 == ActionCount;
    case 4:
    {
        const auto Matches = [&](u32 Size)
        {
            auto Current = Library.FindPED(*Effect);
            CParticleActions Actions;
            return Current && Actions.Load(*Current) && Actions.Items().size() == Size;
        };
        return PTools->IsModified() && Matches(ActionCount - 1) &&
            !!ExecCommand(COMMAND_UNDO) && !PTools->IsModified() && Matches(ActionCount) &&
            !!ExecCommand(COMMAND_REDO) && PTools->IsModified() && Matches(ActionCount - 1) &&
            !!ExecCommand(COMMAND_UNDO) && !PTools->IsModified() && Matches(ActionCount);
    }
    }
    return false;
}
#endif

