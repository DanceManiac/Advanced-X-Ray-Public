#include "../../xrCore/xrCore.h"
#include "SHToolsInterface.h"

bool ISHTools::Load(LPCSTR Filename)
{
    if (!Filename || !*Filename)
        return false;
    IReader* Stream = FS.r_open(Filename);
    if (!Stream)
        return false;
    const bool Loaded = ReadHistory(*Stream);
    FS.r_close(Stream);
    if (!Loaded)
        return false;
    m_LastSelection = FirstItem();
    History.Clear();
    Modified();
    History.MarkSaved();
    return true;
}

bool ISHTools::Save(LPCSTR Filename)
{
    if (!Filename || !*Filename || !FirstItem() || !SaveLibrary(Filename))
        return false;
    Modified();
    History.MarkSaved();
    return true;
}

bool ISHTools::SetCurrentItem(LPCSTR Name)
{
    if (!ValidName(Name) || !ItemExists(Name))
        return false;
    m_LastSelection = Name;
    return true;
}

void ISHTools::Modified()
{
    if (DeferSnapshots)
        return;
    CMemoryWriter Data;
    WriteHistory(Data);
    History.Push(Data, UndoLimit);
}

bool ISHTools::StepHistory(bool Forward)
{
    if (!History.Step(Forward, [this](IReader& Data) { return ReadHistory(Data); }))
        return false;
    if (!ItemExists(m_LastSelection.c_str()))
        m_LastSelection = FirstItem();
    return true;
}
