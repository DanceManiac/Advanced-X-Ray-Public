// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/FogVolume/ESceneFogVolumeTools.h
#pragma once
#include "../../Entry/Shape/EShape.h"
#include "../../../Scene/GroupObject.h"
#include "../Base/ESceneCustomOTools.h"

class EFogVolume;

enum
{
    fvEmitter   = 0,
    fvOcclusion = 1,
};

class ESceneFogVolumeTool: public ESceneCustomOTool
{
    typedef ESceneCustomOTool inherited;

protected:
    u32          m_group_counter = 0;
    // controls
    virtual void CreateControls();
    virtual void RemoveControls();

public:
    ESceneFogVolumeTool(): ESceneCustomOTool(OBJCLASS_FOG_VOL)
    {
        ;
    }
    // definition
    IC LPCSTR ClassName()
    {
        return "fog_volume";
    }
    IC LPCSTR ClassDesc()
    {
        return "Scene fog volumes"_RU >> u8"Объёмный Туман";
    }
    IC int RenderPriority()
    {
        return 11;
    }

    virtual void Clear(bool bSpecific = false);
    // IO
    virtual bool IsNeedSave()
    {
        return inherited::IsNeedSave();
    }
    virtual bool           LoadStream(IReader&);
    virtual bool           LoadLTX(CInifile&);
    virtual void           SaveStream(IWriter&);
    virtual void           SaveLTX(CInifile&, int id);
    virtual bool           LoadSelection(IReader&);
    virtual void           SaveSelection(IWriter&);

    virtual CCustomObject* CreateObject(LPVOID data, LPCSTR name);

    void                   GroupSelected();
    void                   UnGroupCurrent();
    void                   RegisterGroup(u32 group);
    void                   Selected(EFogVolume* fv);
};

class EFogVolume: public CEditShape
{
    typedef CCustomObject inherited;
    CInifile::Items SourceFields;
    void                  OnChangeEnvs(PropValue* prop);

public:
    xr_vector<shared_str> Profiles;
    u8         m_volumeType;
    u32        m_group_id;
    shared_str m_volume_profile;

    void Bind(const EFogVolumeData& Data, int Part);
    void Capture(EFogVolumeData& Data) const;
    EFogVolume(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~EFogVolume();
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

protected:
    virtual void Select(int flag);
};
