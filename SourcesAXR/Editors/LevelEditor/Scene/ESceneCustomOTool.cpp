// Roman-n/HybridXRay e9e52c53: CustomObject.cpp, ELight_IO.cpp and glow.cpp.
// The animation is kept by name, as the shader workspace can reload its library.
#include "../../../xrCore/xrCore.h"
#include "ESceneCustomOTool.h"

bool CCustomObjectData::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    for (LPCSTR Field : { "name", "position", "rotation", "scale", "version", "clsid" })
        if (!Ini.line_exist(Section, Field) || !Ini.r_string(Section, Field))
            return false;
    Name = Ini.r_string(Section, "name");
    Position = Ini.r_fvector3(Section, "position");
    Rotation = Ini.r_fvector3(Section, "rotation");
    Scale = Ini.r_fvector3(Section, "scale");
    return Name.size() && _valid(Position) && _valid(Rotation) && _valid(Scale);
}

void CCustomObjectData::SaveLTX(CInifile& Ini, LPCSTR Section) const
{
    Ini.w_fvector3(Section, "position", Position);
    Ini.w_fvector3(Section, "rotation", Rotation);
    Ini.w_fvector3(Section, "scale", Scale);
}

void CLightData::SFuzzyData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    ini.w_u8(sect_name, "fuzzy_shape_type", m_ShapeType);
    ini.w_float(sect_name, "fuzzy_sphere_radius", m_SphereRadius);
    ini.w_fvector3(sect_name, "fuzzy_box_dim", m_BoxDimension);
    ini.w_u32(sect_name, "fuzzy_point_count", m_PointCount);

    string128 buff;
    for (u32 idx = 0; idx < m_PointCount; ++idx)
    {
        xr_sprintf(buff, "fuzzy_point_%d", idx);
        ini.w_fvector3(sect_name, buff, m_Positions[idx]);
    }
}

void CLightData::SFuzzyData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    m_ShapeType    = static_cast<EShapeType>(ini.r_u8(sect_name, "fuzzy_shape_type"));
    m_SphereRadius = ini.r_float(sect_name, "fuzzy_sphere_radius");
    m_BoxDimension = ini.r_fvector3(sect_name, "fuzzy_box_dim");
    m_PointCount   = ini.r_u32(sect_name, "fuzzy_point_count");

    string128 buff;
    m_Positions.clear();
    for (u32 idx = 0; idx < m_PointCount; ++idx)
    {
        xr_sprintf(buff, "fuzzy_point_%d", idx);
        Fvector p = ini.r_fvector3(sect_name, buff);
        m_Positions.push_back(p);
    }
}

void CLightData::SFuzzyData::SaveStream(IWriter& F)
{
    F.w_u8(m_ShapeType);
    F.w_float(m_SphereRadius);
    F.w_fvector3(m_BoxDimension);
    F.w_s16(m_PointCount);
    F.w(m_Positions.data(), sizeof(Fvector) * m_PointCount);
}

void CLightData::SFuzzyData::LoadStream(IReader& F)
{
    m_ShapeType    = (EShapeType)F.r_u8();
    m_SphereRadius = F.r_float();
    F.r_fvector3(m_BoxDimension);
    m_PointCount = F.r_s16();
    if (m_PointCount < 1 || size_t(m_PointCount) > F.elapsed() / sizeof(Fvector))
    {
        m_PointCount = 0;
        m_Positions.clear();
        return;
    }
    m_Positions.resize(m_PointCount);
    F.r(m_Positions.data(), sizeof(Fvector) * m_PointCount);
}

