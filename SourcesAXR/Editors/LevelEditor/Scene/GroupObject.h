// Roman-n/HybridXRay e9e52c53, GroupObject.h and ESceneFogVolumeTools.h
#pragma once
#include <variant>
#include "SceneResources.h"
#include "SpawnPoint.h"

struct EFogVolumeData : CSingleSectionObject
{
    enum { fvEmitter = 0, fvOcclusion = 1 };
    u8 m_volumeType = fvEmitter;
    u32 m_group_id = u32(-1);
    shared_str m_volume_profile = "environment\\fog\\default.ltx";
    bool LoadLTX(CInifile& Ini, LPCSTR Section);
    void SaveLTX(CInifile& Ini, LPCSTR Section) const;
};

struct CGroupObjectData : CNestedSectionObject
{
    using Member = std::variant<CGlowData, CLightData, CEditShapeData, ESoundSourceData, CSpawnPointData,
        ESoundEnvironmentData, EParticlesObjectData, EFogVolumeData, CCustomObjectData>;
    shared_str Reference;
    xr_vector<Member> Members;
    bool LoadLTX(CInifile& Ini, LPCSTR Section);
    void SaveLTX(CInifile& Ini, LPCSTR Section) const;
    bool SetTransform(const Fvector& P, const Fvector& R, const Fvector& S);
    CCustomObjectData& Child(size_t Index);
};
