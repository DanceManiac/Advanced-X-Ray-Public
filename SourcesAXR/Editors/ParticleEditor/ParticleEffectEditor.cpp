// Roman-n/HybridXRay e9e52c53, ParticleEditor/ParticleEffectEditor.cpp
#include "UI_ParticleTools.h"
#include "UI_ParticleMain.h"

BOOL PS::CPEDef::Equal(const CPEDef* pe)
{
    if (!m_Flags.equal(pe->m_Flags))
        return FALSE;
    if (!m_ShaderName.equal(pe->m_ShaderName))
        return FALSE;
    if (!m_TextureName.equal(pe->m_TextureName))
        return FALSE;
    if (0 != memcmp(&m_Frame, &pe->m_Frame, sizeof(m_Frame)))
        return FALSE;
    if (!fsimilar(m_fTimeLimit, pe->m_fTimeLimit))
        return FALSE;
    if (m_MaxParticles != pe->m_MaxParticles)
        return FALSE;
    if (m_Actions.size() != pe->m_Actions.size() ||
        (m_Actions.size() && memcmp(m_Actions.pointer(), const_cast<CMemoryWriter&>(pe->m_Actions).pointer(), m_Actions.size())) ||
        m_EditorActions.size() != pe->m_EditorActions.size() ||
        (m_EditorActions.size() && memcmp(m_EditorActions.pointer(), const_cast<CMemoryWriter&>(pe->m_EditorActions).pointer(), m_EditorActions.size())) ||
        !m_APDefaultRotation.similar(pe->m_APDefaultRotation))
        return FALSE;
    if (!m_VelocityScale.similar(pe->m_VelocityScale))
        return FALSE;
    if (!fsimilar(m_fCollideOneMinusFriction, pe->m_fCollideOneMinusFriction))
        return FALSE;
    if (!fsimilar(m_fCollideResilience, pe->m_fCollideResilience))
        return FALSE;
    if (!fsimilar(m_fCollideSqrCutoff, pe->m_fCollideSqrCutoff))
        return FALSE;
    return TRUE;
}

void PS::CPEDef::OnControlClick(ButtonValue* B, bool& bDataModified, bool& bSafe)
{
    switch (B->btn_num)
    {
        case 0:
            PTools->PlayCurrent();
            break;
        case 1:
            PTools->StopCurrent(false);
            break;
        case 2:
            PTools->StopCurrent(true);
            break;
    }
    bDataModified = false;
}

void PS::CPEDef::FindActionByName(LPCSTR new_name, bool& res)
{
    res = false;
    for (EPAVecIt s_it = PTools->Actions.Items().begin(); s_it != PTools->Actions.Items().end(); s_it++)
        if (0 == stricmp(new_name, *(*s_it)->actionName))
        {
            res = true;
            break;
        };
}

void PS::CPEDef::FillActionList(ChooseItemVec& items, void* param)
{
    for (int i = 0; actions_token[i].name; i++)
        items.push_back(SChooseItem(actions_token[i].name, actions_token[i].info));
}
void PS::CPEDef::OnDrawUI()
{
    if (m_EditChoose)
    {
        bool       change;
        shared_str result;
        if (UIChooseForm::GetResult(change, result))
        {
            if (change)
            {
                for (int i = 0; actions_token[i].name; i++)
                {
                    if (0 == strcmp(actions_token[i].name, result.c_str()))
                    {
                        EParticleAction* A    = pCreateEActionImpl((PAPI::PActionEnum)actions_token[i].id);
                        xr_string        pref = xr_string(*A->actionName);
                        strlwr((char*)pref.data());
                        for (i = 0; true; i++)
                        {
                            bool      result;
                            xr_string temp;
                            if (i == 0)
                            {
                                temp = pref;
                            }
                            else
                            {
                                temp = make_string("%s_%02d", pref.c_str(), i - 1).c_str();
                            }
                            FindActionByName(temp.c_str(), result);
                            if (!result)
                            {
                                pref = temp;
                                break;
                            }
                        }
                        A->actionName = pref.c_str();
                        PTools->Actions.Items().push_back(A);
                        PTools->OnItemModified();
                        ExecCommand(COMMAND_UPDATE_PROPERTIES);

                        break;
                    }
                }
            }

            m_EditChoose = false;
        }
        UIChooseForm::Update();
    }
}
void PS::CPEDef::OnActionsClick(ButtonValue* B, bool& bDataModified, bool& bSafe)
{
    switch (B->btn_num)
    {
        case 0:
        {
            m_EditChoose = true;
            UIChooseForm::SelectItem(smCustom, 1, 0, TOnChooseFillItems(this, &PS::CPEDef::FillActionList));
        }
        break;
    }
    bDataModified = false;
}