bool CLightData::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    if (!ReadSection(Ini, Section, 3) || Ini.r_u32(Section, "version") != 0x11)
        return false;
    for (LPCSTR Field : { "type", "brightness", "color", "range", "cone", "attenuation0", "attenuation1",
        "attenuation2", "virtual_size", "use_in_d3d", "light_flags", "light_control" })
        if (!Ini.line_exist(Section, Field) || !Ini.r_string(Section, Field))
            return false;
    if (!Ini.line_exist(Section, "anim_ref_name") || !Ini.line_exist(Section, "fallof_texture"))
        return false;
    m_Type = Ini.r_u32(Section, "type");
    m_Color = Ini.r_fcolor(Section, "color");
    m_Brightness = Ini.r_float(Section, "brightness");
    m_Range = Ini.r_float(Section, "range");
    m_Attenuation0 = Ini.r_float(Section, "attenuation0");
    m_Attenuation1 = Ini.r_float(Section, "attenuation1");
    m_Attenuation2 = Ini.r_float(Section, "attenuation2");
    m_Cone = Ini.r_float(Section, "cone");
    m_VirtualSize = Ini.r_float(Section, "virtual_size");
    m_UseInD3D = Ini.r_bool(Section, "use_in_d3d");
    m_Flags.assign(Ini.r_u32(Section, "light_flags"));
    m_LControl = Ini.r_u32(Section, "light_control");
    m_AnimRef = Ini.r_string(Section, "anim_ref_name");
    m_FalloffTex = Ini.r_string(Section, "fallof_texture");
    if (m_Flags.is(1u << 4))
    {
        for (auto Key : { "fuzzy_point_count", "fuzzy_shape_type", "fuzzy_box_dim", "fuzzy_sphere_radius" })
            if (!Ini.line_exist(Section, Key))
                return false;
        const u32 Count = Ini.r_u32(Section, "fuzzy_point_count");
        if (!Count || Count > 32767 || Count > Fields.size() || Ini.r_u32(Section, "fuzzy_shape_type") > 1)
            return false;
        for (u32 Index = 0; Index < Count; ++Index)
        {
            string64 Field;
            xr_sprintf(Field, "fuzzy_point_%u", Index);
            if (!Ini.line_exist(Section, Field))
                return false;
        }
        Fuzzy.LoadLTX(Ini, Section);
    }
    return _valid(m_Range) && _valid(m_Brightness) && _valid(m_Cone);
}

void CLightData::SaveLTX(CInifile& Ini, LPCSTR Section) const
{
    WriteSection(Ini, Section, 3, 0x11);
    for (const auto& Field : Fields)
        if (Field.first.size() && !strncmp(*Field.first, "fuzzy_", 6))
            Ini.remove_line(Section, *Field.first);
    if (m_Flags.is(1u << 4))
        Fuzzy.SaveLTX(Ini, Section);
    Ini.w_u32(Section, "type", m_Type);
    Ini.w_fcolor(Section, "color", m_Color);
    Ini.w_float(Section, "brightness", m_Brightness);
    Ini.w_float(Section, "range", m_Range);
    Ini.w_float(Section, "attenuation0", m_Attenuation0);
    Ini.w_float(Section, "attenuation1", m_Attenuation1);
    Ini.w_float(Section, "attenuation2", m_Attenuation2);
    Ini.w_float(Section, "cone", m_Cone);
    Ini.w_float(Section, "virtual_size", m_VirtualSize);
    Ini.w_bool(Section, "use_in_d3d", m_UseInD3D);
    Ini.w_u32(Section, "light_flags", m_Flags.get());
    Ini.w_u32(Section, "light_control", m_LControl);
    Ini.w_string(Section, "anim_ref_name", m_AnimRef.size() ? *m_AnimRef : "");
    Ini.w_string(Section, "fallof_texture", m_FalloffTex.size() ? *m_FalloffTex : "");
}

bool CGlowData::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    if (!ReadSection(Ini, Section, 1) || Ini.r_u32(Section, "version") != 0x12)
        return false;
    // A new glow has no texture until the user chooses one in Properties.
    if (!Ini.line_exist(Section, "texture_name") || !Ini.line_exist(Section, "shader_name"))
        return false;
    for (LPCSTR Field : { "radius", "flags" })
        if (!Ini.line_exist(Section, Field) || !Ini.r_string(Section, Field))
            return false;
    m_ShaderName = Ini.r_string(Section, "shader_name");
    m_TexName = Ini.r_string(Section, "texture_name");
    m_fRadius = Ini.r_float(Section, "radius");
    m_Flags.assign(Ini.r_u32(Section, "flags"));
    return _valid(m_fRadius);
}

void CGlowData::SaveLTX(CInifile& Ini, LPCSTR Section) const
{
    WriteSection(Ini, Section, 1, 0x12);
    Ini.w_float(Section, "radius", m_fRadius);
    Ini.w_string(Section, "shader_name", *m_ShaderName);
    Ini.w_string(Section, "texture_name", *m_TexName);
    Ini.w_u32(Section, "flags", m_Flags.get());
}
