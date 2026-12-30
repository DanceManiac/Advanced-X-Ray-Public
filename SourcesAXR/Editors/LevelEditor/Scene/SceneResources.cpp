// Roman-n/HybridXRay e9e52c53, EShape.cpp, EParticlesObjectData.cpp,
// ESound_Source.cpp and ESound_Environment.cpp. Loading never starts playback.
#include "../../../xrCore/xrCore.h"
#include "SceneResources.h"

void CEditShapeData::AddSphere(float Radius)
{
    auto& Part = shapes.emplace_back();
    Part.type = cfSphere;
    Part.data.sphere.P.set(0, 0, 0);
    Part.data.sphere.R = Radius;
}

void CEditShapeData::AddBox()
{
    auto& Part = shapes.emplace_back();
    Part.type = cfBox;
    Part.data.box.identity();
}

bool CEditShapeData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!ReadSection(ini, sect_name, 4) || !ini.line_exist(sect_name, "shapes_count"))
        return false;
    Version = ini.r_u32(sect_name, "version");
    if (Version != 1 && Version != 2)
        return false;
    const u32 count = ini.r_u32(sect_name, "shapes_count");
    if (!count || count > Fields.size() / 3)
        return false;
    if (Version == 2)
    {
        if (!ini.line_exist(sect_name, "shape_type"))
            return false;
        m_shape_type = ini.r_u8(sect_name, "shape_type");
    }
    string128 buff;
    shapes.resize(count);
    for (u32 i = 0; i < count; ++i)
    {
        xr_sprintf(buff, "shape_type_%d", i);
        if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
            return false;
        shapes[i].type = ini.r_u8(sect_name, buff);
        if (shapes[i].type == CShapeData::cfSphere)
        {
            xr_sprintf(buff, "shape_center_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.sphere.P = ini.r_fvector3(sect_name, buff);

            xr_sprintf(buff, "shape_radius_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.sphere.R = ini.r_float(sect_name, buff);
        }
        else
        {
            if (shapes[i].type != cfBox)
                return false;
            shapes[i].data.box.identity();
            xr_sprintf(buff, "shape_matrix_i_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.box.i = ini.r_fvector3(sect_name, buff);

            xr_sprintf(buff, "shape_matrix_j_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.box.j = ini.r_fvector3(sect_name, buff);

            xr_sprintf(buff, "shape_matrix_k_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.box.k = ini.r_fvector3(sect_name, buff);

            xr_sprintf(buff, "shape_matrix_c_%d", i);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
            shapes[i].data.box.c = ini.r_fvector3(sect_name, buff);
        }
    }

    return true;
}

void CEditShapeData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSection(ini, sect_name, 4, Version);
    ini.w_u32(sect_name, "shapes_count", shapes.size());
    if (Version == 2)
        ini.w_u8(sect_name, "shape_type", m_shape_type);
    string128 buff;
    for (u32 i = 0; i < shapes.size(); ++i)
    {
        xr_sprintf(buff, "shape_type_%d", i);
        ini.w_u8(sect_name, buff, shapes[i].type);
        if (shapes[i].type == CShapeData::cfSphere)
        {
            xr_sprintf(buff, "shape_center_%d", i);
            ini.w_fvector3(sect_name, buff, shapes[i].data.sphere.P);

            xr_sprintf(buff, "shape_radius_%d", i);
            ini.w_float(sect_name, buff, shapes[i].data.sphere.R);
        }
        else
        {
            R_ASSERT(shapes[i].type == CShapeData::cfBox);
            xr_sprintf(buff, "shape_matrix_i_%d", i);
            ini.w_fvector3(sect_name, buff, shapes[i].data.box.i);
            xr_sprintf(buff, "shape_matrix_j_%d", i);
            ini.w_fvector3(sect_name, buff, shapes[i].data.box.j);
            xr_sprintf(buff, "shape_matrix_k_%d", i);
            ini.w_fvector3(sect_name, buff, shapes[i].data.box.k);
            xr_sprintf(buff, "shape_matrix_c_%d", i);
            ini.w_fvector3(sect_name, buff, shapes[i].data.box.c);
        }
    }
}

bool EParticlesObjectData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!ReadSection(ini, sect_name, 11) || !ini.line_exist(sect_name, "ref_name"))
        return false;
    Version = ini.r_u32(sect_name, "version");
    if (Version > 0x13)
        return false;
    if (Version >= 0x12)
    {
        if (!ini.line_exist(sect_name, "game_type"))
            return false;
        m_GameType = ini.r_u16(sect_name, "game_type");
    }
    m_RefName = ini.r_string(sect_name, "ref_name");
    return m_RefName.size() && m_RefName.size() < 256;
}

void EParticlesObjectData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSection(ini, sect_name, 11, Version);
    ini.w_string(sect_name, "ref_name", *m_RefName);
    if (Version >= 0x12)
        ini.w_u16(sect_name, "game_type", m_GameType);
}

