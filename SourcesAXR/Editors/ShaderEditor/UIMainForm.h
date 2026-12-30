// Roman-n/HybridXRay e9e52c53, ShaderEditor/UIMainForm.h
#pragma once
class UIShaderMainForm: public xrUI
{
public:
    bool Initialize();
    virtual ~UIShaderMainForm();
    virtual void      Draw();
    bool              Frame();
    IC UIShaderLeftBarForm* GetLeftBarForm()
    {
        return m_LeftBar;
    }
    IC UIShaderTopBarForm* GetTopBarForm()
    {
        return m_TopBar;
    }
    IC UIShaderRightBarForm* GetRightBarForm()
    {
        return m_RightBar;
    }

private:
    UIShaderTopBarForm*   m_TopBar = nullptr;
    UIRenderForm*   m_Render = nullptr;
    UIShaderMainMenuForm* m_MainMenu = nullptr;
    UIShaderLeftBarForm*  m_LeftBar = nullptr;
    UIShaderRightBarForm* m_RightBar = nullptr;
};
extern UIShaderMainForm* ShaderMainForm;
