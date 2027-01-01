// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Glow/glow.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../Entry/Glow/glow.h"
#include "../../Tools/Glow/ESceneGlowTools.h"

#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../Include/xrRender/RenderFactory.h"

#include "../../../Scene/SceneSummaryInfo.h"
#define GLOW_VERSION       0x0012

#define GLOW_CHUNK_VERSION 0xC411
#define GLOW_CHUNK_PARAMS  0xC413
#define GLOW_CHUNK_SHADER  0xC414
#define GLOW_CHUNK_TEXTURE 0xC415
#define GLOW_CHUNK_FLAGS   0xC416

#define VIS_RADIUS         0.25f

CGlow::CGlow(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}

void CGlow::Construct(LPVOID data)
{
    FClassID   = OBJCLASS_GLOW;

    m_fRadius  = 0.5f;
    m_bDefLoad = false;
    m_Flags.zero();
    m_ShaderName = "effects\\glow";
}

CGlow::~CGlow()
{
    OnDeviceDestroy();
}

void CGlow::OnDeviceCreate()
{
    if (m_bDefLoad)
        return;
    // создать заново shaders
    if (m_TexName.size() && m_ShaderName.size())
    {
        m_GShader = RenderFactory->CreateUIShader();
        m_GShader->create(*m_ShaderName, *m_TexName, true);
    }
    m_bDefLoad = true;
}

void CGlow::OnDeviceDestroy()
{
    m_bDefLoad = false;
    // удалить shaders
    if (m_GShader)
    {
        RenderFactory->DestroyUIShader(m_GShader);
        m_GShader = nullptr;
    }
}

void CGlow::ShaderChange(PropValue* value)
{
    OnDeviceDestroy();
}

bool CGlow::GetBox(Fbox& box)
{
    box.set(GetPosition(), GetPosition());
    box.min.sub(m_fRadius);
    box.max.add(m_fRadius);
    return true;
}

void CGlow::Bind(const CGlowData& Data, int Part)
{
    save_id = Part;
    SourceFields = Data.Fields;
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    m_TexName = Data.m_TexName;
    m_ShaderName = Data.m_ShaderName;
    m_fRadius = Data.m_fRadius;
    m_Flags.assign(u8(Data.m_Flags.get()));
    UpdateTransform(true);
}

void CGlow::Capture(CGlowData& Data) const
{
    Data.Fields = SourceFields;
    Data.Name = FName;
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = GetScale();
    Data.m_TexName = m_TexName;
    Data.m_ShaderName = m_ShaderName;
    Data.m_fRadius = m_fRadius;
    Data.m_Flags.assign(m_Flags.get());
}

// HybridXRay CTLSprite::Render. Supply world corners. R4 projects them for screen-space sprite materials.
void CGlow::RenderSprite(const Fvector& Center, float Radius, bool Fixed, IUIShader* Shader)
{
    Fvector Offset;
    Offset.sub(Center, Device.vCameraPosition);
    const float Distance = Offset.dotproduct(Device.vCameraDirection);
    if (Distance <= EPS_S || !Shader || !Shader->inited())
        return;
    const float Width = (Fixed ? Distance : 2.f) * Radius / Device.mProject._11;
    UIRender->SetShader(*Shader);
    UIRender->StartPrimitive(4, IUIRender::ptTriStrip, IUIRender::pttLIT);
    for (int Corner = 0; Corner < 4; ++Corner)
    {
        const float U = float(Corner >> 1);
        const float V = float(1 - (Corner & 1));
        Fvector P = Center;
        P.mad(Device.vCameraRight, (2.f * U - 1.f) * Width);
        P.mad(Device.vCameraTop, (1.f - 2.f * V) * Width);
        UIRender->PushPoint(P.x, P.y, P.z, 0xffffffff, U, V);
    }
    UIRender->FlushPrimitive();
}

void CGlow::Render(int priority, bool strictB2F)
{
    if (priority != 1 || !strictB2F)
        return;
    if (!m_bDefLoad)
        OnDeviceCreate();
    auto Tool = static_cast<ESceneGlowTool*>(FParentTools);
    UIRender->CacheSetXformWorld(Fidentity);
    bool Visible = true;
    if (Tool->m_Flags.is(ESceneGlowTool::flTestVisibility))
    {
        Fvector D;
        D.sub(Device.vCameraPosition, GetPosition());
        float Dist = D.magnitude();
        if (Dist > EPS_S)
        {
            D.div(Dist);
            Visible = !LUI->Scene.RayPickObject(Dist, GetPosition(), D, OBJCLASS_SCENEOBJECT, nullptr, nullptr);
        }
    }
    if (Visible)
        RenderSprite(GetPosition(), m_fRadius, m_Flags.is(gfFixedSize), m_GShader);
    if (!m_GShader || Tool->m_Flags.is(ESceneGlowTool::flTestVisibility))
        DU->DrawRomboid(GetPosition(), VIS_RADIUS, 0xFFFF8507);
    if (Selected())
    {
        Fbox bb;
        GetBox(bb);
        u32 clr = 0xffffffff;
        DU->DrawSelectionBoxB(bb, &clr);
        if (Tool->m_Flags.is(ESceneGlowTool::flDrawCross))
        {
            Fvector sz;
            bb.getradius(sz);
            DU->DrawCross(GetPosition(), sz.x, sz.y, sz.z, sz.x, sz.y, sz.z, clr, false);
        }
    }
}

