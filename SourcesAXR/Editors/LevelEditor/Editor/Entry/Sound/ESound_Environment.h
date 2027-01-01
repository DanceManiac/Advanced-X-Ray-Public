// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Sound/ESound_Environment.h
#pragma once
#include "../Shape/EShape.h"
#include "../../../Scene/SceneResources.h"

class ESoundEnvironment: public CEditShape
{
    typedef CCustomObject inherited;
    CInifile::Items SourceFields;

    friend class CLevelSoundManager;
    // Env
    shared_str m_EnvInner;
    shared_str m_EnvOuter;

    void       OnChangeEnvs(PropValue* prop);

public:
    void get_box(Fmatrix& m);

public:
    void Bind(const ESoundEnvironmentData& Data, int Part);
    void Capture(ESoundEnvironmentData& Data) const;
    ESoundEnvironment(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    ~ESoundEnvironment();
    virtual bool CanAttach()
    {
        return true;
    }
    virtual void OnUpdateTransform();

    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual void FillProp(LPCSTR pref, PropItemVec& values);
    virtual bool GetSummaryInfo(SSceneSummary* inf);
    virtual void OnSceneUpdate();
};
