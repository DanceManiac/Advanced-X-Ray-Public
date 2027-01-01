#pragma once
#include "ParticleActions.h"
#include "../xrECore/Editor/LibraryHistory.h"

#include "../../Include/xrSDKViewport.h"

// One selection, including every emitter its group can create while playing.
struct SParticlePreviewData
{
    CMemoryWriter Group;
    CMemoryWriter Data;
    xr_vector<xrSDKParticleRecord> Effects;
    xr_vector<PS::CPEDef*> Definitions;

    bool Build(CPSLibrary& Library, PS::CPEDef* Effect, PS::CPGDef* Parent, int Index);
    xrSDKParticleSource Source(xrSDKParticlePick Pick);
};

// HybridXRay UI_ParticleTools: document state independent of the preview.
class CParticleLibraryDocument
{
    friend class CParticleTool;
    CLibraryHistory History;
    u32 UndoLimit;
    void CaptureHistory(bool Reset);

public:
    CPSLibrary Library;
    explicit CParticleLibraryDocument(u32 Limit) : UndoLimit(Limit) {}
    ~CParticleLibraryDocument() { Library.OnDestroy(); }
    bool LoadProject();
    bool Load(LPCSTR Path);
    bool Save(LPCSTR Path);
    void Modified() { History.Pending = true; }
    bool IsModified() const { return History.Dirty(); }
    bool StepHistory(bool Forward);
    bool CompileEffect(LPCSTR Name, CParticleActions& Actions);
};

CParticleLibraryDocument& EditorParticleDocument();
