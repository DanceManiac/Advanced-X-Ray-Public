// Roman-n/HybridXRay e9e52c53, ActorEditor/UITopBarForm.h
#pragma once
class UIActorTopBarForm: public xrUI
{
public:
    UIActorTopBarForm();
    virtual ~UIActorTopBarForm();
    virtual void Draw();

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

    void        ClickOpenGameData();
    EditorTexture m_tOpenGameData;
    bool        m_Simulate;
};
