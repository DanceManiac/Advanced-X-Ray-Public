// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/iniStreamImpl
#include "../../../../xrCore/xrCore.h"
#include "iniStreamImpl.h"
#include "../../../../xrServerEntities/xrMessages.h"

LPCSTR SIniFileStream::gen_name()
{
    ++counter;
    xr_sprintf(tmp_buff, "%06d", counter);
    return tmp_buff;
}

void SIniFileStream::w_float(float a)
{
    ini->w_float(sect.c_str(), gen_name(), a);
}

void SIniFileStream::w_vec3(const Fvector& a)
{
    ini->w_fvector3(sect.c_str(), gen_name(), a);
}

void SIniFileStream::w_vec4(const Fvector4& a)
{
    ini->w_fvector4(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_u64(u64 a)
{
    ini->w_u64(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_s64(s64 a)
{
    ini->w_s64(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_u32(u32 a)
{
    ini->w_u32(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_s32(s32 a)
{
    ini->w_s32(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_u16(u16 a)
{
    ini->w_u16(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_s16(s16 a)
{
    ini->w_s16(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_u8(u8 a)
{
    ini->w_u8(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_s8(s8 a)
{
    ini->w_s8(sect.c_str(), gen_name(), a);
}
void SIniFileStream::w_stringZ(LPCSTR S)
{
    // The AXR writer parses values through a 256 byte scratch buffer.
    // Keep multi-line script text intact in the existing sorted INI section.
    LPCSTR Key = gen_name();
    const xr_string Quoted = xr_string("\"") + (S ? S : "") + "\"";
    ini->w_string(*sect, Key, "\"\"");
    auto& Items = ini->r_section(*sect).Data;
    auto It = std::lower_bound(Items.begin(), Items.end(), Key,
        [](const CInifile::Item& Item, LPCSTR Name) { return xr_strcmp(*Item.first, Name) < 0; });
    R_ASSERT(It != Items.end() && !xr_strcmp(*It->first, Key));
    It->second = Quoted.c_str();
}

bool SIniFileStream::ValidateSpawn(LPCSTR Section) const
{
    if (!ini || !sect.size() || !Section || !*Section || !ini->section_exist(*sect))
        return false;
    const auto& Fields = ini->r_section(*sect).Data;
    u32 Count = 0;
    for (const auto& Field : Fields)
    {
        LPCSTR Key = *Field.first;
        if (!Key || strlen(Key) != 6 || strspn(Key, "0123456789") != 6)
            continue;
        ++Count;
        if (u32(atoi(Key)) != Count || !*Field.second || Field.second.size() >= sizeof(string4096))
            return false;
    }
    if (Count < 16 || ini->r_u16(*sect, "000001") != M_SPAWN ||
        !(ini->r_u16(*sect, "000012") & M_SPAWN_VERSION))
        return false;
    auto Profile = ini->r_string_wb(*sect, "000002");
    auto Name = ini->r_string_wb(*sect, "000003");
    if (!*Profile || Profile.size() >= sizeof(string256) || Name.size() >= sizeof(string256) ||
        xr_strcmp(*Profile, Section))
        return false;

    // SDK levels store no raw client blob. The header acquired a game-type
    // field in version 121, shifting the size field by one slot.
    const u16 Version = ini->r_u16(*sect, "000013");
    if (Version > 120 && Count < 18)
        return false;
    return Version && (Version <= 70 || ini->r_u16(*sect, Version > 120 ? "000016" : "000015") == 0);
}

void SIniFileStream::r_vec3(Fvector& A)
{
    A = ini->r_fvector3(sect.c_str(), gen_name());
}
void SIniFileStream::r_vec4(Fvector4& A)
{
    A = ini->r_fvector4(sect.c_str(), gen_name());
}
void SIniFileStream::r_float(float& A)
{
    A = ini->r_float(sect.c_str(), gen_name());
}
void SIniFileStream::r_u8(u8& A)
{
    A = ini->r_u8(sect.c_str(), gen_name());
}
void SIniFileStream::r_u16(u16& A)
{
    A = ini->r_u16(sect.c_str(), gen_name());
}
void SIniFileStream::r_u32(u32& A)
{
    A = ini->r_u32(sect.c_str(), gen_name());
}
void SIniFileStream::r_u64(u64& A)
{
    A = ini->r_u64(sect.c_str(), gen_name());
}

void SIniFileStream::r_s8(s8& A)
{
    A = ini->r_s8(sect.c_str(), gen_name());
}
void SIniFileStream::r_s16(s16& A)
{
    A = ini->r_s16(sect.c_str(), gen_name());
}
void SIniFileStream::r_s32(s32& A)
{
    A = ini->r_s32(sect.c_str(), gen_name());
}
void SIniFileStream::r_s64(s64& A)
{
    A = ini->r_s64(sect.c_str(), gen_name());
}

void SIniFileStream::r_string(LPSTR dest, u32 dest_size)
{
    shared_str S;
    S = ini->r_string_wb(sect.c_str(), gen_name());
    R_ASSERT(dest_size > S.size());
    xr_strcpy(dest, dest_size, S.c_str());
}

void SIniFileStream::r_string(xr_string& name)
{
    name = ini->r_string_wb(sect.c_str(), gen_name()).c_str();
}

void SIniFileStream::skip_stringZ()
{
    gen_name();
}
