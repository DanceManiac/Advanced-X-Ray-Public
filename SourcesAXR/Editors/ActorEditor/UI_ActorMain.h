// Roman-n/HybridXRay e9e52c53, ActorEditor/UI_ActorMain.h
#pragma once
#include "../xrECore/Editor/ui_main.h"
#include "../../Layers/xrAPI/xrGameManager.h"
#include "../xrECore/Editor/EditorPreferences.h"

enum
{
    COMMAND_EXTFIRST_EXT = COMMAND_MAIN_LAST - 1,

    COMMAND_MAKE_PREVIEW,
    COMMAND_IMPORT,
    COMMAND_EXPORT_OGF,
    COMMAND_EXPORT_OMF,
    COMMAND_EXPORT_DM,
    COMMAND_EXPORT_OBJ,
    COMMAND_EXPORT_CPP,
    COMMAND_BATCH_CONVERT,
    COMMAND_PREVIEW_OBJ_PREF,
    COMMAND_SELECT_PREVIEW_OBJ,
    COMMAND_SHOW_CLIPMAKER,
    COMMAND_OPTIMIZE_MOTIONS,
    COMMAND_MAKE_THUMBNAIL,
    COMMAND_CHANGE_TARGET,

    COMMAND_FILE_MENU,
    COMMAND_LOAD_FIRSTRECENT,
};
//------------------------------------------------------------------------------

class CActorMain: public TUI
{
    typedef TUI  inherited;

    virtual void RealUpdateScene();

public:
    CActorMain();
    virtual ~CActorMain();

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
        return "actor";
    }
    virtual LPCSTR EditorDesc()
    {
        if (xrGameManager::GetGame() == EGame::SHOC)
            return "Actor Editor [ShoC]";
        else if (xrGameManager::GetGame() == EGame::CS)
            return "Actor Editor [CS]";
        else
            return "Actor Editor [CoP]";
    }
    HICON        EditorIcon() override;

    virtual bool ApplyShortCut(DWORD Key, TShiftState Shift);
    virtual bool ApplyGlobalShortCut(DWORD Key, TShiftState Shift);

    // commands
    virtual void RegisterCommands();

protected:
    virtual void     OnDrawUI();

    virtual Ivector2 GetRenderMousePosition() const;
};
extern CActorMain* AUI;

class CAEPreferences: public CCustomPreferences
{
    typedef CCustomPreferences inherited;

public:
    CAEPreferences(): bAlwaysShowKeyBar12(FALSE), bAlwaysShowKeyBar34(FALSE) {}
    BOOL         bAlwaysShowKeyBar12;
    BOOL         bAlwaysShowKeyBar34;

    virtual void Load(CInifile*);
    virtual void Save(CInifile*);
    virtual void FillProp(PropItemVec& items);
};
