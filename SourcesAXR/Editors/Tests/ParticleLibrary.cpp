#include "../ParticleEditor/ParticleLibraryDocument.h"
#include "../ParticleEditor/ParticleActions.h"

static bool ParticleCheckFailed(int Line)
{
    printf("Particle library check failed at line %d\n", Line);
    return false;
}

static bool SameBytes(CMemoryWriter& Left, CMemoryWriter& Right)
{
    return Left.size() == Right.size() &&
        (!Left.size() || memcmp(Left.pointer(), Right.pointer(), Left.size()) == 0);
}

static bool CheckActions(CPSLibrary& Library)
{
    u32 Count = 0;
    u32 Enabled = 0;
    auto Manager = PAPI::ParticleManager();
    const int List = Manager->CreateActionList();
    bool Valid = true;
    for (auto It = Library.FirstPED(); It != Library.LastPED(); ++It)
    {
        auto Source = *It;
        CParticleActions Actions;
        if (!Actions.Load(*Source))
        {
            printf("Failed to decode %s\n", Source->Name());
            Valid = false;
            break;
        }
        u32 Active = 0;
        for (auto Item : Actions.Items())
            if (Item->flags.is(EParticleAction::flEnabled))
                ++Active;
        CInifile Text(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
        Source->Save2(Text);
        Actions.Save2(Text);
        CMemoryWriter Bytes;
        Text.save_as(Bytes);
        IReader Reader(Bytes.pointer(), Bytes.size());
        CInifile Parsed(&Reader);
        CParticleActions Reopened;
        PS::CPEDef TextEffect;
        if (!TextEffect.Load2(Parsed) || !Reopened.Load2(Parsed) ||
            Reopened.Items().size() != Actions.Items().size() || TextEffect.m_MaxParticles != Source->m_MaxParticles)
            return ParticleCheckFailed(__LINE__);
        for (size_t Index = 0; Index < Actions.Items().size(); ++Index)
            if (Reopened.Items()[Index]->type != Actions.Items()[Index]->type ||
                !Reopened.Items()[Index]->flags.equal(Actions.Items()[Index]->flags))
                return ParticleCheckFailed(__LINE__);
        PS::CPEDef Result;
        Actions.Compile(Result);
        if (!SameBytes(Source->m_EditorActions, Result.m_EditorActions))
        {
            printf("Changed editor data: %s\n", Source->Name());
            Valid = false;
            break;
        }
        IReader Input(Result.m_Actions.pointer(), Result.m_Actions.size());
        if (Manager->LoadActions(List, Input) != Active || Input.elapsed())
        {
            printf("Invalid compiled actions: %s\n", Source->Name());
            Valid = false;
            break;
        }
        Enabled += Active;
        Count += static_cast<u32>(Actions.Items().size());
    }
    Manager->DestroyActionList(List);
    printf("Particle actions: %u, enabled: %u\n", Count, Enabled);
    return Valid && Count && Enabled;
}

static bool CheckParticlePreview(CPSLibrary& Library)
{
    SParticlePreviewData Preview;
    u32 Entries = 0;
    u32 Missing = 0;
    for (auto It = Library.FirstPGD(); It != Library.LastPGD(); ++It)
    {
        auto Group = *It;
        if (Preview.Build(Library, nullptr, Group, int(Group->m_Effects.size())))
            return false;
        if (!Preview.Build(Library, nullptr, Group, -1))
        {
            printf("Particle preview unresolved: %s, %zu entries\n", *Group->m_Name, Group->m_Effects.size());
            for (auto Item : Group->m_Effects)
            {
                using Entry = PS::CPGDef::SEffect;
                auto Check = [&](const shared_str& Name)
                {
                    if (!Library.FindPED(*Name))
                        printf("Missing particle effect: %s\n", Name.size() ? *Name : "(empty)");
                };
                Check(Item->m_EffectName);
                if (Item->m_Flags.is(Entry::flOnPlayChild))
                    Check(Item->m_OnPlayChildName);
                if (Item->m_Flags.is(Entry::flOnBirthChild))
                    Check(Item->m_OnBirthChildName);
                if (Item->m_Flags.is(Entry::flOnDeadChild))
                    Check(Item->m_OnDeadChildName);
            }
            ++Missing;
            continue;
        }
        auto Source = Preview.Source(nullptr);
        IReader Input(const_cast<void*>(Source.Group.Data), Source.Group.Size);
        PS::CPGDef Result;
        if (!Result.Load(Input) || Result.m_Name != Group->m_Name || Result.m_Effects.size() != Group->m_Effects.size())
            return false;
        for (u32 I = 0; I < Source.Count; ++I)
        {
            auto& Record = Source.Effects[I];
            IReader Stream(const_cast<void*>(Record.Data), Record.Size);
            PS::CPEDef Effect;
            if (!Effect.Load(Stream) || Effect.m_Name != Preview.Definitions[I]->m_Name ||
                !SameBytes(Effect.m_Actions, Preview.Definitions[I]->m_Actions))
                return false;
            ++Entries;
        }
        if (!Preview.Build(Library, nullptr, Group, 0) || Preview.Group.size() || Preview.Effects.size() != 1 ||
            Preview.Definitions.front()->m_Name != Group->m_Effects.front()->m_EffectName)
            return false;
    }
    printf("Particle preview: %u resolved definitions, %u incomplete groups\n", Entries, Missing);
    return Entries != 0;
}

static bool CheckTextFiles(PS::CPEDef* Source, PS::CPGDef* Group)
{
    string_path Folder;
    xr_sprintf(Folder, "%sps_%lu", Core.ApplicationPath, GetCurrentProcessId());
    if (!CreateDirectoryA(Folder, nullptr))
        return false;
    const auto Root = xr_string(Folder) + "\\";
    const LPCSTR Alias = "$particle_test$";
    FS.append_path(Alias, Root.c_str(), "", TRUE);
    CParticleLibraryDocument Out(1), In(1);
    auto PE = Out.Library.AppendPED(Source);
    auto PG = Out.Library.AppendPGD(Group);
    PE->SetName("effect");
    PG->SetName("group");
    PG->m_Effects.front()->m_EffectName = PE->m_Name;
    bool Valid = Out.Library.Save2(Alias) && In.Library.Load2(Alias);
    auto Effect = In.Library.FindPED("effect");
    auto Loaded = In.Library.FindPGD("group");
    if (!Effect || !Loaded || Loaded->m_Effects.empty() || Loaded->m_Effects.front()->m_EffectName != Effect->m_Name ||
        Effect->m_MaxParticles != Source->m_MaxParticles || Effect->m_Actions.size() != Source->m_Actions.size())
        Valid = false;
    if (Valid)
    {
        In.Library.RenamePED(Effect, "renamed");
        Valid = In.Library.Save2(Alias) && In.Library.Load2(Alias) && !In.Library.FindPED("effect") &&
            In.Library.FindPED("renamed") && In.Library.FindPGD("group") &&
            In.Library.FindPGD("group")->m_Effects.front()->m_EffectName == "renamed";
    }
    for (auto Name : {"effect.pe", "renamed.pe", "group.pg"})
        DeleteFileA((Root + Name).c_str());
    Valid = RemoveDirectoryA(Folder) && Valid;
    printf("Particle .pe/.pg export, reopen, rename and reference update: %s\n", Valid ? "PASS" : "FAIL");
    return Valid;
}

bool RenameEditorParticle(LPCSTR Original, LPCSTR Name)
{
    auto& Doc = EditorParticleDocument();
    if (!Name)
        return Doc.StepHistory(false) && !Doc.IsModified();
    auto Effect = Doc.Library.FindPED(Original);
    if (!Effect || Doc.Library.FindPED(Name))
        return false;
    Doc.Library.RenamePED(Effect, Name);
    Doc.Modified();
    return true;
}

bool CheckParticles(bool SOC)
{
    string_path Filename;
    CParticleLibraryDocument Tool(8);
    if (!FS.exist(Filename, "$shader_test$", "particles.xr") || !Tool.Load(Filename))
        return ParticleCheckFailed(__LINE__);
    auto& Library = Tool.Library;
    const auto Effects = Library.LastPED() - Library.FirstPED();
    const auto Groups = Library.LastPGD() - Library.FirstPGD();
    printf("Particles: %td effects, %td groups\n", Effects, Groups);
    if (!Effects || !Groups || !CheckActions(Library) || !CheckParticlePreview(Library))
        return ParticleCheckFailed(__LINE__);

    CMemoryWriter Original;
    Library.WriteLibrary(Original);
    for (auto It = Library.FirstPED(); It != Library.LastPED(); ++It)
        if (!(*It)->m_EditorActions.size() || !(*It)->m_Actions.size() ||
            (SOC && !(*It)->m_LegacyData.size()))
            return ParticleCheckFailed(__LINE__);
    auto Group = *Library.FirstPGD();
    if (Group->m_Effects.empty())
        return ParticleCheckFailed(__LINE__);
    auto Parent = Library.FindPED(*Group->m_Effects.front()->m_EffectName);
    if (!Parent)
        return ParticleCheckFailed(__LINE__);
    auto NewGroup = Library.AppendPGD(Group);
    NewGroup->SetName("sdk_group");
    if (!CheckTextFiles(Parent, Group))
        return ParticleCheckFailed(__LINE__);
    auto NewEffect = Library.AppendPED(Parent);
    if (!NewEffect)
        return ParticleCheckFailed(__LINE__);
    NewEffect->SetName("sdk_effect");
    NewEffect->m_MaxParticles += 2;
    NewGroup->m_Effects.front()->m_EffectName = NewEffect->m_Name;
    Library.RenamePED(NewEffect, "sdk_rename");
    Tool.Modified();

    string_path Output;
    if (!GetTempFileNameA(Core.ApplicationPath, "prt", 0, Output))
        return ParticleCheckFailed(__LINE__);
    CParticleLibraryDocument Other(8);
    const bool Saved = Tool.Save(Output) && Other.Load(Output);
    if (!DeleteFileA(Output) || !Saved || Tool.IsModified())
        return ParticleCheckFailed(__LINE__);

    auto Reopened = Other.Library.FindPED("sdk_rename");
    auto Restored = Other.Library.FindPGD("sdk_group");
    if (!Reopened || !Restored || Restored->m_Effects.empty() ||
        Restored->m_Effects.front()->m_EffectName != Reopened->m_Name ||
        Reopened->m_MaxParticles != Parent->m_MaxParticles + 2 ||
        !SameBytes(Parent->m_Actions, Reopened->m_Actions) ||
        !SameBytes(Parent->m_EditorActions, Reopened->m_EditorActions) ||
        !SameBytes(Parent->m_LegacyData, Reopened->m_LegacyData))
        return ParticleCheckFailed(__LINE__);
    CParticleActions Actions;
    if (!Actions.Load(*NewEffect))
        return ParticleCheckFailed(__LINE__);
    const auto Index = Actions.Items().size();
    auto Gravity = Actions.Append(PAPI::PAGravityID);
    if (!Gravity || !Actions.Append(PAPI::PAMoveID) || !Actions.Remove(Index + 1))
        return ParticleCheckFailed(__LINE__);
    Gravity->_vector("Direction").val.y = -2.5f;
    if ((Index && !Actions.Move(Index, 0)) || !Tool.CompileEffect("sdk_rename", Actions) ||
        !Tool.StepHistory(false) || Tool.IsModified() || !Tool.StepHistory(true))
        return ParticleCheckFailed(__LINE__);
    auto Changed = Library.FindPED("sdk_rename");
    CParticleActions ReadBack;
    if (!Changed || !ReadBack.Load(*Changed) || ReadBack.Items().size() != Index + 1 ||
        ReadBack.Items().front()->type != PAPI::PAGravityID ||
        ReadBack.Items().front()->_vector("Direction").val.y != -2.5f ||
        !Tool.StepHistory(false) || Tool.IsModified())
        return ParticleCheckFailed(__LINE__);
    Library.Remove("sdk_group");
    Library.Remove("sdk_rename");
    Tool.Modified();
    if (!Tool.StepHistory(false) || !Library.FindPGD("sdk_group") || Tool.IsModified() ||
        !Tool.StepHistory(true) || Library.FindPED("sdk_rename") ||
        !Tool.StepHistory(false) || !Tool.StepHistory(false))
        return ParticleCheckFailed(__LINE__);
    CMemoryWriter Final;
    Library.WriteLibrary(Final);
    return SameBytes(Original, Final) || ParticleCheckFailed(__LINE__);
}
