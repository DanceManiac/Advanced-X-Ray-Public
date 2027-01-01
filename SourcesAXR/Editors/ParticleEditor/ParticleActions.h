#pragma once
#include "ParticleEffectActions.h"
#include "ParticleLibrary.h"

// Decode only the selected effect. Unedited effects keep both original streams.
class CParticleActions
{
    xr_vector<EParticleAction*> Actions;

public:
    CParticleActions() = default;
    ~CParticleActions();
    CParticleActions(const CParticleActions&) = delete;
    CParticleActions& operator=(const CParticleActions&) = delete;

    xr_vector<EParticleAction*>& Items() { return Actions; }
    void Clear();
    const xr_vector<EParticleAction*>& Items() const { return Actions; }
    EParticleAction* Append(PAPI::PActionEnum Type);
    bool Remove(size_t Index);
    bool Move(size_t From, size_t To);
    bool Load(PS::CPEDef& Effect);
    bool Load2(CInifile& Ini);
    void Save2(CInifile& Ini) const;
    void Compile(PS::CPEDef& Effect);
};
