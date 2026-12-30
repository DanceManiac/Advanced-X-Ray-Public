// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/scene.cpp, SceneIO.cpp
#include "LevelOptions.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

bool st_LevelOptions::operator==(const st_LevelOptions& Other) const
{
    return m_FNLevelPath == Other.m_FNLevelPath && m_LevelPrefix == Other.m_LevelPrefix &&
        m_BOPText == Other.m_BOPText && m_map_version == Other.m_map_version &&
        m_LightHemiQuality == Other.m_LightHemiQuality && m_LightSunQuality == Other.m_LightSunQuality &&
        m_LightSunDispersion == Other.m_LightSunDispersion && m_mapUsage.m_GameType.get() == Other.m_mapUsage.m_GameType.get() &&
        !memcmp(&m_BuildParams, &Other.m_BuildParams, sizeof(m_BuildParams));
}

// The in-memory history also keeps transient editor values omitted by older level formats.
void st_LevelOptions::SaveHistory(IWriter& Data) const
{
    Data.w_stringZ(m_FNLevelPath);
    Data.w_stringZ(m_LevelPrefix);
    Data.w_stringZ(m_BOPText);
    Data.w_stringZ(m_map_version);
    Data.w_u8(m_LightHemiQuality);
    Data.w_u8(m_LightSunQuality);
    Data.w_float(m_LightSunDispersion);
    Data.w_u16(m_mapUsage.m_GameType.get());
    Data.w(&m_BuildParams, sizeof(m_BuildParams));
}

void st_LevelOptions::ReadHistory(IReader& Data)
{
    Data.r_stringZ(m_FNLevelPath);
    Data.r_stringZ(m_LevelPrefix);
    Data.r_stringZ(m_BOPText);
    Data.r_stringZ(m_map_version);
    m_LightHemiQuality = Data.r_u8();
    m_LightSunQuality = Data.r_u8();
    m_LightSunDispersion = Data.r_float();
    m_mapUsage.m_GameType.assign(Data.r_u16());
    Data.r(&m_BuildParams, sizeof(m_BuildParams));
}

st_LevelOptions::st_LevelOptions()
{
    Reset();
}

void st_LevelOptions::Reset()
{
    m_FNLevelPath      = "level";
    m_LevelPrefix      = "level_prefix";
    m_LightHemiQuality = 3;
    m_LightSunQuality  = 3;
    m_LightSunDispersion = 3.f;
    m_BOPText          = "";
    m_map_version      = "1.0";
    m_BuildParams.Init();
    m_BuildParams.setHighQuality();
    m_mapUsage.SetDefaults();
}

void st_LevelOptions::SetCustomQuality()
{
    m_BuildParams.m_quality = ebqCustom;
}

void st_LevelOptions::SetDraftQuality()
{
    m_BuildParams.setDraftQuality();
    m_LightHemiQuality = 0;
    m_LightSunQuality  = 0;
}

void st_LevelOptions::SetHighQuality()
{
    m_BuildParams.setHighQuality();
    m_LightHemiQuality = 3;
    m_LightSunQuality  = 3;
}


#define CURRENT_LEVELOP_VERSION    0x0000000C
// 0x00000008

#define CURRENT_LEVELOP_BP_VERSION 0x00000009

// level options
#define CHUNK_LO_VERSION           0x7801
#define CHUNK_LO_NAMES             0x7802
#define CHUNK_LO_BOP               0x7803
#define CHUNK_LO_PREFIX            0x7804
#define CHUNK_LO_BP_VERSION        0x7849
#define CHUNK_BUILD_PARAMS         0x7850
#define CHUNK_LIGHT_QUALITY        0x7851
#define CHUNK_MAP_USAGE            0x7852
#define CHUNK_LO_MAP_VER           0x7853

// Level Options

void st_LevelOptions::SaveLTX(CInifile& ini)
{
    LPCSTR section = "level_options";
    ini.w_u32(section, "version", CURRENT_LEVELOP_VERSION);

    ini.w_string(section, "level_path", m_FNLevelPath.c_str());
    ini.w_string(section, "level_prefix", m_LevelPrefix.c_str());
    xr_string s = "\"";
    s += m_BOPText.c_str();
    s += "\"";
    ini.w_string(section, "bop", s.c_str());
    ini.w_string(section, "map_version", m_map_version.c_str());

    ini.w_u32(section, "version_bp", CURRENT_LEVELOP_BP_VERSION);

    m_BuildParams.SaveLTX(ini);

    ini.w_u8(section, "light_hemi_quality", m_LightHemiQuality);
    ini.w_u8(section, "light_sun_quality", m_LightSunQuality);

    ini.w_u16(section, "game_type", m_mapUsage.m_GameType.get());
}

