// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry
#include "../../../xrECore/Engine/EditorMotion.h"
#include "CustomObject.h"
#include "../../../../xrEngine/device.h"
#include "../UI_LevelMain.h"
#include "../../../xrECore/Editor/EditorPreferences.h"
#include "../../../../Include/xrRender/DrawUtils.h"
#include "../../UI/UIPropertiesModal.h"

void CCustomObject::OnMotionableChange(PropValue* sender)
{
    if (m_CO_Flags.is(flMotion))
    {
        m_Motion       = xr_new<COMotion>();
        m_MotionParams = xr_new<SAnimParams>();
    }
    else
    {
        xr_delete(m_Motion);
        xr_delete(m_MotionParams);
    }
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CCustomObject::AnimationCreateKey(float t)
{
    Fvector R;
    R.set(-GetRotation().x, -GetRotation().y, -GetRotation().z);
    m_Motion->CreateKey(t, GetPosition(), R);
}

void CCustomObject::AnimationDeleteKey(float t)
{
    m_Motion->DeleteKey(t);
}

// float speed = 0.f;
void CCustomObject::AnimationUpdate(float t)
{
    Fvector R, P, r;
    m_Motion->_Evaluate(t, P, r);
    R.set(-r.x, -r.y, -r.z);

    SetPosition(P);
    SetRotation(R);
    BOOL bAK = m_CO_Flags.is(flAutoKey);
    m_CO_Flags.set(flAutoKey, FALSE);
    UpdateTransform(true);
    m_CO_Flags.set(flAutoKey, bAK);
    if (m_CO_Flags.is(flCameraView))
        UI->Camera.Set(-r.y, -r.x, -r.z, P.x, P.y, P.z);
}

void CCustomObject::AnimationOnFrame()
{
    VERIFY(m_Motion);

    if (Selected() && m_MotionParams->bPlay)
    {
        AnimationUpdate(m_MotionParams->Frame());
        m_MotionParams->Update(Device.fTimeDelta, 1.f, true);
    }
}

void CCustomObject::AnimationDrawPath()
{
    VERIFY(m_Motion);
    if (EPrefs->object_flags.is(epoDrawAnimPath))
        DrawMotionPath(*m_Motion);
}

// Stock CObjectAnimator::DrawPath and scene object paths use the same SDK draw utilities.
void CCustomObject::DrawMotionPath(COMotion& Motion)
{
    const float Fps = Motion.FPS();
    if (!std::isfinite(Fps) || Fps <= 0.f)
        return;
    const double Start = Motion.FrameStart() / double(Fps);
    const double End = Motion.FrameEnd() / double(Fps);
    const u32 Color = 0xffffffff;
    Fvector Position, Rotation, Previous;
    bool First = true;
    for (double Time = Start; Time <= End + EPS_L; Time += 1. / 30.)
    {
        Motion._Evaluate(float(Time), Position, Rotation);
        if (!First)
            DU->DrawLine(Previous, Position, Color);
        Previous = Position;
        First = false;
    }
    for (auto Key : Motion.Envelope()->keys)
    {
        Motion._Evaluate(Key->time, Position, Rotation);
        if (UI->Camera.GetPosition().distance_to_sqr(Position) < 50.f * 50.f)
        {
            DU->DrawCross(Position, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, Color, false);
            string64 Label;
            xr_sprintf(Label, "K: %3.3f", Key->time);
            DU->OutText(Position, Label, Color, 0x00000000);
        }
    }
}

void CCustomObject::OnMotionControlClick(ButtonValue* value, bool& bModif, bool& bSafe)
{
    ButtonValue* B = dynamic_cast<ButtonValue*>(value);
    R_ASSERT(B);
    switch (B->btn_num)
    {
        case 0:
        {
            m_MotionParams->t_current = m_MotionParams->min_t;
            m_MotionParams->tmp       = m_MotionParams->t_current;

            m_MotionParams->bPlay     = FALSE;
        }
        break;
        case 1:
        {
            float min_k;
            float max_k;
            m_Motion->FindNearestKey(m_MotionParams->t_current, min_k, max_k);
            m_MotionParams->t_current = min_k;
            m_MotionParams->tmp       = m_MotionParams->t_current;
            m_MotionParams->bPlay     = FALSE;
        }
        break;
        case 2:
        {
            m_MotionParams->t_current -= 1.f / 30.f;
            m_MotionParams->tmp   = m_MotionParams->t_current;
            m_MotionParams->bPlay = FALSE;
        }
        break;
        case 3:
        {
            m_MotionParams->bPlay = TRUE;
        }
        break;
        case 4:
        {
            m_MotionParams->bPlay = FALSE;
        }
        break;
        case 5:
        {
            m_MotionParams->t_current += 1.f / 30.f;
            m_MotionParams->tmp   = m_MotionParams->t_current;
            m_MotionParams->bPlay = FALSE;
        }
        break;
        case 6:
        {
            float min_k;
            float max_k;
            m_Motion->FindNearestKey(m_MotionParams->t_current, min_k, max_k);
            m_MotionParams->t_current = max_k;
            m_MotionParams->tmp       = m_MotionParams->t_current;
            m_MotionParams->bPlay     = FALSE;
        }
        break;
        case 7:
        {
            m_MotionParams->t_current = m_MotionParams->max_t;
            m_MotionParams->tmp       = m_MotionParams->t_current;
            m_MotionParams->bPlay     = FALSE;
        }
        break;
    }
    AnimationUpdate(m_MotionParams->Frame());
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    bModif = false;
}
void CCustomObject::OnDrawUI()
{
    switch (m_ButtonId)
    {
        case 2:
        {
            bool ok = false;
            if (UIPropertiesModal::GetResult(ok))
            {
                if (ok)
                {
                    m_Motion->ScaleKeys(m_FromTime, m_ToTime, m_ScaleFactor);
                }
                float mx;
                m_Motion->GetLength(0, &mx);
                if (m_MotionParams->max_t < mx)
                {
                    m_MotionParams->max_t = mx;
                    m_Motion->SetParam(m_MotionParams->min_t * 30.f, m_MotionParams->max_t * 30.f, 30.f);
                }
                UI->seqDrawUI.Remove(this);
                m_ButtonId = 0;
            }
            UIPropertiesModal::Update();
        }
        break;
        case 3:
        {
            bool ok = false;
            if (UIPropertiesModal::GetResult(ok))
            {
                if (ok)
                {
                    m_Motion->NormalizeKeys(m_FromTime, m_ToTime, m_Speed);
                }
                float mx;
                m_Motion->GetLength(0, &mx);
                if (m_MotionParams->max_t < mx)
                {
                    m_MotionParams->max_t = mx;
                    m_Motion->SetParam(m_MotionParams->min_t * 30.f, m_MotionParams->max_t * 30.f, 30.f);
                }
                UI->seqDrawUI.Remove(this);
                m_ButtonId = 0;
            }
            UIPropertiesModal::Update();
        }
        break;
    }
}
void CCustomObject::OnMotionCommandsClick(ButtonValue* value, bool& bModif, bool& bSafe)
{
    ButtonValue* B = dynamic_cast<ButtonValue*>(value);
    R_ASSERT(B);
    switch (B->btn_num)
    {
        case 0:
            AnimationCreateKey(m_MotionParams->t_current);
            break;
        case 1:
            AnimationDeleteKey(m_MotionParams->t_current);
            break;
        case 2:
        {
            PropItemVec items;
            m_FromTime    = m_MotionParams->min_t;
            m_ToTime      = m_MotionParams->max_t;
            m_ScaleFactor = 1.f;
            PHelper().CreateFloat(items, "From Time", &m_FromTime, m_FromTime, m_ToTime, 1.f / 30.f, 3);
            PHelper().CreateFloat(items, "To Time", &m_ToTime, m_FromTime, m_ToTime, 1.f / 30.f, 3);
            PHelper().CreateFloat(items, "Scale", &m_ScaleFactor, -1000.f, 1000.f);
            UIPropertiesModal::Show(items);
            m_ButtonId = 2;
            UI->seqDrawUI.Add(this);
        }
        break;
        case 3:
        {
            m_ButtonId = 3;
            PropItemVec items;
            m_FromTime = m_MotionParams->min_t;
            m_ToTime   = m_MotionParams->max_t;
            m_Speed    = 5.f;
            PHelper().CreateFloat(items, "From Time", &m_FromTime, m_FromTime, m_ToTime, 1.f / 30.f, 3);
            PHelper().CreateFloat(items, "To Time", &m_ToTime, m_FromTime, m_ToTime, 1.f / 30.f, 3);
            PHelper().CreateFloat(items, "Speed (m/sec)", &m_Speed, 0.f, 100.f);
            UIPropertiesModal::Show(items);
            UI->seqDrawUI.Add(this);
        }
        break;
        case 4:
        {
            float mn, mx;
            m_Motion->GetLength(&mn, &mx);
            m_MotionParams->min_t = mn;
            m_MotionParams->max_t = mx;
            m_Motion->SetParam(mn * 30.f, mx * 30.f, 30.f);
        }
        break;
    }
    AnimationUpdate(m_MotionParams->Frame());
    bModif = true;
}

void CCustomObject::OnMotionFilesClick(ButtonValue* value, bool& bModif, bool& bSafe)
{
    ButtonValue* B = dynamic_cast<ButtonValue*>(value);
    R_ASSERT(B);
    bModif = false;
    xr_string fn;
    switch (B->btn_num)
    {
        case 0:
            if (EFS.GetOpenName("$sdk_anims$", fn))
            {
                m_Motion->LoadMotion(fn.c_str());
                m_MotionParams->Set(m_Motion);
                AnimationUpdate(m_MotionParams->Frame());
                bModif = true;
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
            }
            break;
        case 1:
            if (EFS.GetSaveName("$sdk_anims$", fn))
                m_Motion->SaveMotion(fn.c_str());
            break;
    }
}

void CCustomObject::OnMotionFrameChange(PropValue* value)
{
    m_Motion->SetParam(m_MotionParams->min_t * 30.f, m_MotionParams->max_t * 30.f, 30.f);
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CCustomObject::OnMotionKeyTimeChange(PropValue* value)
{
    float   t = m_MotionParams->tmp;
    Fvector P, R;

    m_Motion->_Evaluate(m_MotionParams->t_current, P, R);

    m_Motion->DeleteKey(m_MotionParams->t_current);
    m_Motion->CreateKey(t, P, R);
}

void CCustomObject::OnMotionCurrentFrameChange(PropValue* value)
{
    if (m_MotionParams->t_current < m_MotionParams->min_t)
        m_MotionParams->min_t = m_MotionParams->t_current;

    else if (m_MotionParams->t_current > m_MotionParams->max_t)
        m_MotionParams->max_t = m_MotionParams->t_current;

    m_Motion->SetParam(m_MotionParams->min_t * 30.f, m_MotionParams->max_t * 30.f, 30.f);
    m_MotionParams->bPlay = FALSE;
    AnimationUpdate(m_MotionParams->Frame());
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CCustomObject::OnMotionCameraViewChange(PropValue* value)
{
    if (m_CO_Flags.is(flCameraView))
        AnimationUpdate(m_MotionParams->Frame());
}

void CCustomObject::OnTransformChange(PropValue* value)
{
    UpdateTransform();
}

void CCustomObject::AnimationFillProp(LPCSTR pref, PropItemVec& items)
{
    PropValue* V = PHelper().CreateFlag32(items, PrepareKey(pref, "Flags\\Motionable"), &m_CO_Flags, flMotion);
    V->OnChangeEvent.bind(this, &CCustomObject::OnMotionableChange);
    if (Motionable())
    {
        PHelper().CreateCaption(items, PrepareKey(pref, "Motion\\Hint"), "Make KEY only on Parent CS");
        ButtonValue* B = PHelper().CreateButton(items, PrepareKey(pref, "Motion\\Files"), "Import,Export", 0);
        B->OnBtnClickEvent.bind(this, &CCustomObject::OnMotionFilesClick);
        B = PHelper().CreateButton(items, PrepareKey(pref, "Motion\\Commands"), "+ K,- K,Scale,Norm,Clamp", 0);
        B->OnBtnClickEvent.bind(this, &CCustomObject::OnMotionCommandsClick);
        B = PHelper().CreateButton(items, PrepareKey(pref, "Motion\\Controls"), " |<<, +<<, <<, >, ||, >>, >>+, >>|", 0);
        B->OnBtnClickEvent.bind(this, &CCustomObject::OnMotionControlClick);
        PHelper().CreateFlag32(items, PrepareKey(pref, "Motion\\Flags\\Auto Key"), &m_CO_Flags, flAutoKey);
        V = PHelper().CreateFlag32(items, PrepareKey(pref, "Motion\\Flags\\Camera View"), &m_CO_Flags, flCameraView);
        V->OnChangeEvent.bind(this, &CCustomObject::OnMotionCameraViewChange);
        V = PHelper().CreateFloat(items, PrepareKey(pref, "Motion\\Start Frame (sec)"), &m_MotionParams->min_t, -10000.f, m_MotionParams->max_t, 1.f / 30.f, 3);
        V->OnChangeEvent.bind(this, &CCustomObject::OnMotionFrameChange);
        V = PHelper().CreateFloat(items, PrepareKey(pref, "Motion\\End Frame (sec)"), &m_MotionParams->max_t, m_MotionParams->min_t, 10000.f, 1.f / 30.f, 3);
        V->OnChangeEvent.bind(this, &CCustomObject::OnMotionFrameChange);
        V = PHelper().CreateFloat(items, PrepareKey(pref, "Motion\\Current Frame (sec)"), &m_MotionParams->t_current, -10000.f, 10000.f, 1.f / 30.f, 3);
        V->OnChangeEvent.bind(this, &CCustomObject::OnMotionCurrentFrameChange);

        V = PHelper().CreateFloat(items, PrepareKey(pref, "Motion\\ChangeKeyTime(sec)"), &m_MotionParams->tmp, -10000.f, 10000.f, 1.f / 30.f, 3);
        V->OnChangeEvent.bind(this, &CCustomObject::OnMotionKeyTimeChange);

        PHelper().CreateCaption(items, PrepareKey(pref, "Motion\\Key Count"), shared_str().printf("%d", m_Motion->KeyCount()));
        const float Length = m_Motion->GetLength();
        const int Seconds = iFloor(Length);
        PHelper().CreateCaption(items, "Motion\\Length (sec)[Old]", shared_str().printf("%02d:%02d:%02d.%03d",
            Seconds / 3600, Seconds / 60 % 60, Seconds % 60, iFloor((Length - Seconds) * 1000.f)));
        PHelper().CreateCaption(items, PrepareKey(pref, "Motion\\Length (sec)"), shared_str().printf("%3.2f", m_Motion->GetLength()));
    }
}
