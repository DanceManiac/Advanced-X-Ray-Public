// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Particles/EScenePSToolsIO.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Particles/EParticlesObject.h"
#include "../../Tools/Particles/EScenePSTools.h"
#include "../../Tools/Particles/EScenePSControls.h"
#include "../../../UI/Tools/UIParticlesTool.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"

// chunks
static const u16 PS_TOOLS_VERSION = 0x0000;

enum
{
    CHUNK_VERSION = 0x1001ul,
};

bool EScenePSTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != PS_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    inherited::LoadLTX(ini);
    return true;
}
void EScenePSTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);
    ini.w_u32("main", "version", PS_TOOLS_VERSION);
}

bool EScenePSTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(CHUNK_VERSION, &version))
        if (version != PS_TOOLS_VERSION)
        {
            Msg("%s tools: Unsupported version.", ClassDesc());
            return false;
        }

    if (!inherited::LoadStream(F))
        return false;

    return true;
}

void EScenePSTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.w_chunk(CHUNK_VERSION, (u16*)&PS_TOOLS_VERSION, sizeof(PS_TOOLS_VERSION));
}

bool EScenePSTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(CHUNK_VERSION, &version))
        return false;
    if (version != PS_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void EScenePSTool::SaveSelection(IWriter& F)
{
    F.w_chunk(CHUNK_VERSION, (u16*)&PS_TOOLS_VERSION, sizeof(PS_TOOLS_VERSION));

    inherited::SaveSelection(F);
}
