// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Sound/ESceneSoundEnvToolsIO.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Sound/ESound_Source.h"
#include "../../Entry/Sound/ESound_Environment.h"
#include "../../Tools/Sound/ESceneSoundSrcTools.h"
#include "../../Tools/Sound/ESceneSoundEnvTools.h"

// chunks
static const u16 SOUND_ENV_TOOLS_VERSION = 0x0000;

enum
{
    CHUNK_VERSION = 0x1001ul,
};

bool ESceneSoundEnvTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != SOUND_ENV_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    inherited::LoadLTX(ini);

    return true;
}
void ESceneSoundEnvTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);
    ini.w_u32("main", "version", SOUND_ENV_TOOLS_VERSION);
}

bool ESceneSoundEnvTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(CHUNK_VERSION, &version))
        if (version != SOUND_ENV_TOOLS_VERSION)
        {
            Msg("%s tools: Unsupported version.", ClassDesc());
            return false;
        }

    if (!inherited::LoadStream(F))
        return false;

    return true;
}

void ESceneSoundEnvTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.w_chunk(CHUNK_VERSION, (u16*)&SOUND_ENV_TOOLS_VERSION, sizeof(SOUND_ENV_TOOLS_VERSION));
}

bool ESceneSoundEnvTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(CHUNK_VERSION, &version))
        return false;
    if (version != SOUND_ENV_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void ESceneSoundEnvTool::SaveSelection(IWriter& F)
{
    F.w_chunk(CHUNK_VERSION, (u16*)&SOUND_ENV_TOOLS_VERSION, sizeof(SOUND_ENV_TOOLS_VERSION));

    inherited::SaveSelection(F);
}
