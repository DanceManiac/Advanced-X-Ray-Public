// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHGameMtlPairTools.h
//---------------------------------------------------------------------------
#ifndef SHGameMtlPairToolsH
#define SHGameMtlPairToolsH

#include "SHPanel.h"


// refs
class PropValue;

class CSHGameMtlPairTools: public ISHPanel
{
    ISHPanel* m_GameMtlTools;
    u32       m_StoreFlags;

public:
    SDKMaterialPair* m_MtlPair;
    virtual void  AppendItem(LPCSTR folder_name, LPCSTR parent_name = 0) {}
    virtual void  FillItemList();

public:
    CSHGameMtlPairTools(const ISHInit& init);
    virtual ~CSHGameMtlPairTools();

    virtual LPCSTR ToolsName()
    {
        return "Game Material Pairs";
    }

    bool Load() override;
    virtual bool Save();
    void WriteHistory(CMemoryWriter& Data) override;
    bool ReadHistory(IReader& Data) override;
    virtual void ApplyChanges(bool bForced = false);
    void Modified() override;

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
#endif   // SHGameMaterialToolsH
