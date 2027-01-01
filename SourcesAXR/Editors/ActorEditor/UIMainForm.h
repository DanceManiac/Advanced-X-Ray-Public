// Roman-n/HybridXRay e9e52c53, ActorEditor/UIMainForm.h
#pragma once
class UIActorMainForm: public xrUI
{
public:
    bool Initialize();
    virtual ~UIActorMainForm();
    virtual void      Draw();
    bool              Frame();
    IC UIActorLeftBarForm* GetLeftBarForm()
    {
        return m_LeftBar;
    }
    IC UIActorTopBarForm* GetTopBarForm()
    {
        return m_TopBar;
    }
    IC UIKeyForm* GetKeyForm()
    {
        return m_KeyForm;
    }

    IC UIRenderForm* GetRenderForm()
    {
        return m_Render;
    }

private:
    UIActorTopBarForm*   m_TopBar = nullptr;
    UIRenderForm*   m_Render = nullptr;
    UIActorMainMenuForm* m_MainMenu = nullptr;
    UIActorLeftBarForm*  m_LeftBar = nullptr;
    UIKeyForm*      m_KeyForm = nullptr;
};
extern UIActorMainForm* ActorMainForm;
