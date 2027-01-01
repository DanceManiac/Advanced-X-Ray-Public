#pragma once
#include "../../../xrEProps/stdafx.h"
#include "../../../xrECore/Editor/EditorTexture.h"
#include "UIToolCustom.h"
class ESceneObjectTool;

class UIObjectTool: public UIToolCustom
{
public:
    UIObjectTool();
    virtual ~UIObjectTool();
    virtual void Draw();
    void         RefreshList();
    const char*  Current()
    {
        return m_Current;
    }
    virtual void      OnDrawUI();
    ESceneObjectTool* ParentTools;

private:
    void              OnItemFocused(ListItem* item);
    void              SelByRefObject(bool flag);
    void              MultiSelByRefObject(bool flag);
    void              ClearSurface(bool selected);
    void              RefreshListInternal();
    const char*       m_Current;
    UIItemListForm*   m_ObjectList;
    bool              m_MultiAppend;
    bool              m_PropRandom;
    bool              m_RandomAppend;
    float             m_selPercent;
    bool              m_Selection;

    EditorTexture       m_TextureNull;
    ImTextureID       m_RealTexture;
    ImTextureID       m_RemoveTexture;
    UIPropertiesForm* m_Props;
};
