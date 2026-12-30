// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHGameMtlTools.h
//---------------------------------------------------------------------------
#ifndef SHGameMtlPanelH
#define SHGameMtlPanelH

#include "SHPanel.h"
#include "SHGameMtlTools.h"


// refs
class PropValue;

class CSHGameMtlPanel: public ISHPanel
{
    CSHGameMtlTools Document;
    BOOL      m_CreatingMtl;
    xr_string m_CreatingMtlPath;
    ISHPanel* m_GameMtlPairTools;
    void      ItemExist(LPCSTR name, bool& res)
    {
        res = !!FindItem(name);
    }
    SDKMaterial* FindItem(LPCSTR name);

public:
    SDKMaterial*    m_Mtl;
    virtual void AppendItem(LPCSTR path, LPCSTR parent_name = 0);
    virtual void AppendItem(LPCSTR path, bool dynamic = false, SDKMaterial* parent = 0);
    virtual void OnRemoveItem(LPCSTR name, EItemType type);
    virtual void OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type);
    void         FillChooseMtlType(ChooseItemVec& items, void* param);

    virtual void FillItemList();

public:
    CSHGameMtlPanel(const ISHInit& init);
    virtual ~CSHGameMtlPanel();

    virtual LPCSTR ToolsName()
    {
        return "Game Materials";
    }

    bool Load() override;
    virtual bool Save();
    void WriteHistory(CMemoryWriter& Data) override;
    bool ReadHistory(IReader& Data) override;
    virtual void ApplyChanges(bool bForced = false);

    virtual bool OnCreate();
    virtual void OnDestroy();
    virtual void OnActivate();
    virtual void OnDeactivate();

    // misc
    virtual void ResetCurrentItem();
    virtual void SetCurrentItem(LPCSTR name, bool bView);

    virtual void RealUpdateProperties();
    virtual void RealUpdateList();

    virtual void OnFrame();
    virtual void OnRender()
    {
        ;
    }

    virtual void OnDeviceCreate()
    {
        ;
    }
    virtual void OnDeviceDestroy()
    {
        ;
    }

    virtual void OnDrawUI();
};
//---------------------------------------------------------------------------
#endif   // SHGameMtlPanelH
