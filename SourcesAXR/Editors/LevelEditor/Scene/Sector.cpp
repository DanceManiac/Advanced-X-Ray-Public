// Roman-n/HybridXRay e9e52c53, Entry/Sector/sector.cpp and Entry/Portal/portal.cpp.
// Store object names instead of pointers across document history replacements.
#include "../../../xrCore/xrCore.h"
#include "Sector.h"

static void SaveIdentity(CInifile& Ini, LPCSTR Section, LPCSTR Name, u32 Class, u32 Version)
{
    if (!Ini.section_exist(Section))
    {
        Ini.w_u32(Section, "clsid", Class);
        Ini.w_u32(Section, "co_flags", 0);
        Ini.w_string(Section, "name", Name);
        Ini.w_u32(Section, "version", Version);
    }
}

bool CSectorData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!CCustomObjectData::LoadLTX(ini, sect_name) || ini.r_u32(sect_name, "clsid") != 8)
        return false;
    Version = ini.r_u32(sect_name, "version");
    if (Version < 0x11 || Version > 0x12)
        return false;
    for (auto Key : { "sector_color", "default", "items_count" })
        if (!ini.line_exist(sect_name, Key) || !ini.r_string(sect_name, Key))
            return false;
    sector_color.set(ini.r_color(sect_name, "sector_color"));
    m_bDefault = ini.r_bool(sect_name, "default");
    if (Version >= 0x12 && ini.line_exist(sect_name, "change_map_to_idx"))
        m_map_idx = ini.r_u8(sect_name, "change_map_to_idx");
    const u32 Count = ini.r_u32(sect_name, "items_count");
    if (!Count || Count > ini.r_section(sect_name).Data.size() / 2)
        return false;
    for (u32 i = 0; i < Count; ++i)
    {
        string64 Object, Mesh;
        xr_sprintf(Object, "item_object_name_%04u", i);
        xr_sprintf(Mesh, "item_mesh_name_%04u", i);
        if (!ini.line_exist(sect_name, Object) || !ini.line_exist(sect_name, Mesh))
            return false;
        SItem Item{ ini.r_string(sect_name, Object), ini.r_string(sect_name, Mesh) };
        if (!Item.Object.size() || !Item.Mesh.size() || Item.Object.size() > 255 || Item.Mesh.size() > 255)
            return false;
        sector_items.push_back(Item);
    }
    return true;
}

void CSectorData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    SaveIdentity(ini, sect_name, *Name, 8, Version);
    CCustomObjectData::SaveLTX(ini, sect_name);
    ini.w_color(sect_name, "sector_color", sector_color.get());
    ini.w_bool(sect_name, "default", m_bDefault);
    if (Version >= 0x12 && (m_map_idx != 255 || ini.line_exist(sect_name, "change_map_to_idx")))
        ini.w_u8(sect_name, "change_map_to_idx", m_map_idx);
    const u32 Old = ini.line_exist(sect_name, "items_count") ? ini.r_u32(sect_name, "items_count") : 0;
    ini.w_u32(sect_name, "items_count", sector_items.size());
    for (u32 i = 0; i < std::max(Old, u32(sector_items.size())); ++i)
    {
        string64 Object, Mesh;
        xr_sprintf(Object, "item_object_name_%04u", i);
        xr_sprintf(Mesh, "item_mesh_name_%04u", i);
        if (i >= sector_items.size())
        {
            ini.remove_line(sect_name, Object);
            ini.remove_line(sect_name, Mesh);
            continue;
        }
        ini.w_string(sect_name, Object, *sector_items[i].Object);
        ini.w_string(sect_name, Mesh, *sector_items[i].Mesh);
    }
}

void CPortalData::InvertOrientation()
{
    std::reverse(m_Vertices.begin(), m_Vertices.end());
}

bool CPortalData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    if (!CCustomObjectData::LoadLTX(ini, sect_name) || ini.r_u32(sect_name, "clsid") != 9 ||
        ini.r_u32(sect_name, "version") != 0x10)
        return false;
    for (auto Key : { "sector_front", "sector_back", "vert_count" })
        if (!ini.line_exist(sect_name, Key) || !ini.r_string(sect_name, Key))
            return false;
    m_SectorFront = ini.r_string(sect_name, "sector_front");
    m_SectorBack = ini.r_string(sect_name, "sector_back");
    const u32 Count = ini.r_u32(sect_name, "vert_count");
    if (Count < 3 || Count > ini.r_section(sect_name).Data.size() || m_SectorFront.size() > 255 ||
        m_SectorBack.size() > 255 || m_SectorFront == m_SectorBack)
        return false;
    m_Vertices.resize(Count);
    for (u32 i = 0; i < Count; ++i)
    {
        string64 Key;
        xr_sprintf(Key, "vertex_%04u", i);
        if (!ini.line_exist(sect_name, Key) || !ini.r_string(sect_name, Key))
            return false;
        m_Vertices[i] = ini.r_fvector3(sect_name, Key);
        if (!_valid(m_Vertices[i]))
            return false;
    }
    return true;
}

void CPortalData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    SaveIdentity(ini, sect_name, *Name, 9, 0x10);
    CCustomObjectData::SaveLTX(ini, sect_name);
    ini.w_string(sect_name, "sector_front", *m_SectorFront);
    ini.w_string(sect_name, "sector_back", *m_SectorBack);
    ini.w_u32(sect_name, "vert_count", m_Vertices.size());
    for (u32 i = 0; i < m_Vertices.size(); ++i)
    {
        string64 Key;
        xr_sprintf(Key, "vertex_%04u", i);
        ini.w_fvector3(sect_name, Key, m_Vertices[i]);
    }
}
