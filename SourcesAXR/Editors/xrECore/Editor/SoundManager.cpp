// Roman-n/HybridXRay e9e52c53, xrECore/Editor/SoundManager.cpp
#include "ui_main.h"
#include "SoundManager.h"
#include "../../../xrSound/Sound.h"

bool ogg_enc(IReader& Wave, IWriter& Output, float Quality, CMemoryWriter& Comment);

void CSoundManager::GetSounds(FS_FileSet& Files)
{
    FS.file_list(Files, "$sounds$", FS_ListFiles | FS_ClampExt, "*.wav");
    // Shipped libraries can contain compiled sounds without the author's WAV.
    FS_FileSet Compiled;
    FS.file_list(Compiled, "$sdk_sounds$", FS_ListFiles | FS_ClampExt, "*.ogg");
    Files.insert(Compiled.begin(), Compiled.end());
}

bool CSoundManager::MakeGameSound(ESoundThumbnail* THM, LPCSTR src_name, LPCSTR game_name)
{

    CMemoryWriter F;
    F.w_u32(OGG_COMMENT_VERSION);
    F.w_float(THM->m_fMinDist);
    F.w_float(THM->m_fMaxDist);
    F.w_float(THM->m_fBaseVolume);
    F.w_u32(THM->m_uGameType);
    F.w_float(THM->m_fMaxAIDist);

    IReader* Wave = FS.r_open(src_name);
    if (!Wave)
        return false;
    CMemoryWriter Data;
    const bool Encoded = ogg_enc(*Wave, Data, THM->m_fQuality, F);
    FS.r_close(Wave);
    if (!Encoded || !Data.save_to(game_name))
    {
        ELog.Msg(mtError, "! Can't make game sound '%s'.", game_name);
        return false;
    }
    return true;
}

bool CSoundManager::SynchronizeSounds(const FS_FileSet* Sources)
{
    FS_FileSet Files;
    if (!Sources)
    {
        FS.file_list(Files, "$sounds$", FS_ListFiles | FS_ClampExt, "*.wav");
        Sources = &Files;
    }
    if (Sources->empty())
        return true;

    bool Success = true;
    SPBItem* Progress = UI->ProgressStart(Sources->size(), "Synchronize sounds...");
    for (const auto& File : *Sources)
    {
        if (UI->NeedAbort())
        {
            Success = false;
            break;
        }
        Progress->Inc(File.name.c_str());
        string_path Source, Target, Params;
        FS.update_path(Source, "$sounds$", (File.name + ".wav").c_str());
        FS.update_path(Params, "$sounds$", (File.name + ".thm").c_str());
        FS.update_path(Target, "$sdk_sounds$", (File.name + ".ogg").c_str());
        if (!FS.exist(Source))
        {
            Success = false;
            continue;
        }
        ESoundThumbnail Sound(File.name.c_str(), false);
        const u32 SourceTime = FS.get_file_age(Source);
        if (!FS.exist(Params))
            Sound.Save(SourceTime);
        else if (!Sound.Load())
        {
            Success = false;
            continue;
        }
        if (!FS.exist(Params))
        {
            Success = false;
            continue;
        }
        const u32 Age = _max(SourceTime, FS.get_file_age(Params));
        if (!Files.empty() && FS.exist(Target) && FS.get_file_age(Target) == Age)
            continue;
        if (MakeGameSound(&Sound, Source, Target))
            FS.set_file_age(Target, Age);
        else
            Success = false;
    }
    UI->ProgressEnd(Progress);
    return Success;
}
