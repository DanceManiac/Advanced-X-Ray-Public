// Roman-n/HybridXRay e9e52c53, xrECore/Engine/xrGameMaterialLibraryEditors.cpp
#include "ui_shadermain.h"
#include "UI_shadertools.h"
#include "../xrECore/Editor/EditorPreferences.h"
#include "../xrECore/Editor/UIRenderForm.h"
#include "../../xrEngine/device.h"
#include "../../xrEngine/defines.h"
#include "../xrEProps/FolderLib.h"

void SGameMtlEditor::FillProp(PropItemVec& items, ListItem* owner)
{
    PropValue* V = 0;
    PHelper().CreateRText(items, "Desc", &m_Desc);
    // flags
    V = PHelper().CreateFlag32(items, "Flags\\Dynamic", &Flags, flDynamic);
    V->Owner()->Enable(FALSE);
    PHelper().CreateFlag32(items, "Flags\\Passable", &Flags, flPassable);
    if (Flags.is(flDynamic))
        PHelper().CreateFlag32(items, "Flags\\Breakable", &Flags, flBreakable);
    PHelper().CreateFlag32(items, "Flags\\Bounceable", &Flags, flBounceable);
    PHelper().CreateFlag32(items, "Flags\\Skidmark", &Flags, flSkidmark);
    PHelper().CreateFlag32(items, "Flags\\Bloodmark", &Flags, flBloodmark);
    PHelper().CreateFlag32(items, "Flags\\Climable", &Flags, flClimable);
    PHelper().CreateFlag32(items, "Flags\\Liquid", &Flags, flLiquid);
    PHelper().CreateFlag32(items, "Flags\\Suppress Shadows", &Flags, flSuppressShadows);
    PHelper().CreateFlag32(items, "Flags\\Suppress Wallmarks", &Flags, flSuppressWallmarks);
    PHelper().CreateFlag32(items, "Flags\\Actor Obstacle", &Flags, flActorObstacle);
    PHelper().CreateFlag32(items, "Flags\\Bullet No Ricoshet", &Flags, flNoRicoshet);
    // physics part
    PHelper().CreateFloat(items, "Physics\\Friction", &fPHFriction, 0.f, 100.f, 0.001f, 3);
    PHelper().CreateFloat(items, "Physics\\Damping", &fPHDamping, 0.001f, 100.f, 0.001f, 3);
    PHelper().CreateFloat(items, "Physics\\Spring", &fPHSpring, 0.001f, 100.f, 0.001f, 3);
    PHelper().CreateFloat(items, "Physics\\Bounce start vel", &fPHBounceStartVelocity, 0.f, 100.f, 0.01f, 2);
    PHelper().CreateFloat(items, "Physics\\Bouncing", &fPHBouncing, 0.f, 1.f, 0.001f, 3);
    // factors
    PHelper().CreateFloat(items, "Factors\\Bounce Damage", &fBounceDamageFactor, 0.f, 100.f, 0.1f, 1);
    PHelper().CreateFloat(items, "Factors\\Injurious", &fInjuriousSpeed, 0.f, 10000.f);
    PHelper().CreateFloat(items, "Factors\\Shooting (1-went through)", &fShootFactor);
    PHelper().CreateFloat(items, "Factors\\Shooting MP (1-went through)", &fShootFactorMP);
    PHelper().CreateFloat(items, "Factors\\Transparency (1-full transp)", &fVisTransparencyFactor);
    PHelper().CreateFloat(items, "Factors\\Sound occlusion (1-full hear)", &fSndOcclusionFactor);
    PHelper().CreateFloat(items, "Factors\\Flotation (1-full passable)", &fFlotationFactor);

    PHelper().CreateFloat(items, "Factors\\Density Factor", &fDensityFactor, 0.0f, 1000.0f, 1.0f, 1);
}

