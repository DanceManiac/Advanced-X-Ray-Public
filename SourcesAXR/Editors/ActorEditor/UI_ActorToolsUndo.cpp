// Roman-n/HybridXRay e9e52c53, ActorEditor/UI_ActorToolsUndo.cpp
#include "stdafx.h"

// History lives with the document. Loading a file establishes the saved revision.
void CActorTools::UndoClear()
{
    if (!m_pEditObject)
        return;
    m_pEditObject->History.Clear();
    m_pEditObject->Modified();
    if (!m_bObjectModified)
        m_pEditObject->History.MarkSaved();
}

void CActorTools::UndoSave()
{
    UI->RedrawScene();
    if (!m_pEditObject || !EPrefs->scene_undo_level)
        return;
    CMemoryWriter Data;
    m_pEditObject->WriteBody(Data);
    m_pEditObject->History.Push(Data, EPrefs->scene_undo_level);
}

bool CActorTools::StepHistory(bool Forward)
{
    if (!m_pEditObject || !EPrefs->scene_undo_level)
        return false;
    PhysicsStopSimulate();
    if (!m_pEditObject->StepHistory(Forward))
        return false;
    m_Props->ClearProperties();
    m_ObjectItems->ClearList();
    m_RenderObject.Clear();
    appended_motions.clear();
    m_CurrentMotion.clear();
    m_CurrentSlot = 0;
    m_EditMode = emObject;
    m_bObjectModified = m_pEditObject->IsModified();
    ActorMainForm->GetLeftBarForm()->SetRenderMode(false);
    UpdateProperties();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    UI->RedrawScene();
    return true;
}

bool CActorTools::Undo()
{
    return StepHistory(false);
}

bool CActorTools::Redo()
{
    return StepHistory(true);
}