bool CGlow::FrustumPick(const CFrustum& frustum)
{
    Fvector Center = GetPosition();
    return (frustum.testSphere_dirty(Center, m_fRadius)) ? true : false;
}

bool CGlow::RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf)
{
    Fvector ray2;
    ray2.sub(GetPosition(), start);

    float d = ray2.dotproduct(direction);
    if (d > 0)
    {
        float d2 = ray2.magnitude();
        if (((d2 * d2 - d * d) < (m_fRadius * m_fRadius)) && (d > m_fRadius))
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

bool CGlow::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");

    if (version != GLOW_VERSION)
    {
        Msg( "CGlow: Unsupported version.");
        return false;
    }

    if (!CCustomObject::LoadLTX(ini, sect_name))
        return false;

    m_ShaderName = ini.r_string(sect_name, "shader_name");

    m_TexName    = ini.r_string(sect_name, "texture_name");

    m_fRadius    = ini.r_float(sect_name, "radius");

    m_Flags.assign(ini.r_u32(sect_name, "flags"));

    return true;
}

void CGlow::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    CCustomObject::SaveLTX(ini, sect_name);

    ini.w_u16(sect_name, "version", GLOW_VERSION);

    ini.w_float(sect_name, "radius", m_fRadius);

    ini.w_string(sect_name, "shader_name", m_ShaderName.c_str());

    ini.w_string(sect_name, "texture_name", m_TexName.c_str());

    ini.w_u16(sect_name, "flags", m_Flags.get());
}

bool CGlow::LoadStream(IReader& F)
{
    u16 version = 0;

    if (!F.r_chunk(GLOW_CHUNK_VERSION, &version))
        return false;
    if ((version != 0x0011) && (version != GLOW_VERSION))
    {
        Msg( "CGlow: Unsupported version.");
        return false;
    }

    if (!CCustomObject::LoadStream(F))
        return false;

    if (F.find_chunk(GLOW_CHUNK_SHADER))
    {
        F.r_stringZ(m_ShaderName);
    }

    if (!F.find_chunk(GLOW_CHUNK_TEXTURE))
        return false;
    F.r_stringZ(m_TexName);

    if (F.find_chunk(GLOW_CHUNK_PARAMS) < (version == 0x0011 ? 16u : 4u))
        return false;
    m_fRadius = F.r_float();
    if (version == 0x0011)
    {
        F.r_fvector3(FPosition);
        UpdateTransform();
    }

    if (F.find_chunk(GLOW_CHUNK_FLAGS))
        m_Flags.assign(F.r_u16());

    return true;
}

void CGlow::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);

    F.open_chunk(GLOW_CHUNK_VERSION);
    F.w_u16(GLOW_VERSION);
    F.close_chunk();

    F.open_chunk(GLOW_CHUNK_PARAMS);
    F.w_float(m_fRadius);
    F.close_chunk();

    F.open_chunk(GLOW_CHUNK_SHADER);
    F.w_stringZ(m_ShaderName);
    F.close_chunk();

    F.open_chunk(GLOW_CHUNK_TEXTURE);
    F.w_stringZ(m_TexName);
    F.close_chunk();

    F.open_chunk(GLOW_CHUNK_FLAGS);
    F.w_u16(m_Flags.get());
    F.close_chunk();
}

void CGlow::FillProp(LPCSTR pref, PropItemVec& items)
{
    inherited::FillProp(pref, items);
    PropValue* V = 0;
    V            = PHelper().CreateChoose(items, PrepareKey(pref, "Texture"), &m_TexName, smTexture);
    V->OnChangeEvent.bind(this, &CGlow::ShaderChange);
    V = PHelper().CreateChoose(items, PrepareKey(pref, "Shader"), &m_ShaderName, smEShader);
    V->OnChangeEvent.bind(this, &CGlow::ShaderChange);
    PHelper().CreateFloat(items, PrepareKey(pref, "Radius"), &m_fRadius, 0.01f, 10000.f);
    //.	PHelper().CreateFlag<Flags8>(items,PHelper().PrepareKey(pref,"Fixed size"),	&m_Flags, 		gfFixedSize);
}

bool CGlow::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    xr_string temp = m_TexName.size() ? EFS.ChangeFileExt(*m_TexName, "") : "";
    xr_strlwr(temp);
    if (m_TexName.size())
        inf->AppendTexture(temp.c_str(), SSceneSummary::sttGlow, 0, 0, "$GLOW$");
    inf->glow_cnt++;
    return true;
}
