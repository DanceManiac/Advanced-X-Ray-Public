// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Light/ELight.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Light/ELight.h"
#include "../../Tools/Light/ESceneLightTools.h"
#include "../../../UI/Tools/UILightTool.h"

static const u32 LIGHT_VERSION = 0x0011;

enum
{
    LIGHT_CHUNK_VERSION      = 0xB411,
    LIGHT_CHUNK_FLAG         = 0xB413,
    LIGHT_CHUNK_BRIGHTNESS   = 0xB425,
    LIGHT_CHUNK_D3D_PARAMS   = 0xB435,
    LIGHT_CHUNK_USE_IN_D3D   = 0xB436,
    LIGHT_CHUNK_ROTATE       = 0xB437,
    LIGHT_CHUNK_ANIMREF      = 0xB438,
    LIGHT_CHUNK_SPOT_TEXTURE = 0xB439,
    LIGHT_CHUNK_FUZZY_DATA   = 0xB440,
    LIGHT_CHUNK_LCONTROL     = 0xB441,
    LIGHT_CHUNK_PARAMS       = 0xB442,
};

#define VIS_RADIUS     0.25f
#define SEL_COLOR      0xFFFFFFFF
#define NORM_COLOR     0xFFFFFF00
#define NORM_DYN_COLOR 0xFF00FF00
#define LOCK_COLOR     0xFFFF0000

CLight::CLight(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}

void CLight::Bind(const CLightData& Data, int Part)
{
    save_id = Part;
    m_Type = ELight::EType(Data.m_Type);
    xr_delete(m_FuzzyData);
    if (Data.m_Flags.is(ELight::flPointFuzzy))
        m_FuzzyData = xr_new<SFuzzyData>(Data.Fuzzy);
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    SourceFields = Data.Fields;
    m_UseInD3D = Data.m_UseInD3D;
    m_AnimRef = Data.m_AnimRef;
    m_Color = Data.m_Color;
    m_Brightness = Data.m_Brightness;
    m_Range = Data.m_Range;
    m_Attenuation0 = Data.m_Attenuation0;
    m_Attenuation1 = Data.m_Attenuation1;
    m_Attenuation2 = Data.m_Attenuation2;
    m_Cone = Data.m_Cone;
    m_VirtualSize = Data.m_VirtualSize;
    m_FalloffTex = Data.m_FalloffTex;
    m_LControl = Data.m_LControl;
    m_Flags = Data.m_Flags;
    UpdateTransform(true);
}

void CLight::Capture(CLightData& Data) const
{
    Data.Name = FName;
    Data.m_Type = m_Type;
    if (m_FuzzyData)
        Data.Fuzzy = *m_FuzzyData;
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = FScale;
    Data.Fields = SourceFields;
    Data.m_UseInD3D = m_UseInD3D;
    Data.m_AnimRef = m_AnimRef;
    Data.m_Color = m_Color;
    Data.m_Brightness = m_Brightness;
    Data.m_Range = m_Range;
    Data.m_Attenuation0 = m_Attenuation0;
    Data.m_Attenuation1 = m_Attenuation1;
    Data.m_Attenuation2 = m_Attenuation2;
    Data.m_Cone = m_Cone;
    Data.m_VirtualSize = m_VirtualSize;
    Data.m_FalloffTex = m_FalloffTex;
    Data.m_LControl = m_LControl;
    Data.m_Flags = m_Flags;
}

void CLight::Construct(LPVOID data)
{
    FClassID    = OBJCLASS_LIGHT;

    m_UseInD3D  = TRUE;

    m_FuzzyData = 0;

    m_Type      = ELight::ltPoint;
    m_Color.set(1.f, 1.f, 1.f, 0);
    m_Brightness   = 1.f;
    m_Attenuation0 = 1.f;
    m_Attenuation1 = 0.f;
    m_Attenuation2 = 0.f;
    m_Range        = 8.f;
    m_Cone         = PI_DIV_8;

    m_VirtualSize  = 0.f;

    m_AnimRef = "";
    m_LControl     = 0;

    m_Flags.assign(ELight::flAffectStatic);
}

CLight::~CLight()
{
    xr_delete(m_FuzzyData);
}

void CLight::OnUpdateTransform()
{
    FScale.set(1.f, 1.f, 1.f);
    inherited::OnUpdateTransform();
}

void CLight::CopyFrom(CLight* src)
{
    CLightData Data;
    src->Capture(Data);
    Data.Name = FName;
    Bind(Data, save_id);
}

void CLight::AffectD3D(BOOL flag)
{
    m_UseInD3D = flag;
    UI->UpdateScene();
}

bool CLight::GetBox(Fbox& box)
{
    box.set(GetPosition(), GetPosition());
    box.min.sub(m_Range);
    box.max.add(m_Range);
    return true;
}

