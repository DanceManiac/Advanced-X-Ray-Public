// Roman-n/HybridXRay e9e52c53, ActorEditor/UILeftBarForm.h
#pragma once

class UIActorLeftBarForm: public xrUI
{
public:
    enum RenderMode
    {
        Render_Editor,
        Render_Engine
    };
    UIActorLeftBarForm();
    virtual ~UIActorLeftBarForm();
    virtual void  Draw();
    IC RenderMode GetRenderMode()
    {
        return m_RenderMode;
    }
    void   SetRenderMode(bool bEngineNode);
    IC int GetPickMode() const
    {
        return m_PickMode;
    }

private:
    int        m_PickMode;
    RenderMode m_RenderMode;
};
