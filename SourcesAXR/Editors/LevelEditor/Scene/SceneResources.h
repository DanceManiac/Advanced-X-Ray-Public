// Roman-n/HybridXRay e9e52c53, Entry/{Shape,Particles,Sound}.
#pragma once
#include "ESceneCustomOTool.h"
#include "../../../xrServerEntities/ShapeData.h"

struct CEditShapeData : CSingleSectionObject, CShapeData
{
    u32 Version = 2;
    u8 m_shape_type = 0;
    void AddSphere(float Radius);
    void AddBox();
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};

struct EParticlesObjectData : CSingleSectionObject
{
    shared_str m_RefName;
    u16 m_GameType = 0xffff;
    u32 Version = 0x13;
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};

struct ESoundEnvironmentData : CSingleSectionObject
{
    shared_str m_EnvInner, m_EnvOuter;
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};

struct ESoundSourceData : CSingleSectionObject
{
    enum { flLooped = 1, flPlaying = 2, flSimulating = 4 };
    struct Params
    {
        float volume = 1.f, freq = 1.f, min_distance = 1.f, max_distance = 300.f, max_ai_distance = 300.f;
    } m_Params;
    shared_str m_WAVName;
    Flags32 m_Flags;
    u32 m_Type = 0;
    Fvector2 m_RandomPause, m_ActiveTime, m_PlayTime;
    ESoundSourceData();
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};
