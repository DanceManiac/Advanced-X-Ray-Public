// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIAboutForm.h
#pragma once
#include "EditorTexture.h"


class UIAboutForm: public xrUI
{
public:
    UIAboutForm();
    virtual ~UIAboutForm();
    virtual void Draw();

    static void  Update();
    static void  Show();
    static void  Shutdown();

private:
    static UIAboutForm* Form;
    EditorTexture         m_cocr_icon;

    EditorTexture         m_discord_icon;
    EditorTexture         m_github_icon;
    EditorTexture         m_githubHXR_icon;
    EditorTexture         m_gitea_icon;
    EditorTexture         m_vk_icon;
    EditorTexture         m_stalkerue_icon;
};