void CLight::Render(int priority, bool strictB2F)
{
    inherited::Render(priority, strictB2F);
    if ((1 == priority) && (false == strictB2F))
    {
        DRender->CacheSetXformWorld(Fidentity);
        u32 clr = Selected() ? SEL_COLOR : (m_Flags.is(ELight::flAffectDynamic) ? NORM_DYN_COLOR : NORM_COLOR);
        switch (m_Type)
        {
            case ELight::ltPoint:
                if (Selected())
                    DU->DrawLineSphere(GetPosition(), m_Range, clr, true);

                DU->DrawPointLight(GetPosition(), VIS_RADIUS, clr);
                if (m_Flags.is(ELight::flPointFuzzy))
                {
                    VERIFY(m_FuzzyData);
                    for (FvectorIt it = m_FuzzyData->m_Positions.begin(); it != m_FuzzyData->m_Positions.end(); it++)
                    {
                        Fvector tmp;
                        _Transform().transform_tiny(tmp, *it);
                        DU->DrawPointLight(tmp, VIS_RADIUS / 6, clr);
                    }
                }
                break;
            case ELight::ltSpot:
            {
                //			Fvector dir;
                //			dir.setHP		(GetRotation().y,GetRotation().x);
                //			DU.DrawCone		(Fidentity, GetPosition(), dir, Selected()?m_Range:VIS_RADIUS, radius2, clr,
                //true, false);
                if (Selected())
                    DU->DrawSpotLight(GetPosition(), FTransformR.k, m_Range, m_Cone, clr);
                else
                    DU->DrawSpotLight(GetPosition(), FTransformR.k, VIS_RADIUS, m_Cone, clr);
            }
            break;
            default:
                return;
        }
        ESceneLightTool* lt = dynamic_cast<ESceneLightTool*>(FParentTools);
        VERIFY(lt);

        if (lt->m_Flags.is(ESceneLightTool::flShowControlName))
        {
            Fvector D;
            D.sub(Device.vCameraPosition, GetPosition());
            float dist = D.normalize_magn();
            if (GetLControlName() && !LUI->Scene.RayPickObject(dist, GetPosition(), D, OBJCLASS_SCENEOBJECT, 0, 0))
                DU->OutText(GetPosition(), GetLControlName(), 0xffffffff, 0xff000000);
        }
    }
    else if ((1 == priority) && (true == strictB2F))
    {

        DRender->CacheSetXformWorld(Fidentity);
        switch (m_Type)
        {
            case ELight::ltPoint:
                if (m_Flags.is(ELight::flPointFuzzy))
                {
                    u32 clr            = Selected() ? SEL_COLOR : (m_Flags.is(ELight::flAffectDynamic) ? NORM_DYN_COLOR : NORM_COLOR);
                    clr                = subst_alpha(clr, 0x40);
                    const Fvector zero = {0.f, 0.f, 0.f};
                    VERIFY(m_FuzzyData);
                    switch (m_FuzzyData->m_ShapeType)
                    {
                        case CLight::SFuzzyData::fstSphere:
                            DU->DrawSphere(_Transform(), zero, m_FuzzyData->m_SphereRadius, clr, clr, true, true);
                            break;
                        case CLight::SFuzzyData::fstBox:
                            DU->DrawAABB(_Transform(), zero, m_FuzzyData->m_BoxDimension, clr, clr, true, true);
                            break;
                    }
                }
                break;
            case ELight::ltSpot:
                break;
            default:
                return;
        }
    }
}

bool CLight::FrustumPick(const CFrustum& frustum)
{
    //    return (frustum.testSphere(m_Position,m_Range))?true:false;
    Fvector Center = GetPosition();
    return (frustum.testSphere_dirty(Center, VIS_RADIUS)) ? true : false;
}

bool CLight::RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf)
{
    Fvector ray2;
    ray2.sub(GetPosition(), start);

    float d = ray2.dotproduct(direction);
    if (d > 0)
    {
        float d2 = ray2.magnitude();
        if (((d2 * d2 - d * d) < (VIS_RADIUS * VIS_RADIUS)) && (d > VIS_RADIUS))
        {
            if (d < distance)
            {
                distance = d;
                return true;
            }
        }
    }
    return false;
}

void CLight::OnFrame()
{
    inherited::OnFrame();
}

void CLight::Update()
{
    UpdateTransform();
}

LPCSTR CLight::GetLControlName()
{
    ESceneLightTool* lt = dynamic_cast<ESceneLightTool*>(FParentTools);
    VERIFY(lt);
    xr_rtoken* lc = lt->FindLightControl(m_LControl);
    return lc ? *lc->name : 0;
}

void CLight::OnNeedUpdate(PropValue* value)
{
    Update();
}

bool CLight::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    switch (m_Type)
    {
        case ELight::ltPoint:
            inf->light_point_cnt++;
            break;
        case ELight::ltSpot:
            inf->light_spot_cnt++;
            break;
    }

    switch (m_Type)
    {
        case ELight::ltPoint:
        case ELight::ltSpot:
            if (m_Flags.is(ELight::flAffectStatic))
                inf->light_static_cnt++;
            if (m_Flags.is(ELight::flAffectDynamic))
                inf->light_dynamic_cnt++;
            if (m_Flags.is(ELight::flProcedural))
                inf->light_procedural_cnt++;
            if (m_Flags.is(ELight::flBreaking))
                inf->light_breakable_cnt++;
            break;
    }
    return true;
}
