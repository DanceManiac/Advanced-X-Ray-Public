// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Particles/EParticlesObject.h
#pragma once
#include "../CustomObject.h"
#include "../../../Scene/SceneResources.h"

class IParticleCustom;
class IRenderVisual;
class EParticlesObject: public CCustomObject
{
    typedef CCustomObject inherited;
    CInifile::Items SourceFields;
    IRenderVisual* Visual = nullptr;
    bool PendingPlay = false;
    u32 Version = 0;
    void ReleaseModel();
    shared_str            m_RefName;

    IParticleCustom*      m_Particles;
    GameTypeChooser       m_GameType;

    void                  OnRefChange(PropValue* V);
    void                  OnControlClick(ButtonValue* sender, bool& bModif, bool& bSafe);

public:
    void Bind(const EParticlesObjectData& Data, int Part);
    void Capture(EParticlesObjectData& Data) const;
    EParticlesObject(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~EParticlesObject();
    virtual bool CanAttach()
    {
        return true;
    }

    IRenderVisual* GameVisual() const { return m_Particles ? Visual : nullptr; }
    IParticleCustom* GetParticles()
    {
        return m_Particles;
    }
    LPCSTR GetReferenceName()
    {
        return m_RefName.size() ? *m_RefName : "";
    }

    static bool BindLibrary(bool Bind);
    void         RenderSingle();
    virtual void Render(int priority, bool strictB2F);
    virtual bool RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf = NULL);
    virtual bool FrustumPick(const CFrustum& frustum);

    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual bool ExportGame(SExportStreams* data);
    virtual bool GetBox(Fbox& box);
    virtual void OnFrame();

    void         Play();
    void         Stop();

    virtual void OnUpdateTransform();

    IC bool      RefCompare(LPCSTR ref_name)
    {
        VERIFY(ref_name && ref_name[0]);
        return (0 == stricmp(ref_name, GetReferenceName()));
    }

    bool         Compile(LPCSTR ref_name);

    // device dependent routine
    virtual void OnDeviceCreate();
    virtual void OnDeviceDestroy();

    virtual void FillProp(LPCSTR pref, PropItemVec& items);
    virtual bool GetSummaryInfo(SSceneSummary* inf);
};
