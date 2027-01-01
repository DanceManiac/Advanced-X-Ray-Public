// Roman-n/HybridXRay e9e52c53, ShaderEditor/UI_shadertools.h
//---------------------------------------------------------------------------
#ifndef UI_ShaderToolsH
#define UI_ShaderToolsH

#include "SHPanel.h"
#include "../xrECore/Engine/xrGameMaterialLibraryEditors.h"
// refs
class CEditableObject;
class CLibObject;
class IBlender;

class CShaderTool: public CToolCustom
{
    typedef CToolCustom inherited;

    void                RegisterTools();
    void                UnregisterTools();
    void                RealUpdateProperties();
    void                RealUpdateList();

    enum
    {
        flRefreshProps = (1ul << 0ul),
        flRefreshList  = (1ul << 1ul),
    };
    Flags32 m_Flags;

    SEditorLighting Lighting;
    void    PrepareLighting();

public:
    UIItemListForm*   m_Items;
    UIPropertiesForm* m_ItemProps;
    UIPropertiesForm* m_PreviewProps;

    DEFINE_MAP(EToolsID, ISHPanel*, ToolsMap, ToolsPairIt);
    ToolsMap  m_Tools;
    ISHPanel* m_Current;
    ISHPanel* Current()
    {
        return m_Current;
    }

    void OnItemFocused(ListItem* items);

public:
    xrGameMaterialLibraryEditors& Materials;
    explicit CShaderTool(xrGameMaterialLibraryEditors& Owner);
    virtual ~CShaderTool();

    void RenderObject(CEditableObject& Object, const xr_vector<CSurface>& Surfaces);
    virtual void   Render();
    virtual void   RenderEnvironment();
    virtual void   OnFrame();

    virtual bool   OnCreate();
    virtual void   OnDestroy();

    virtual bool   IfModified();
    virtual bool   IsModified();
    virtual void   Modified();

    virtual LPCSTR GetInfo();

    virtual void   ZoomObject(BOOL bSelOnly);

    virtual bool   Load(LPCSTR name);
    virtual bool   Save(LPCSTR name, bool bInternal = false);
    virtual void   Reload();
    bool RequestReload();
    bool ReloadMaterials();
    ISHPanel* Document();
    bool StepHistory(bool Forward);
    CCommandVar CommandUndo(CCommandVar, CCommandVar) { return StepHistory(false); }
    CCommandVar CommandRedo(CCommandVar, CCommandVar) { return StepHistory(true); }

    virtual void   OnDeviceCreate();
    virtual void   OnDeviceDestroy();

    virtual void   Clear()
    {
        inherited::Clear();
    }

    virtual void OnShowHint(SStringVec& SS);

    virtual bool MouseStart(TShiftState Shift)
    {
        return inherited::MouseStart(Shift);
    }
    virtual bool MouseEnd(TShiftState Shift)
    {
        inherited::MouseEnd(Shift);
        return false;
    }
    virtual void MouseMove(TShiftState Shift)
    {
        inherited::MouseMove(Shift);
    }

    virtual bool Pick(TShiftState Shift)
    {
        return false;
    }
    virtual bool RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n);

    virtual void ShowProperties(LPCSTR focused_item);
    virtual void UpdateProperties(BOOL bForced = false)
    {
        m_Flags.set(flRefreshProps, TRUE);
        if (bForced)
            RealUpdateProperties();
    }
    virtual void RefreshProperties() {}
    virtual void UpdateList(bool bForced = false)
    {
        m_Flags.set(flRefreshList, TRUE);
        if (bForced)
            RealUpdateList();
    }
    virtual bool GetSelectionPosition(Fmatrix& result);

    LPCSTR       CurrentToolsName();

    void         OnChangeEditor(ISHPanel* tools);

    void         ApplyChanges();

    ISHPanel*    FindTools(EToolsID id);
    //  ISHPanel*			FindTools			(TElTabSheet* sheet);

    // commands
    CCommandVar  CommandSave(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandSaveBackup(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandReload(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandClear(CCommandVar p1, CCommandVar p2);

    CCommandVar  CommandUpdateList(CCommandVar p1, CCommandVar p2);
};
extern CShaderTool* STools;
//---------------------------------------------------------------------------
#endif
