// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHSoundEnvTools.h
//---------------------------------------------------------------------------
#ifndef SHSoundEnvPanelH
#define SHSoundEnvPanelH
#include "SHPanel.h"
#include "../../xrSound/Sound.h"
#include "SHSoundEnvTools.h"
#include "../../xrSound/soundrender_environment.h"

// refs
class PropValue;

class CSHSoundEnvPanel: public ISHPanel
{
    void ItemExist(LPCSTR name, bool& res)
    {
        res = !!FindItem(name);
    }
    CSoundRender_Environment* FindItem(LPCSTR name);
    void                      SetCurrentEnv(CSoundRender_Environment* B);

    CSHSoundEnvTools Document{0};
    SoundEnvironment_LIB& m_Library = Document.m_Library;

    shared_str                m_SoundName;
    CSound_params             m_Params;
    ref_sound                 m_PreviewSnd;
    bool                      PreviewFocused = false;
    bool                      ResumePlayback = false;
    void                      OnControlClick(ButtonValue* sender, bool& bModif, bool& bSafe);
    void                      OnChangeWAV(PropValue* prop);

    void                      OnRevResetClick(ButtonValue* sender, bool& bModif, bool& bSafe);
    void                      OnEnvSizeChange(PropValue* sender);
    void                      OnEnvChange(PropValue* sender);

public:
    CSoundRender_Environment  m_EnvSrc;
    CSoundRender_Environment* m_Env;
    virtual void              AppendItem(LPCSTR folder_name, LPCSTR parent = 0);
    virtual void              OnRemoveItem(LPCSTR name, EItemType type);
    virtual void              OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type);
    virtual void              FillItemList();

    void UseEnvironment();

public:
    CSHSoundEnvPanel(const ISHInit& init);
    virtual ~CSHSoundEnvPanel();

    virtual LPCSTR ToolsName()
    {
        return "Sound Environment";
    }

    bool Load() override;
    virtual bool Save();
    void WriteHistory(CMemoryWriter& Data) override;
    bool ReadHistory(IReader& Data) override;

    virtual bool OnCreate();
    virtual void OnDestroy();
    virtual void OnActivate();
    virtual void OnDeactivate();
    void OnPreviewFocus(bool Focused) override;
    friend bool CheckSoundPreview(bool Select, bool Focused);

    // misc
    virtual void ResetCurrentItem();
    virtual void SetCurrentItem(LPCSTR name, bool bView);
    virtual void ApplyChanges(bool bForced = false);

    virtual void RealUpdateProperties();
    virtual void RealUpdateList();

    virtual void OnFrame();
    virtual void OnRender();

    virtual void OnDeviceCreate()
    {
        ;
    }
    virtual void OnDeviceDestroy()
    {
        ;
    }
};
//---------------------------------------------------------------------------

#endif