bool ESoundEnvironmentData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!ReadSection(ini, sect_name, 10) || ini.r_u32(sect_name, "version") != 0x12 ||
        !ini.line_exist(sect_name, "env_inner") || !ini.line_exist(sect_name, "env_outer"))
        return false;
    m_EnvInner = ini.r_string(sect_name, "env_inner");
    m_EnvOuter = ini.r_string(sect_name, "env_outer");
    return m_EnvInner.size() < 256 && m_EnvOuter.size() < 256;
}

void ESoundEnvironmentData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSection(ini, sect_name, 10, 0x12);
    ini.w_string(sect_name, "env_inner", m_EnvInner.size() ? *m_EnvInner : "");
    ini.w_string(sect_name, "env_outer", m_EnvOuter.size() ? *m_EnvOuter : "");
}

ESoundSourceData::ESoundSourceData()
{
    m_Flags.assign(flLooped);
    m_RandomPause.set(0, 0);
    m_ActiveTime.set(0, 0);
    m_PlayTime.set(0, 0);
}

bool ESoundSourceData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!ReadSection(ini, sect_name, 5) || ini.r_u32(sect_name, "version") != 0x14)
        return false;
    for (auto Key : { "snd_type", "snd_name", "flags", "snd_position", "volume", "freq",
        "min_dist", "max_dist", "max_ai_dist", "random_pause", "active_time", "play_time" })
        if (!ini.line_exist(sect_name, Key) || !ini.r_string(sect_name, Key))
            return false;

    m_Type    = ini.r_u32(sect_name, "snd_type");

    m_WAVName = ini.r_string(sect_name, "snd_name");

    m_Flags.assign(ini.r_u32(sect_name, "flags"));

    Position                 = ini.r_fvector3(sect_name, "snd_position");
    m_Params.volume          = ini.r_float(sect_name, "volume");
    m_Params.freq            = ini.r_float(sect_name, "freq");
    m_Params.min_distance    = ini.r_float(sect_name, "min_dist");
    m_Params.max_distance    = ini.r_float(sect_name, "max_dist");
    m_Params.max_ai_distance = ini.r_float(sect_name, "max_ai_dist");

    m_RandomPause            = ini.r_fvector2(sect_name, "random_pause");
    m_ActiveTime             = ini.r_fvector2(sect_name, "active_time");
    m_PlayTime               = ini.r_fvector2(sect_name, "play_time");

    return m_Type == 0 && m_WAVName.size() && m_WAVName.size() < 256 && _valid(Position);
}

void ESoundSourceData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSection(ini, sect_name, 5, 0x14);
    ini.w_u32(sect_name, "snd_type", m_Type);

    ini.w_string(sect_name, "snd_name", m_WAVName.c_str());

    ini.w_u32(sect_name, "flags", m_Flags.get());

    ini.w_fvector3(sect_name, "snd_position", Position);
    ini.w_float(sect_name, "volume", m_Params.volume);
    ini.w_float(sect_name, "freq", m_Params.freq);
    ini.w_float(sect_name, "min_dist", m_Params.min_distance);
    ini.w_float(sect_name, "max_dist", m_Params.max_distance);
    ini.w_float(sect_name, "max_ai_dist", m_Params.max_ai_distance);

    ini.w_fvector2(sect_name, "random_pause", m_RandomPause);
    ini.w_fvector2(sect_name, "active_time", m_ActiveTime);
    ini.w_fvector2(sect_name, "play_time", m_PlayTime);
}
