// Adapted from Roman-n/HybridXRay e9e52c53, UI_ParticleTools.cpp.
#include "ParticleLibraryDocument.h"

bool SParticlePreviewData::Build(CPSLibrary& Library, PS::CPEDef* Effect, PS::CPGDef* Parent, int Index)
{
    Group.clear();
    Data.clear();
    Effects.clear();
    Definitions.clear();
    if (Index < -1 || (Effect && Parent))
        return false;
    if (Index >= 0)
    {
        if (!Parent || size_t(Index) >= Parent->m_Effects.size())
            return false;
        Effect = Library.FindPED(*Parent->m_Effects[Index]->m_EffectName);
        Parent = nullptr;
    }
    auto Append = [this](PS::CPEDef* Item)
    {
        if (!Item || !Item->m_Name.size() || Item->m_Actions.size() < sizeof(u32))
            return false;
        if (std::find(Definitions.begin(), Definitions.end(), Item) != Definitions.end())
            return true;
        Definitions.push_back(Item);
        const u32 Offset = Data.size();
        Item->Save(Data);
        Effects.push_back({nullptr, Data.size() - Offset});
        return true;
    };
    if (Parent)
    {
        using Entry = PS::CPGDef::SEffect;
        for (auto Item : Parent->m_Effects)
        {
            if (!Append(Library.FindPED(*Item->m_EffectName)) ||
                (Item->m_Flags.is(Entry::flOnPlayChild) && !Append(Library.FindPED(*Item->m_OnPlayChildName))) ||
                (Item->m_Flags.is(Entry::flOnBirthChild) && !Append(Library.FindPED(*Item->m_OnBirthChildName))) ||
                (Item->m_Flags.is(Entry::flOnDeadChild) && !Append(Library.FindPED(*Item->m_OnDeadChildName))))
                return false;
        }
        Parent->Save(Group);
    }
    else if (!Append(Effect))
        return false;
    // Resolve pointers only after the last growth of the writer.
    u32 Offset = 0;
    for (auto& Record : Effects)
    {
        Record.Data = Data.pointer() + Offset;
        Offset += Record.Size;
    }
    return !Effects.empty();
}

xrSDKParticleSource SParticlePreviewData::Source(xrSDKParticlePick Pick)
{
    return {{Group.pointer(), Group.size()}, Effects.data(), u32(Effects.size()), Pick};
}

bool CParticleLibraryDocument::LoadProject()
{
    FS_FileSet Files;
    if (FS.path_exist("$game_particles$") && FS.file_list(Files, "$game_particles$", FS_ListFiles, "*.pe,*.pg"))
    {
        if (!Library.Load2())
            return false;
        CaptureHistory(true);
        return true;
    }
    string_path Path;
    return FS.exist(Path, "$sdk_library$", "particles.xr") && Load(Path);
}

bool CParticleLibraryDocument::Load(LPCSTR Path)
{
    if (!Path || !*Path || !Library.Load(Path))
        return false;
    CaptureHistory(true);
    return true;
}

bool CParticleLibraryDocument::Save(LPCSTR Path)
{
    CaptureHistory(false);
    if (!Path || !*Path || !Library.Save(Path))
        return false;
    History.MarkSaved();
    return true;
}

bool CParticleLibraryDocument::CompileEffect(LPCSTR Name, CParticleActions& Actions)
{
    auto Effect = Library.FindPED(Name);
    if (!Effect)
        return false;
    CaptureHistory(false);
    Actions.Compile(*Effect);
    Modified();
    return true;
}

void CParticleLibraryDocument::CaptureHistory(bool Reset)
{
    if (!Reset && !History.Pending)
        return;
    CMemoryWriter Data;
    Library.WriteLibrary(Data);
    if (Reset)
        History.Clear();
    History.Push(Data, UndoLimit);
    if (Reset)
        History.MarkSaved();
}

bool CParticleLibraryDocument::StepHistory(bool Forward)
{
    CaptureHistory(false);
    return History.Step(Forward, [this](IReader& Stream)
    {
        return Library.ReadLibrary(Stream);
    });
}
