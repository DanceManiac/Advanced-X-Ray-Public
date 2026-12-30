// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Spawn/SpawnPoint.h
#pragma once
#include "ESceneCustomOTool.h"
#pragma push_macro("ECORE_API")
#ifndef ECORE_API
#define ECORE_API
#endif
#include "../../../xrServerEntities/LevelGameDef.h"
#pragma pop_macro("ECORE_API")

struct CSpawnPointData : CNestedSectionObject
{
    EPointType m_Type = ptSpawnPoint;
    shared_str Section, Attached, SpawnData;
    u8 SpawnFlags = 0, m_RP_TeamID = 0, m_RP_Type = 0;
    float m_EM_Radius = 0, m_EM_Power = 0, m_EM_ViewDist = 0, m_EM_FogDensity = 0;
    u32 m_EM_FogColor = 0, m_EM_AmbientColor = 0, m_EM_SkyColor = 0, m_EM_HemiColor = 0;
    Flags16 m_EM_Flags{};
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};
