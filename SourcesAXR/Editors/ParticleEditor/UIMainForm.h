// Roman-n/HybridXRay e9e52c53, ParticleEditor/UIMainForm.h
#pragma once
#include "../xrECore/Editor/EditorTexture.h"
class UIParticleLeftBarForm;
class UIParticleRightBarForm;
class UIParticleMainMenuForm;
class UIParticleTopBarForm;
class UIRenderForm;
class UIParticleMainForm: public xrUI
{
public:
    bool Initialize();
    virtual ~UIParticleMainForm();
    virtual void      Draw();
    bool              Frame();
    IC UIParticleLeftBarForm* GetLeftBarForm()
    {
        return m_LeftBar;
    }
    IC UIParticleTopBarForm* GetTopBarForm()
    {
        return m_TopBar;
    }

private:
    UIParticleTopBarForm*   m_TopBar = nullptr;
    UIRenderForm*   m_Render = nullptr;
    UIParticleMainMenuForm* m_MainMenu = nullptr;
    UIParticleLeftBarForm*  m_LeftBar = nullptr;
    UIParticleRightBarForm* m_RightBar = nullptr;
};
extern UIParticleMainForm* ParticleMainForm;
