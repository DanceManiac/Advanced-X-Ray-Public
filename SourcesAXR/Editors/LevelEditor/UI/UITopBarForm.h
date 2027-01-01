#pragma once
#include "../../xrECore/Editor/EditorTexture.h"
class UITopBarForm: public xrUI
{
public:
    UITopBarForm();
    virtual ~UITopBarForm();
    virtual void Draw();
    bool         VerifySpaceRestrictors() const
    {
        return m_VerifySpaceRestrictors;
    }

private:
    void        ClickUndo();
    EditorTexture m_tUndo;
    u32         m_timeUndo;
    void        ClickRedo();
    EditorTexture m_tRedo;
    u32         m_timeRedo;

    void        ClickNew();
    EditorTexture m_tNew;
    void        ClickOpen();
    EditorTexture m_tOpen;
    void        ClickSave();
    EditorTexture m_tSave;

    void        ClickReloadConfigs();
    EditorTexture m_tReloadConfigs;
    void        ClickOpenGameData();
    EditorTexture m_tOpenGameData;

    void        ClickCForm();
    EditorTexture m_tCForm;
    void        ClickAIMap();
    EditorTexture m_tAIMap;
    void        ClickGGraph();
    EditorTexture m_tGGraph;
    void        ClickPlayInEditor();
    EditorTexture m_tPlayInEditor;
    void        ClickBuildAndMake();
    EditorTexture m_tBuildAndMake;
    void        ClickTerminated();
    EditorTexture m_tTerminated;
    void        ClickPlayPC();
    EditorTexture m_tPlayPC;
    void        ClickPlayCleanGame();
    EditorTexture m_tPlayCleanGame;
    bool        m_VerifySpaceRestrictors;
    bool        m_Simulate;
};
