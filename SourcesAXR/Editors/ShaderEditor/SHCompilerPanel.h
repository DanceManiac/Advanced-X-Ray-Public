// Roman-n/HybridXRay e9e52c53, ShaderEditor/SHCompilerTools.h
//---------------------------------------------------------------------------
#ifndef SHCompilerPanelH
#define SHCompilerPanelH


#include "SHPanel.h"
#include "SHCompilerTools.h"

// refs
class PropValue;

class CSHCompilerPanel: public ISHPanel
{
    void ItemExist(LPCSTR name, bool& res)
    {
        res = !!FindItem(name);
    }
    Shader_xrLC*    FindItem(LPCSTR name);
    CSHCompilerTools Document{0};
    Shader_xrLC_LIB& m_Library = Document.m_Library;

    ListItem*       m_Selected;

public:
    Shader_xrLC* m_Shader;
    virtual void OnRemoveItem(LPCSTR name, EItemType type);
    virtual void OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type);
    virtual void AppendItem(LPCSTR path, LPCSTR parent = 0);
    virtual void FillItemList();

public:
    CSHCompilerPanel(const ISHInit& init);
    virtual ~CSHCompilerPanel();

    virtual LPCSTR ToolsName()
    {
        return "Compiler Shader";
    }

    bool Load() override;
    virtual bool Save();
    void WriteHistory(CMemoryWriter& Data) override;
    bool ReadHistory(IReader& Data) override;

    virtual bool OnCreate();
    virtual void OnDestroy();
    virtual void OnActivate();
    virtual void OnDeactivate();

    // misc
    virtual void ResetCurrentItem();
    virtual void SetCurrentItem(LPCSTR name, bool bView);
    virtual void ApplyChanges(bool bForced = false);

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
};
//---------------------------------------------------------------------------
#endif
