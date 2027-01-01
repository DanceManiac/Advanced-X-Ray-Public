// Roman-n/HybridXRay e9e52c53, Entry/Sector/sector.h and Entry/Portal/portal.h.
#pragma once
#include "ESceneCustomOTool.h"

struct CSectorData : CCustomObjectData
{
    struct SItem
    {
        shared_str Object, Mesh;
    };
    xr_vector<SItem> sector_items;
    Fcolor sector_color;
    bool m_bDefault = false;
    u8 m_map_idx = 255;
    u32 Version = 0x12;
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};

struct CPortalData : CCustomObjectData
{
    shared_str m_SectorFront, m_SectorBack;
    xr_vector<Fvector> m_Vertices;
    static bool ValidContour(const xr_vector<Fvector>& Vertices);
    void InvertOrientation();
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};
