// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Light/ESceneLightTools.h
#pragma once
#include "../Base/ESceneCustomOTools.h"

#include "../../../Scene/ESceneCustomOTool.h"
#include "../../../../xrECore/Editor/EditorRenderDevice.h"

class ESceneLightTool: public ESceneCustomOTool, private pureDrawUI
{
    typedef ESceneCustomOTool inherited;
    friend class SceneBuilder;
    friend class CLight;
    friend class UIWeatherPropForm;

    void OnLightSunChanged(PropValue* sender);

protected:
    enum
    {
        flShowSun         = (1 << 31),
        flShowControlName = (1 << 30),
        flWthrSunDir      = (1 << 29),
        flWthrHemi        = (1 << 28)
    };

    Flags32            m_Flags;
    // hemisphere
    u32                m_HemiControl;
    // sun
    Fvector2           m_SunShadowDir;

    // run time
    shared_str Renaming;

protected:
    // light control
    int       lcontrol_last_idx;
    RTokenVec lcontrols;
    void      OnControlAppendClick(ButtonValue* sender, bool& bDataModified, bool& bSafe);
    void      OnControlRenameRemoveClick(ButtonValue* sender, bool& bDataModified, bool& bSafe);

protected:
    // controls
    virtual void CreateControls();
    virtual void RemoveControls();

public:
    ESceneLightTool();
    virtual ~ESceneLightTool();

    virtual void Clear(bool bSpecific = false);

    // definition
    IC LPCSTR    ClassName()
    {
        return "light";
    }
    IC LPCSTR ClassDesc()
    {
        return "Light"_RU >> u8"Свет";
    }
    IC int RenderPriority()
    {
        return 10;
    }

    // IO
    virtual bool IsNeedSave()
    {
        return true;
    }
    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile&);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile&, int id);
    virtual bool LoadSelection(IReader&);
    virtual void SaveSelection(IWriter&);

    // utils
    virtual bool Validate(bool full_build);

    virtual void BeforeRender();
    virtual void OnRender(int priority, bool strictB2F);


    SEditorLighting Lighting;
    void BindSettings(ESceneObjectLayer<CLightData>& Part);
    void CaptureSettings(ESceneObjectLayer<CLightData>& Part);

    virtual void FillProp(LPCSTR pref, PropItemVec& items);

    xr_string    GenLightControlName();
    xr_rtoken*   FindLightControl(int id);
    RTokenVecIt  FindLightControlIt(LPCSTR name);
    xr_rtoken*   FindLightControl(LPCSTR name)
    {
        RTokenVecIt it = FindLightControlIt(name);
        return it != lcontrols.end() ? &*it : 0;
    }
    void                   AppendLightControl(LPCSTR name, u32* idx = 0);
    void                   RemoveLightControl(LPCSTR name);

    virtual CCustomObject* CreateObject(LPVOID data, LPCSTR name);

private:
    virtual void OnDrawUI();
};