void SGameMtlPairEditor::OnFlagChange(PropValue* sender)
{
    bool bChecked = sender->Owner()->m_Flags.is(PropItem::flCBChecked);
    u32  mask     = 0;
    if (sender == propBreakingSounds)
        mask = flBreakingSounds;
    else if (sender == propStepSounds)
        mask = flStepSounds;
    else if (sender == propCollideSounds)
        mask = flCollideSounds;
    else if (sender == propCollideParticles)
        mask = flCollideParticles;
    else if (sender == propCollideMarks)
        mask = flCollideMarks;
    else
        return;

    OwnProps.set(mask, bChecked);
    sender->Owner()->m_Flags.set(PropItem::flDisabled, !bChecked);

    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void SGameMtlPairEditor::FillChooseMtl(ChooseItemVec& items, void* param)
{
    for (SDKMaterialIt m0_it = STools->Materials.FirstMaterial(); m0_it != STools->Materials.LastMaterial(); m0_it++)
    {
        SDKMaterial* M0 = *m0_it;
        for (SDKMaterialIt m1_it = STools->Materials.FirstMaterial(); m1_it != STools->Materials.LastMaterial(); m1_it++)
        {
            SDKMaterial*     M1   = *m1_it;
            SDKMaterialPairIt p_it = STools->Materials.GetMaterialPairIt(M0->GetID(), M1->GetID());
            if (p_it != STools->Materials.LastMaterialPair())
                items.push_back(SChooseItem(STools->Materials.MtlPairToName(M0->GetID(), M1->GetID()), ""));
        }
    }
}

void SGameMtlPairEditor::OnParentClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    bModif = false;
    switch (V->btn_num)
    {
        case 0:
        {
            LPCSTR        MP = 0;
            SDKMaterialPair* P  = STools->Materials.GetMaterialPair(ID_parent);
            xr_string     nm = P ? STools->Materials.MtlPairToName(P->GetMtl0(), P->GetMtl1()) : NONE_CAPTION;
            UIChooseForm::SelectItem(smCustom, 1, (nm == NONE_CAPTION) ? 0 : nm.c_str(), TOnChooseFillItems(this, &SGameMtlPairEditor::FillChooseMtl));
            m_EditParent = true;
        }
        break;
    }
}

void SGameMtlPairEditor::OnCommandClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    bModif = false;
    switch (V->btn_num)
    {
        case 0:
        {
            SDKMaterialPair* P  = STools->Materials.GetMaterialPair(ID_parent);
            xr_string     nm = P ? STools->Materials.MtlPairToName(P->GetMtl0(), P->GetMtl1()) : NONE_CAPTION;
            UIChooseForm::SelectItem(smCustom, 128, 0, TOnChooseFillItems(this, &SGameMtlPairEditor::FillChooseMtl));
            m_EditCommand = true;
        }
        break;
    }
}

IC u32 SetMask(u32 mask, Flags32 flags, u32 flag)
{
    return mask ? (mask | (flags.is(flag) ? PropItem::flCBChecked : PropItem::flDisabled)) : 0;
}

