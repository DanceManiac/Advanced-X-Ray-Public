// HybridXRay e9e52c53, CPEDef editor data and Compile, UI_ParticleTools.
#include "ParticleActions.h"
#include "../../Layers/xrAPI/xrGameManager.h"

CParticleActions::~CParticleActions()
{
    Clear();
}

void CParticleActions::Clear()
{
    for (auto Action : Actions)
        xr_delete(Action);
    Actions.clear();
}

EParticleAction* CParticleActions::Append(PAPI::PActionEnum Type)
{
    auto Action = pCreateEActionImpl(Type);
    if (Action)
        Actions.push_back(Action);
    return Action;
}

bool CParticleActions::Remove(size_t Index)
{
    if (Index >= Actions.size())
        return false;
    xr_delete(Actions[Index]);
    Actions.erase(Actions.begin() + Index);
    return true;
}

bool CParticleActions::Move(size_t From, size_t To)
{
    if (From >= Actions.size() || To >= Actions.size() || From == To)
        return false;
    auto Action = Actions[From];
    Actions.erase(Actions.begin() + From);
    Actions.insert(Actions.begin() + To, Action);
    return true;
}

bool CParticleActions::Load(PS::CPEDef& Effect)
{
    auto& Data = Effect.m_EditorActions;
    if (Data.size() < sizeof(u32))
        return false;
    CParticleActions Incoming;
    IReader Stream(Data.pointer(), Data.size());
    const u32 Count = Stream.r_u32();
    const u32 Version = xrGameManager::GetGame() == EGame::SHOC ? 0 : 1;
    for (u32 Index = 0; Index < Count; ++Index)
    {
        if (Stream.elapsed() < 3 * sizeof(u32) + 1)
            return false;
        auto Action = Incoming.Append(PAPI::PActionEnum(Stream.r_u32()));
        if (!Action)
            return false;
        const auto Offset = Stream.tell();
        if (Stream.r_u32() != Version)
            return false;
        const auto Name = static_cast<const u8*>(Stream.pointer());
        const auto End = static_cast<const u8*>(memchr(Name, 0, Stream.elapsed()));
        const size_t Bytes = 4 + Action->floats.size() * 4 + Action->vectors.size() * 12 +
            Action->domains.size() * 40 + Action->bools.size() + Action->ints.size() * 4;
        if (!End || size_t(End - Name) + 1 + Bytes > Stream.elapsed())
            return false;
        Stream.seek(Offset);
        Action->Load(Stream);
    }
    if (Stream.elapsed())
        return false;
    Actions.swap(Incoming.Actions);
    return true;
}

// HybridXRay CPEDef::Load2 / Save2. AXR handles all non-action fields.
bool CParticleActions::Load2(CInifile& Ini)
{
    if (!Ini.line_exist("_effect", "action_count"))
        return false;
    CParticleActions Incoming;
    const u32 Count = Ini.r_u32("_effect", "action_count");
    for (u32 Index = 0; Index < Count; ++Index)
    {
        string64 Section;
        xr_sprintf(Section, "action_%04d", Index);
        if (!Ini.line_exist(Section, "action_type") || !Ini.line_exist(Section, "version") ||
            !Ini.line_exist(Section, "action_name") || !Ini.line_exist(Section, "flags"))
            return false;
        auto Action = Incoming.Append(PAPI::PActionEnum(Ini.r_u32(Section, "action_type")));
        if (!Action)
            return false;
        Action->Load2(Ini, Section);
    }
    Actions.swap(Incoming.Actions);
    return true;
}

void CParticleActions::Save2(CInifile& Ini) const
{
    Ini.w_u32("_effect", "action_count", u32(Actions.size()));
    u32 Index = 0;
    for (auto Action : Actions)
    {
        string64 Section;
        xr_sprintf(Section, "action_%04d", Index++);
        Ini.w_u32(Section, "action_type", Action->type);
        Action->Save2(Ini, Section);
    }
}

void CParticleActions::Compile(PS::CPEDef& Effect)
{
    auto& Data = Effect.m_EditorActions;
    auto& Compiled = Effect.m_Actions;
    Data.clear();
    Data.w_u32(static_cast<u32>(Actions.size()));
    Compiled.clear();
    Compiled.w_u32(0);
    u32 Count = 0;
    for (auto Action : Actions)
    {
        Data.w_u32(Action->type);
        Action->Save(Data);
        if (Action->flags.is(EParticleAction::flEnabled))
        {
            Action->Compile(Compiled);
            ++Count;
        }
    }
    Compiled.seek(0);
    Compiled.w_u32(Count);
    Compiled.seek(Compiled.size());
}
