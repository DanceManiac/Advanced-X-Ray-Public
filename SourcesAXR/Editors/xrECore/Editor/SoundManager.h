// Roman-n/HybridXRay e9e52c53, xrECore/Editor/SoundManager.h
#pragma once
#include "EThumbnail.h"

class CSoundManager
{
public:
    static bool MakeGameSound(ESoundThumbnail* THM, LPCSTR Source, LPCSTR Target);
    static bool SynchronizeSounds(const FS_FileSet* Sources = nullptr);
    static void GetSounds(FS_FileSet& Files);
};
