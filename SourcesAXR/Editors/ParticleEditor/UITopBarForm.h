// Roman-n/HybridXRay e9e52c53, ParticleEditor/UITopBarForm.h
#pragma once
#include "../xrECore/Editor/EditorTexture.h"

class UIParticleTopBarForm: public xrUI
{
public:
    UIParticleTopBarForm();
    virtual ~UIParticleTopBarForm();
    virtual void Draw();

private:
    void        ClickUndo();
    EditorTexture m_tUndo;
    u32         m_timeUndo;
    void        ClickRedo();
    EditorTexture m_tRedo;
    u32         m_timeRedo;

    void        ClickSaveParticles();
    EditorTexture m_tSaveParticles;
    void        ClickReloadParticles();
    EditorTexture m_tReloadParticles;

    void        ClickOpen();
    EditorTexture m_tOpen;
    void        ClickSaveXr();
    EditorTexture m_tSaveXr;

    void        ClickOpenGameData();
    EditorTexture m_tOpenGameData;

    void        ClickValidate();
    EditorTexture m_tValidate;
};
