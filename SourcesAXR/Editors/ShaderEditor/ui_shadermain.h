// Roman-n/HybridXRay e9e52c53, ShaderEditor/ui_shadermain.h
#pragma once
#include "../xrECore/Editor/ui_main.h"
#include "../../Layers/xrAPI/xrGameManager.h"

enum
{
    COMMAND_EXTFIRST_EXT = COMMAND_MAIN_LAST - 1,
    COMMAND_UPDATE_LIST,
};
//------------------------------------------------------------------------------
class CShaderMain: public TUI
{
    typedef TUI  inherited;

    virtual void RealUpdateScene();
    virtual void RealQuit();
    void IR_OnActivate() override;
    void IR_OnDeactivate() override;

public:
    CShaderMain();
    virtual ~CShaderMain();

    virtual LPSTR  GetCaption();

    virtual void   ResetStatus();
    virtual void   SetStatus(LPCSTR s, bool bOutLog);
    virtual void   ProgressDraw();
    virtual void   OutCameraPos();
    virtual void   OutUICursorPos();
    virtual void   OutGridSize();
    virtual void   OutInfo();

    virtual LPCSTR EditorName()
    {
        return "shader";
    }
    virtual LPCSTR EditorDesc()
    {
        if (xrGameManager::GetGame() == EGame::SHOC)
            return "Shader Editor [ShoC]";
        else if (xrGameManager::GetGame() == EGame::CS)
            return "Shader Editor [CS]";
        else
            return "Shader Editor [CoP]";
    }
    HICON        EditorIcon() override;

    virtual bool ApplyShortCut(DWORD Key, TShiftState Shift);
    virtual bool ApplyGlobalShortCut(DWORD Key, TShiftState Shift);

    // commands
    virtual void RegisterCommands();

protected:
    virtual void OnDrawUI();
};
