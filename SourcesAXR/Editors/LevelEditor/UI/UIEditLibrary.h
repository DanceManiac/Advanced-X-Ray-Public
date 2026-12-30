// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/UIEditLibrary.h
#pragma once
#include "../../xrEProps/stdafx.h"
#include "../../xrECore/Editor/EditorTexture.h"

class CSceneObject;
class CEditorRenderDevice;

class UIEditLibrary: public xrUI
{
public:
    UIEditLibrary();
    virtual ~UIEditLibrary();

    static void Update();
    static void Show();
    static void Close();
    static bool OnRender(CEditorRenderDevice& Renderer);
    static void ZoomObject();

    EditorTexture m_NullTexture;
    ID3D11ShaderResourceView* m_RealTexture = nullptr;

    void        OnItemFocused(ListItem* item);

private:
    friend class EditorSession;
    static UIEditLibrary*    Form;

    virtual void             Draw();
    void                     DrawObjects();

    void                     DrawRightBar();
    void                     InitObjects();
    void                     OnMakeThmClick();
    void                     ExportObject(bool LightWave);
    void                     OnPreviewClick();

    void                     MakeLOD(bool highQuality);
    void                     GenerateLOD(RStringVec& props, bool bHighQuality);

    void                     RefreshSelected();
    void                     ChangeReference(const RStringVec& items);
    bool                     SelectionToReference(ListItemsVec* props);

    UIItemListForm*          m_ObjectList;
    UIPropertiesForm*        m_Props;
    LPCSTR                   m_Current = nullptr;
    bool                     m_Preview;
    ListItem*                m_Selected;

    bool                     m_SelectLods;
    bool                     m_HighQualityLod;

    xr_vector<CSceneObject*> m_pEditObjects;
};
