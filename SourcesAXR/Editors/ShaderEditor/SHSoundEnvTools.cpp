// HybridXRay e9e52c53 SHSoundEnvTools, backed by AXR's own EFX codec.
#include "../../xrSound/stdafx.h"
#include "../../xrSound/SoundRender.h"
#include "SHSoundEnvTools.h"
#include <openal/efx-presets.h>

bool CSHSoundEnvTools::ApplyPreset(CSoundRender_Environment& Target, u32 Index)
{
    // The library serializes the original environment IDs, in this order.
    static const EFXEAXREVERBPROPERTIES Presets[] = {
        EFX_REVERB_PRESET_GENERIC,
        EFX_REVERB_PRESET_PADDEDCELL,
        EFX_REVERB_PRESET_ROOM,
        EFX_REVERB_PRESET_BATHROOM,
        EFX_REVERB_PRESET_LIVINGROOM,
        EFX_REVERB_PRESET_STONEROOM,
        EFX_REVERB_PRESET_AUDITORIUM,
        EFX_REVERB_PRESET_CONCERTHALL,
        EFX_REVERB_PRESET_CAVE,
        EFX_REVERB_PRESET_ARENA,
        EFX_REVERB_PRESET_HANGAR,
        EFX_REVERB_PRESET_CARPETEDHALLWAY,
        EFX_REVERB_PRESET_HALLWAY,
        EFX_REVERB_PRESET_STONECORRIDOR,
        EFX_REVERB_PRESET_ALLEY,
        EFX_REVERB_PRESET_FOREST,
        EFX_REVERB_PRESET_CITY,
        EFX_REVERB_PRESET_MOUNTAINS,
        EFX_REVERB_PRESET_QUARRY,
        EFX_REVERB_PRESET_PLAIN,
        EFX_REVERB_PRESET_PARKINGLOT,
        EFX_REVERB_PRESET_SEWERPIPE,
        EFX_REVERB_PRESET_UNDERWATER,
        EFX_REVERB_PRESET_DRUGGED,
        EFX_REVERB_PRESET_DIZZY,
        EFX_REVERB_PRESET_PSYCHOTIC
    };
    if (Index >= sizeof(Presets) / sizeof(Presets[0]))
        return false;
    const auto& Source = Presets[Index];
    Target.Environment = Index;
    Target.Room = Source.flGain;
    Target.RoomHF = Source.flGainHF;
    Target.RoomRolloffFactor = Source.flRoomRolloffFactor;
    Target.DecayTime = Source.flDecayTime;
    Target.DecayHFRatio = Source.flDecayHFRatio;
    Target.Reflections = Source.flReflectionsGain;
    Target.ReflectionsDelay = Source.flReflectionsDelay;
    Target.Reverb = Source.flLateReverbGain;
    Target.ReverbDelay = Source.flLateReverbDelay;
    // Invert the AXR listener conversion for the non-saturated part of the range.
    Target.EnvironmentSize = powf(16.f * Source.flDensity, 1.f / 3.f);
    Target.EnvironmentDiffusion = Source.flDiffusion;
    Target.AirAbsorptionHF = Source.flAirAbsorptionGainHF;
    Target.clamp();
    return true;
}

void CSHSoundEnvTools::ResizeEnvironment(CSoundRender_Environment& Target, const CSoundRender_Environment& Original)
{
    const float Ratio = Target.EnvironmentSize / _max(1.f, Original.EnvironmentSize);
    if (Ratio <= 0.f)
        return;
    Target.DecayTime = Original.DecayTime * Ratio;
    Target.Reflections = Original.Reflections / Ratio;
    Target.ReflectionsDelay = Original.ReflectionsDelay * Ratio;
    Target.Reverb = Original.Reverb / (Ratio * Ratio * Ratio);
    Target.ReverbDelay = Original.ReverbDelay * Ratio;
    Target.clamp();
}


bool CheckSoundEnvironmentNames(const xr_vector<shared_str>& Names)
{
    // Validate against the runtime library read by CSoundRender_Core::env_load.
    string_path Path;
    CSHSoundEnvTools Library(1);
    if (!FS.exist(Path, "$game_data$", SNDENV_FILENAME) || !Library.Load(Path))
        return false;
    for (const auto& Name : Names)
        if (!Name.size() || Name.size() >= 256 || std::none_of(Library.Items().begin(), Library.Items().end(),
            [&](const auto* Environment) { return !stricmp(*Environment->name, *Name); }))
            return false;
    return true;
}

void GetSoundEnvironmentNames(xr_vector<shared_str>& Names)
{
    CSHSoundEnvTools Tool(1);
    string_path Path;
    if (FS.exist(Path, "$sdk_library$", "senvironment.xr") && Tool.Load(Path))
        for (const auto& Env : Tool.Items())
            Names.push_back(Env->name);
}

void CSHSoundEnvTools::WriteHistory(CMemoryWriter& Data)
{
    u32 Index = 0;
    for (auto Environment : Items())
    {
        Data.open_chunk(Index++);
        Environment->save(&Data);
        Data.close_chunk();
    }
}

static bool ValidEnvironment(IReader& Chunk)
{
    if (Chunk.length() < sizeof(u32))
        return false;
    const u32 Version = Chunk.r_u32();
    if (Version < 3 || Version > sdef_env_version)
        return false;
    const auto Start = static_cast<const u8*>(Chunk.pointer());
    const auto End = static_cast<const u8*>(memchr(Start, 0, Chunk.elapsed()));
    if (!End || End == Start)
        return false;
    const auto Size = size_t(End - Start) + 1;
    const bool Valid = Size <= 128 && Chunk.elapsed() == Size + 12 * sizeof(float) + (Version >= 4 ? sizeof(u32) : 0);
    Chunk.seek(0);
    return Valid;
}

bool CSHSoundEnvTools::ReadHistory(IReader& Data)
{
    SoundEnvironment_LIB Incoming;
    u32 Index = 0;
    while (auto Chunk = Data.open_chunk(Index++))
    {
        auto Environment = Incoming.Append();
        const bool Loaded = ValidEnvironment(*Chunk) && Environment->load(Chunk);
        Chunk->close();
        if (!Loaded)
        {
            Incoming.Unload();
            return false;
        }
    }
    if (Incoming.Library().empty())
        return false;
    m_Library.Unload();
    m_Library.Library().swap(Incoming.Library());
    return true;
}

bool CSHSoundEnvTools::AppendItem(LPCSTR Name, LPCSTR ParentName)
{
    if (!ValidName(Name) || ItemExists(Name))
        return false;
    auto Parent = ParentName ? m_Library.Get(ParentName) : nullptr;
    if (ParentName && !Parent)
        return false;
    auto Item = m_Library.Append(Parent);
    if (!Parent)
        Item->set_default();
    Item->name = Name;
    m_LastSelection = Name;
    Modified();
    return true;
}

bool CSHSoundEnvTools::OnRenameItem(LPCSTR OldName, LPCSTR NewName)
{
    if (!ValidName(OldName) || !ValidName(NewName))
        return false;
    auto Item = m_Library.Get(OldName);
    auto Existing = m_Library.Get(NewName);
    if (!Item || (Existing && Existing != Item))
        return false;
    m_LastSelection = NewName;
    Item->name = m_LastSelection.c_str();
    Modified();
    return true;
}

bool CSHSoundEnvTools::OnRemoveItem(LPCSTR Name)
{
    if (!ValidName(Name) || !ItemExists(Name) || Items().size() <= 1)
        return false;
    m_Library.Remove(Name);
    if (!Current())
        m_LastSelection = FirstItem();
    Modified();
    return true;
}