void PS::CPEDef::OnFlagChange(PropValue* sender)
{
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void PS::CPEDef::OnShaderChange(PropValue* sender)
{
    PTools->Modified();
}

void PS::CPEDef::OnFrameResize(PropValue* sender)
{
    m_Frame.m_iFrameDimX = iFloor(1.f / m_Frame.m_fTexSize.x);
}

void PS::CPEDef::CollisionFrictionOnBeforeEdit(PropValue* sender, float& edit_val)
{
    edit_val = 1.f - edit_val;
}
bool PS::CPEDef::CollisionFrictionOnAfterEdit(PropValue* sender, float& edit_val)
{
    edit_val = 1.f - edit_val;
    return true;
}
void PS::CPEDef::CollisionFrictionOnDraw(PropValue* sender, xr_string& draw_val)
{
    FloatValue* V = dynamic_cast<FloatValue*>(sender);
    VERIFY(V);
    draw_sprintf(draw_val, 1.f - V->GetValue(), V->dec);
}
void PS::CPEDef::CollisionCutoffOnBeforeEdit(PropValue* sender, float& edit_val)
{
    edit_val = _sqrt(edit_val);
}
bool PS::CPEDef::CollisionCutoffOnAfterEdit(PropValue* sender, float& edit_val)
{
    edit_val = (edit_val) * (edit_val);
    return true;
}
void PS::CPEDef::CollisionCutoffOnDraw(PropValue* sender, xr_string& draw_val)
{
    FloatValue* V = dynamic_cast<FloatValue*>(sender);
    VERIFY(V);
    draw_sprintf(draw_val, _sqrt(V->GetValue()), V->dec);
}

void PS::CPEDef::OnActionEditClick(ButtonValue* B, bool& bDataModified, bool& bSafe)
{
    bDataModified = false;
    int idx       = B->tag;
    switch (B->btn_num)
    {
        case 0:   // up
            if (idx > 0)
            {
                EParticleAction* E     = PTools->Actions.Items()[idx - 1];
                PTools->Actions.Items()[idx - 1] = PTools->Actions.Items()[idx];
                PTools->Actions.Items()[idx]     = E;
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
                bDataModified = true;
            }
            break;
        case 1:   // down
            if (idx < (int(PTools->Actions.Items().size()) - 1))
            {
                EParticleAction* E     = PTools->Actions.Items()[idx + 1];
                PTools->Actions.Items()[idx + 1] = PTools->Actions.Items()[idx];
                PTools->Actions.Items()[idx]     = E;
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
                bDataModified = true;
            }
            bDataModified = true;
            break;
        case 2:
            if (ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Remove action?") == mrYes)
            {
                PTools->RemoveAction(idx);
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
                bDataModified = true;
            }
            break;
    }
}

bool PS::CPEDef::OnAfterActionNameEdit(PropValue* sender, shared_str& edit_val)
{
    bool      found = false;
    xr_string tmp(edit_val.c_str());
    strlwr((char*)tmp.data());
    edit_val = tmp.c_str();
    FindActionByName(edit_val.c_str(), found);
    return !found;
}

xr_string _item_to_select_after_edit;

bool      PS::CPEDef::NameOnAfterEdit(PropValue* sender, shared_str& edit_val)
{
    for (PS::PGDIt g_it = PTools->Library.FirstPGD(); g_it != PTools->Library.LastPGD(); ++g_it)
    {
        PS::CPGDef*                                     pg      = (*g_it);
        xr_vector<PS::CPGDef::SEffect*>::const_iterator pe_it   = pg->m_Effects.begin();
        xr_vector<PS::CPGDef::SEffect*>::const_iterator pe_it_e = pg->m_Effects.end();

        for (; pe_it != pe_it_e; ++pe_it)
        {
            PS::CPGDef::SEffect* Eff = (*pe_it);
            if (Eff->m_EffectName == this->m_Name)
                Eff->m_EffectName = edit_val;

            if (Eff->m_OnPlayChildName == this->m_Name)
                Eff->m_OnPlayChildName = edit_val;

            if (Eff->m_OnBirthChildName == this->m_Name)
                Eff->m_OnBirthChildName = edit_val;

            if (Eff->m_OnDeadChildName == this->m_Name)
                Eff->m_OnDeadChildName = edit_val;
        }
    }
    _item_to_select_after_edit = edit_val.c_str();
    return true;
}

void PS::CPEDef::FillProp(LPCSTR pref, ::PropItemVec& items, ::ListItem* owner)
{
    ButtonValue* B;
    PropValue*   P = 0;

    B              = PHelper().CreateButton(items, PrepareKey(pref, "Control"), "Play(F5),Stop(F6),Stop...(F7)", ButtonValue::flFirstOnly);
    B->OnBtnClickEvent.bind(this, &PS::CPEDef::OnControlClick);
    RTextValue* R = PHelper().CreateRText(items, PrepareKey(pref, "Name"), &m_Name);
    R->OnAfterEditEvent.bind(this, &PS::CPEDef::NameOnAfterEdit);

    // max particles
    PHelper().CreateS32(items, PrepareKey(pref, "Max Particles"), &m_MaxParticles, 0, 100000);
    //    P->OnChangeEvent		= OnFlagChange;
    // time limit
    P = PHelper().CreateFlag32(items, PrepareKey(pref, "Time Limit"), &m_Flags, dfTimeLimit);
    P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
    if (m_Flags.is(dfTimeLimit))
        PHelper().CreateFloat(items, PrepareKey(pref, "Time Limit\\Value (sec)"), &m_fTimeLimit, 0, 10000.f);
    // sprite
    P = PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite"), &m_Flags, dfSprite);
    P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
    if (m_Flags.is(dfSprite))
    {
        P = PHelper().CreateChoose(items, PrepareKey(pref, "Sprite\\Texture"), &m_TextureName, smTexture, 0, 0, 2);
        P->OnChangeEvent.bind(this, &PS::CPEDef::OnShaderChange);
        P = PHelper().CreateChoose(items, PrepareKey(pref, "Sprite\\Shader"), &m_ShaderName, smEShader);
        P->OnChangeEvent.bind(this, &PS::CPEDef::OnShaderChange);
        // frame
        P = PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Culling"), &m_Flags, dfCulling);
        P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
        if (m_Flags.is(CPEDef::dfCulling))
            PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Culling\\CCW"), &m_Flags, dfCullCCW);
        P = PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Frame"), &m_Flags, dfFramed);
        P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
        if (m_Flags.is(dfFramed))
        {
            PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Frame\\Random Init"), &m_Flags, dfRandomFrame);
            PHelper().CreateS32(items, PrepareKey(pref, "Sprite\\Frame\\Count"), &m_Frame.m_iFrameCount, 1, 256);
            P = PHelper().CreateFloat(items, PrepareKey(pref, "Sprite\\Frame\\Size U (0..1)"), &m_Frame.m_fTexSize.x, EPS_S, 1.f, 0.001f, 8);
            P->OnChangeEvent.bind(this, &PS::CPEDef::OnFrameResize);
            PHelper().CreateFloat(items, PrepareKey(pref, "Sprite\\Frame\\Size V (0..1)"), &m_Frame.m_fTexSize.y, EPS_S, 1.f, 0.001f, 8);
            // animate
            P = PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Animated"), &m_Flags, dfAnimated);
            P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
            if (m_Flags.is(dfAnimated))
            {
                PHelper().CreateFlag32(items, PrepareKey(pref, "Sprite\\Animated\\Random Playback"), &m_Flags, dfRandomPlayback);
                PHelper().CreateFloat(items, PrepareKey(pref, "Sprite\\Animated\\Speed"), &m_Frame.m_fSpeed, 0.f, 1000.f);
            }
        }
    }
    // align to path
    P = PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Align To Path"), &m_Flags, dfAlignToPath);
    P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
    if (m_Flags.is(dfAlignToPath))
    {
        PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Align To Path\\Face Align"), &m_Flags, dfFaceAlign);
        PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Align To Path\\Default World Align"), &m_Flags, dfWorldAlign);
        PHelper().CreateAngle3(items, PrepareKey(pref, "Movement\\Align To Path\\Default Rotate"), &m_APDefaultRotation);
    }
    // velocity scale
    P = PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Velocity Scale"), &m_Flags, dfVelocityScale);
    P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
    if (m_Flags.is(dfVelocityScale))
        PHelper().CreateVector(items, PrepareKey(pref, "Movement\\Velocity Scale\\Value"), &m_VelocityScale, -1000.f, 1000.f);
    // collision
    P = PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Collision"), &m_Flags, dfCollision);
    P->OnChangeEvent.bind(this, &PS::CPEDef::OnFlagChange);
    FloatValue* V = 0;
    if (m_Flags.is(dfCollision))
    {
        PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Collision\\Collide With Dynamic"), &m_Flags, dfCollisionDyn);
        PHelper().CreateFlag32(items, PrepareKey(pref, "Movement\\Collision\\Destroy On Contact"), &m_Flags, dfCollisionDel);
        V = PHelper().CreateFloat(items, PrepareKey(pref, "Movement\\Collision\\Friction"), &m_fCollideOneMinusFriction, 0.f, 1.f);
        V->OnBeforeEditEvent.bind(this, &PS::CPEDef::CollisionFrictionOnBeforeEdit);
        V->OnAfterEditEvent.bind(this, &PS::CPEDef::CollisionFrictionOnAfterEdit);
        V->Owner()->OnDrawTextEvent.bind(this, &PS::CPEDef::CollisionFrictionOnDraw);
        PHelper().CreateFloat(items, PrepareKey(pref, "Movement\\Collision\\Resilence"), &m_fCollideResilience, 0.f, 1.f);
        V = PHelper().CreateFloat(items, PrepareKey(pref, "Movement\\Collision\\Cutoff"), &m_fCollideSqrCutoff, 0.f, P_MAXFLOAT);
        V->OnBeforeEditEvent.bind(this, &PS::CPEDef::CollisionCutoffOnBeforeEdit);
        V->OnAfterEditEvent.bind(this, &PS::CPEDef::CollisionCutoffOnAfterEdit);
        V->Owner()->OnDrawTextEvent.bind(this, &PS::CPEDef::CollisionCutoffOnDraw);
    }
    // actions
    B = ::PHelper().CreateButton(items, PrepareKey(pref, "Actions\\Edit"), "Append", ButtonValue::flFirstOnly);
    B->OnBtnClickEvent.bind(this, &PS::CPEDef::OnActionsClick);
    for (EPAVecIt s_it = PTools->Actions.Items().begin(); s_it != PTools->Actions.Items().end(); s_it++)
    {
        u32          clr       = (*s_it)->flags.is(EParticleAction::flEnabled) ? 0xFF000000 : 0xFFC0C0C0;
        shared_str   a_pref    = PrepareKey(pref, "Actions", make_string("%s (%s)", *(*s_it)->actionType, *(*s_it)->actionName).c_str());

        ButtonValue* B         = PHelper().CreateButton(items, a_pref, "Up,Down,Remove", ButtonValue::flFirstOnly);
        B->tag                 = (s_it - PTools->Actions.Items().begin());
        B->Owner()->prop_color = clr;
        B->OnBtnClickEvent.bind(this, &PS::CPEDef::OnActionEditClick);

        RTextValue* R;
        R = PHelper().CreateRText(items, PrepareKey(a_pref.c_str(), "Name"), &(*s_it)->actionName);
        R->OnAfterEditEvent.bind(this, &PS::CPEDef::OnAfterActionNameEdit);
        R->Owner()->prop_color = clr;
        (*s_it)->FillProp(items, a_pref.c_str(), clr);
    }
}
bool PS::CPEDef::Validate(bool bMsg)
{
    CParticleActions Local;
    if (!Local.Load(*this))
    {
        if (bMsg)
            Msg("! '%s': editor actions unavailable.", *m_Name);
        return false;
    }
    for (auto Action : Local.Items())
        if (Action->type == PAPI::PAKillOldID && Action->flags.is(EParticleAction::flEnabled))
            return true;
    if (bMsg)
        Msg("! '%s': no active 'Kill Old' action.", *m_Name);
    return false;
}
