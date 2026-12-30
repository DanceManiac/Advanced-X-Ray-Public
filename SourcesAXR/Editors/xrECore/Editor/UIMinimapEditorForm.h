// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIMinimapEditorForm.h
#pragma once
#include "EditorTexture.h"
//---------------------------------------------------------------------------
class UIMinimapEditorForm: public xrUI
{
public:
    UIMinimapEditorForm();
    virtual ~UIMinimapEditorForm();
    virtual void Draw();

    static void  Update();
    static void  Show();
    static void  Shutdown();

private:
    static UIMinimapEditorForm* Form;

    ImTextureID                 m_Texture;
    ImTextureID                 m_TextureRemove;

    void                        LoadClick();
};