void SGameMtlPairEditor::FillProp(PropItemVec& items)
{
    PropValue::TOnChange OnChange = 0;
    u32                  show_CB  = 0;
    SDKMaterialPair*        P        = 0;
    if (ID_parent != GAMEMTL_NONE_ID)
    {
        OnChange.bind(this, &SGameMtlPairEditor::OnFlagChange);
        show_CB = PropItem::flShowCB;
        P       = STools->Materials.GetMaterialPair(ID_parent);
    }
    ButtonValue* B;
    B = PHelper().CreateButton(items, "Command", "Set As Parent To...", 0);
    B->OnBtnClickEvent.bind(this, &SGameMtlPairEditor::OnCommandClick);
    B = PHelper().CreateButton(items, "Parent", P ? STools->Materials.MtlPairToName(P->GetMtl0(), P->GetMtl1()) : NONE_CAPTION, 0);
    B->OnBtnClickEvent.bind(this, &SGameMtlPairEditor::OnParentClick);

    propBreakingSounds   = PHelper().CreateChoose(items, "Breaking Sounds", &BreakingSounds, smSoundSource, 0, 0, GAMEMTL_SUBITEM_COUNT);
    propStepSounds       = PHelper().CreateChoose(items, "Step Sounds", &StepSounds, smSoundSource, 0, 0, GAMEMTL_SUBITEM_COUNT + 2);
    propCollideSounds    = PHelper().CreateChoose(items, "Collide Sounds", &CollideSounds, smSoundSource, 0, 0, GAMEMTL_SUBITEM_COUNT);
    propCollideParticles = PHelper().CreateChoose(items, "Collide Particles", &CollideParticles, smParticles, 0, 0, GAMEMTL_SUBITEM_COUNT);
    propCollideMarks     = PHelper().CreateChoose(items, "Collide Marks", &CollideMarks, smTexture, 0, 0, GAMEMTL_SUBITEM_COUNT);

    propBreakingSounds->Owner()->m_Flags.assign(SetMask(show_CB, OwnProps, flBreakingSounds));
    propStepSounds->Owner()->m_Flags.assign(SetMask(show_CB, OwnProps, flStepSounds));
    propCollideSounds->Owner()->m_Flags.assign(SetMask(show_CB, OwnProps, flCollideSounds));
    propCollideParticles->Owner()->m_Flags.assign(SetMask(show_CB, OwnProps, flCollideParticles));
    propCollideMarks->Owner()->m_Flags.assign(SetMask(show_CB, OwnProps, flCollideMarks));

    propBreakingSounds->OnChangeEvent   = OnChange;
    propStepSounds->OnChangeEvent       = OnChange;
    propCollideSounds->OnChangeEvent    = OnChange;
    propCollideParticles->OnChangeEvent = OnChange;
    propCollideMarks->OnChangeEvent     = OnChange;

    if (show_CB)
    {
        SGameMtlPairEditor* O;
        if (0 != (O = GetLastParentValue(flBreakingSounds)))
            BreakingSounds = O->BreakingSounds;
        if (0 != (O = GetLastParentValue(flStepSounds)))
            StepSounds = O->StepSounds;
        if (0 != (O = GetLastParentValue(flCollideSounds)))
            CollideSounds = O->CollideSounds;
        if (0 != (O = GetLastParentValue(flCollideParticles)))
            CollideParticles = O->CollideParticles;
        if (0 != (O = GetLastParentValue(flCollideMarks)))
            CollideMarks = O->CollideMarks;
    }
}

void SGameMtlPairEditor::OnDrawUI()
{
    if (m_EditParent)
    {
        bool       change = true;
        shared_str result;
        if (UIChooseForm::GetResult(change, result))
        {
            if (change)
            {
                const bool Clear = !result.size() || result == NONE_CAPTION;
                auto Parent = Clear ? nullptr : STools->Materials.GetMaterialPair(*result);
                const int NewID = Parent ? Parent->GetID() : -1;
                if ((!Clear && !Parent) || (NewID != ID_parent && !SetParent(NewID)))
                    ELog.DlgMsg(mtError, "Invalid material pair or inheritance cycle.");
                else
                {
                    STools->Modified();
                    ExecCommand(COMMAND_UPDATE_PROPERTIES);
                }
            }
            m_EditParent = false;
        }
        UIChooseForm::Update();
    }
    if (m_EditCommand)
    {
        bool       change = true;
        shared_str result;
        if (UIChooseForm::GetResult(change, result))
        {
            if (change)
            {
                SStringVec lst;
                _SequenceToList(lst, result.c_str());
                for (const auto& Entry : lst)
                {
                    auto Pair = STools->Materials.GetMaterialPair(Entry.c_str());
                    if (!Pair || Pair->GetParent() == GetID())
                        continue;
                    if (Pair->SetParent(GetID()))
                        STools->Modified();
                    else
                        ELog.DlgMsg(mtError, "Pair can't inherit from self.");
                }
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
            }
            m_EditCommand = FALSE;
        }
        UIChooseForm::Update();
    }
}
