// Roman-n/HybridXRay e9e52c53, ShaderEditor/UITopBarForm.h
#pragma once
#include "../xrECore/Editor/EditorTexture.h"

class UIShaderTopBarForm: public xrUI
{
public:
    UIShaderTopBarForm();
    virtual ~UIShaderTopBarForm();
    virtual void Draw();

private:
    void        ClickUndo();
    EditorTexture m_tUndo;
    u32         m_timeUndo;
    void        ClickRedo();
    EditorTexture m_tRedo;
    u32         m_timeRedo;

    void        ClickSave();
    EditorTexture m_tSave;
    void        ClickReload();
    EditorTexture m_tReload;

    void        ClickOpenGameData();
    EditorTexture m_tOpenGameData;
};
