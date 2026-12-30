// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIEditLightAnim.h
#pragma once
#include "EditorTexture.h"
class UIEditLightAnim;
UIEditLightAnim* EditorLightAnimations();
ID3D11Device* EditorPreviewDevice();
class CLAItem;
class UIEditLightAnimForm: public xrUI
{
public:
    UIEditLightAnimForm();
    virtual ~UIEditLightAnimForm();
    virtual void Draw();

public:
    static void Update();
    static bool Show();
    static void Shutdown();
    bool Save();
    bool Reload();

private:
    static UIEditLightAnimForm* Form;

private:
    void              UpdateProperties();
    UIItemListForm*   m_Items;
    UIPropertiesForm* m_Props;
    EditorTexture     m_TextureNull;
    void              InitializeItems();

private:
    void           RenderItem();
    ImTextureID    m_ItemTexture;
    CLAItem*       m_CurrentItem;
    bool           m_Modife;

private:
    void OnCreateKeyClick();
    void OnModified();
    void OnItemFocused(ListItem*);
    bool OnFrameCountAfterEdit(PropValue* v, s32& val);
    void OnCloneItem(LPCSTR parent_path, LPCSTR new_full_name);
    void OnCreateItem(LPCSTR path);
    void OnRemoveItem(LPCSTR name, EItemType type);
    void OnRenameItem(LPCSTR old_full_name, LPCSTR new_full_name, EItemType type);

private:
    void           RenderPointer();
    void           FillRectPointer(const ImVec4& rect, u32 color, bool plus_one = false);
    void           FrameRectPointer(const ImVec4& rect, u32 color);
    float          m_PointerWeight;
    bool           m_PointerResize;
    ImTextureID    m_PointerTexture;
    xr_vector<u32> m_PointerRawImage;
    int            m_PointerValue;
    bool           m_RenderAlpha;
};