void st_LevelOptions::Save(IWriter& F)
{
    F.open_chunk(CHUNK_LO_VERSION);
    if (xrGameManager::GetGame() != EGame::SHOC)
        F.w_u32(CURRENT_LEVELOP_VERSION);
    else
        F.w_u32(0x00000008);
    F.close_chunk();

    F.open_chunk(CHUNK_LO_NAMES);
    F.w_stringZ(m_FNLevelPath.size() ? m_FNLevelPath.c_str() : "");
    F.close_chunk();

    F.open_chunk(CHUNK_LO_PREFIX);
    F.w_stringZ(m_LevelPrefix.size() ? m_LevelPrefix.c_str() : "");
    F.close_chunk();

    F.open_chunk(CHUNK_LO_BOP);
    F.w_stringZ(m_BOPText.size() ? m_BOPText.c_str() : "");
    F.close_chunk();

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        F.open_chunk(CHUNK_LO_MAP_VER);
        F.w_stringZ(m_map_version.size() ? m_map_version.c_str() : "1.0");
        F.close_chunk();
    }

    F.open_chunk(CHUNK_LO_BP_VERSION);
    F.w_u32(CURRENT_LEVELOP_BP_VERSION);
    F.close_chunk();

    F.open_chunk(CHUNK_BUILD_PARAMS);
    F.w(&m_BuildParams, sizeof(m_BuildParams));
    F.close_chunk();

    F.open_chunk(CHUNK_LIGHT_QUALITY);
    F.w_u8(m_LightHemiQuality);
    F.w_u8(m_LightSunQuality);
    F.close_chunk();

    F.open_chunk(CHUNK_MAP_USAGE);
    if (xrGameManager::GetGame() == EGame::SHOC)
    {
        F.w_s32(m_mapUsage.m_GameType.is(eGameIDDeathmatch));
        F.w_s32(m_mapUsage.m_GameType.is(eGameIDTeamDeathmatch));
        F.w_s32(m_mapUsage.m_GameType.is(eGameIDArtefactHunt));
    }
    else
        F.w_u16(m_mapUsage.m_GameType.get());
    F.close_chunk();
}

bool st_LevelOptions::ReadLTX(CInifile& ini)
{
    LPCSTR section = "level_options";

    u32    vers_op = ini.r_u32(section, "version");
    if (vers_op < 0x00000008)
    {
        return false;
    }

    m_FNLevelPath = ini.r_string(section, "level_path");
    m_LevelPrefix = ini.r_string(section, "level_prefix");
    m_BOPText     = ini.r_string_wb(section, "bop");

    if (vers_op > 0x0000000B)
        m_map_version = ini.r_string(section, "map_version");

    m_BuildParams.LoadLTX(ini);

    m_LightHemiQuality = ini.r_u8(section, "light_hemi_quality");
    m_LightSunQuality  = ini.r_u8(section, "light_sun_quality");

    m_mapUsage.SetDefaults();
    if (vers_op > 0x0000000A)
    {
        m_mapUsage.m_GameType.assign(ini.r_u16(section, "game_type"));
    }
    else
    {
        m_mapUsage.m_GameType.set(eGameIDDeathmatch, ini.r_s32(section, "usage_deathmatch"));
        m_mapUsage.m_GameType.set(eGameIDTeamDeathmatch, ini.r_s32(section, "usage_teamdeathmatch"));
        m_mapUsage.m_GameType.set(eGameIDArtefactHunt, ini.r_s32(section, "usage_artefacthunt"));

        if (vers_op > 0x00000008)
        {
            m_mapUsage.m_GameType.set(eGameIDCaptureTheArtefact, ini.r_s32(section, "usage_captretheartefact"));
            m_mapUsage.m_GameType.set(eGameIDTeamDominationZone, ini.r_s32(section, "usage_team_domination_zone"));

            if (vers_op == 0x00000009)
                m_mapUsage.m_GameType.set(eGameIDDominationZone, ini.r_s32(section, "domination_zone"));
            else
                m_mapUsage.m_GameType.set(eGameIDDominationZone, ini.r_s32(section, "usage_domination_zone"));
        }
    }
    return true;
}

bool st_LevelOptions::Read(IReader& F)
{
    if (F.find_chunk(CHUNK_LO_VERSION) != sizeof(u32))
        return false;
    DWORD vers = F.r_u32();
    if (vers < 0x00000008)
    {
        return false;
    }

    if (!F.find_chunk(CHUNK_LO_NAMES))
        return false;
    F.r_stringZ(m_FNLevelPath);

    if (F.find_chunk(CHUNK_LO_PREFIX))
        F.r_stringZ(m_LevelPrefix);

    if (!F.find_chunk(CHUNK_LO_BOP))
        return false;
    F.r_stringZ(m_BOPText);

    if (F.find_chunk(CHUNK_LO_MAP_VER))
        F.r_stringZ(m_map_version);

    vers = 0;
    if (F.find_chunk(CHUNK_LO_BP_VERSION))
        vers = F.r_u32();

    if (CURRENT_LEVELOP_BP_VERSION == vers)
    {
        if (F.find_chunk(CHUNK_BUILD_PARAMS) == sizeof(m_BuildParams))
            F.r(&m_BuildParams, sizeof(m_BuildParams));
    }
    else
    {
        Msg("! SDK: unsupported build parameters version %u", vers);
        m_BuildParams.Init();
    }

    if (F.find_chunk(CHUNK_LIGHT_QUALITY) >= 2)
    {
        m_LightHemiQuality = F.r_u8();
        m_LightSunQuality  = F.r_u8();
    }
    const u32 UsageBytes = F.find_chunk(CHUNK_MAP_USAGE);
    if (UsageBytes)
    {
        if (UsageBytes == sizeof(u16))
        {
            m_mapUsage.m_GameType.assign(F.r_u16());
        }
        else
        {
            if (UsageBytes != 3 * sizeof(s32))
                return false;
            m_mapUsage.m_GameType.zero();
            m_mapUsage.m_GameType.set(eGameIDDeathmatch, F.r_s32());
            m_mapUsage.m_GameType.set(eGameIDTeamDeathmatch, F.r_s32());
            m_mapUsage.m_GameType.set(eGameIDArtefactHunt, F.r_s32());
        }
    }
    return true;
}
