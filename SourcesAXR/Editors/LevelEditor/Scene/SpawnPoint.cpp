// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Spawn/SpawnPoint.cpp
#include "../../../xrCore/xrCore.h"
#include "../../../xrServerEntities/xrMessages.h"
#include "../Editor/Utils/iniStreamImpl.h"
#include "SpawnPoint.h"

bool CSpawnPointData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!CCustomObjectData::LoadLTX(ini, sect_name) || ini.r_u32(sect_name, "clsid") != 6 ||
        !ini.line_exist(sect_name, "type"))
    {
        Msg("! SDK: invalid spawn transform or class in [%s]", sect_name);
        return false;
    }
    u32 version = ini.r_u32(sect_name, "version");
    if (version < 0x14 || version > 0x17 || ini.r_u32(sect_name, "type") >= ptMaxType)
    {
        Msg("! SDK: unsupported spawn version %u or type %u in [%s]", version, ini.r_u32(sect_name, "type"), sect_name);
        return false;
    }
    ReadSections(ini, sect_name);
    m_Type = EPointType(ini.r_u32(sect_name, "type"));
    if (ini.line_exist(sect_name, "attached_count"))
    {
        const auto Count = ini.r_u32(sect_name, "attached_count");
        if (Count > 1)
            return false;
        if (Count)
        {
            string128 Attachment;
            xr_sprintf(Attachment, "%s_attached_0", sect_name);
            for (auto Field : { "clsid", "position", "rotation" })
                if (!ini.line_exist(Attachment, Field) || !ini.r_string(Attachment, Field))
                    return false;
            Attached = Attachment;
        }
    }
    switch (m_Type)
    {
        case ptSpawnPoint:
        {
            string128 Data;
            xr_sprintf(Data, "%s_spawndata", sect_name);
            for (auto Field : { "name", "000001", "000002", "000003", "000004", "000005", "000006", "000007" })
                if (!ini.line_exist(Data, Field) || !ini.r_string(Data, Field))
                {
                    Msg("! SDK: missing spawn field %s in [%s]", Field, Data);
                    return false;
                }
            Section = ini.r_string(Data, "name");
            SIniFileStream Stream;
            Stream.ini = &ini;
            Stream.sect = Data;
            Stream.move_begin();
            u16 Message;
            Stream.r_u16(Message);
            xr_string ClassName;
            Stream.r_string(ClassName);
            if (Message != M_SPAWN || ClassName != *Section)
            {
                Msg("! SDK: invalid packet %u for spawn [%s], expected [%s]", Message, ClassName.c_str(), *Section);
                return false;
            }
            SpawnData = Data;
            if (ini.line_exist(Data, "fl"))
                SpawnFlags = ini.r_u8(Data, "fl");
        }
        break;
        case ptRPoint:
        {
            if (!ini.line_exist(sect_name, "team_id") || !ini.line_exist(sect_name, "rp_type"))
                return false;
            m_RP_TeamID = ini.r_u8(sect_name, "team_id");
            m_RP_Type   = ini.r_u8(sect_name, "rp_type");
        }
        break;
        case ptEnvMod:
        {
            for (auto Field : { "em_radius", "em_power", "view_dist", "fog_color", "fog_density",
                "ambient_color", "sky_color", "hemi_color" })
                if (!ini.line_exist(sect_name, Field) || !ini.r_string(sect_name, Field))
                    return false;
            if (version >= 0x16 && !ini.line_exist(sect_name, "em_flags"))
                return false;
            m_EM_Radius       = ini.r_float(sect_name, "em_radius");
            m_EM_Power        = ini.r_float(sect_name, "em_power");
            m_EM_ViewDist     = ini.r_float(sect_name, "view_dist");
            m_EM_FogColor     = ini.r_u32(sect_name, "fog_color");
            m_EM_FogDensity   = ini.r_float(sect_name, "fog_density");
            m_EM_AmbientColor = ini.r_u32(sect_name, "ambient_color");
            m_EM_SkyColor     = ini.r_u32(sect_name, "sky_color");
            m_EM_HemiColor    = ini.r_u32(sect_name, "hemi_color");
            if (version >= 0x0016)
                m_EM_Flags.assign(ini.r_u16(sect_name, "em_flags"));
        }
        break;
    }
    return true;
}

void CSpawnPointData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSections(ini, sect_name);
    const xr_string AttachmentKey = xr_string(sect_name) + "_attached_0";
    const xr_string DataKey = xr_string(sect_name) + "_spawndata";
    if (Name.size() && xr_strcmp(*Name, ini.r_string(sect_name, "name")))
        ini.w_string(sect_name, "name", *Name);
    const auto OldPosition = ini.r_fvector3(sect_name, "position");
    const bool Moved = memcmp(&Position, &OldPosition, sizeof(Position)) != 0;
    const auto OldRotation = ini.r_fvector3(sect_name, "rotation");
    const bool Rotated = memcmp(&Rotation, &OldRotation, sizeof(Rotation)) != 0;
    CCustomObjectData::SaveLTX(ini, sect_name);
    if (Attached.size())
    {
        if (Moved)
            ini.w_fvector3(AttachmentKey.c_str(), "position", Position);
        if (Rotated)
            ini.w_fvector3(AttachmentKey.c_str(), "rotation", Rotation);
    }
    switch (m_Type)
    {
        case ptSpawnPoint:
        {
            // All three CSE_Abstract::Spawn_Write implementations place the two
            // vectors after message, class, replacement name, game ID and RP.
            // Keep the game-specific state and nested script text untouched.
            SIniFileStream Stream;
            Stream.ini = &ini;
            Stream.sect = DataKey.c_str();
            const auto OldName = ini.r_string_wb(DataKey.c_str(), "000003");
            if (Name.size() && Name != OldName)
            {
                Stream.move_begin();
                Stream.gen_name();
                Stream.gen_name();
                Stream.w_stringZ(*Name);
            }
            Stream.move_begin();
            for (int Field = 0; Field < 5; ++Field)
                Stream.gen_name();
            if (Moved)
                Stream.w_vec3(Position);
            else
                Stream.gen_name();
            if (Rotated)
                Stream.w_vec3(Rotation);
            if (SpawnFlags || ini.line_exist(DataKey.c_str(), "fl"))
                ini.w_u8(DataKey.c_str(), "fl", SpawnFlags);
        }
        break;
        case ptRPoint:
        {
            ini.w_u8(sect_name, "team_id", m_RP_TeamID);
            ini.w_u8(sect_name, "rp_type", m_RP_Type);
        }
        break;
        case ptEnvMod:
        {
            ini.w_float(sect_name, "em_radius", m_EM_Radius);
            ini.w_float(sect_name, "em_power", m_EM_Power);
            ini.w_float(sect_name, "view_dist", m_EM_ViewDist);
            ini.w_u32(sect_name, "fog_color", m_EM_FogColor);
            ini.w_float(sect_name, "fog_density", m_EM_FogDensity);
            ini.w_u32(sect_name, "ambient_color", m_EM_AmbientColor);
            ini.w_u32(sect_name, "sky_color", m_EM_SkyColor);
            ini.w_u32(sect_name, "hemi_color", m_EM_HemiColor);
            if (ini.r_u32(sect_name, "version") >= 0x16)
                ini.w_u16(sect_name, "em_flags", m_EM_Flags.get());
        }
        break;
    }
}
