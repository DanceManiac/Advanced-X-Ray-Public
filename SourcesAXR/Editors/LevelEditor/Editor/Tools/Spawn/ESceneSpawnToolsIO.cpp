// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Spawn/ESceneSpawnToolsIO.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Spawn/SpawnPoint.h"
#include "../../Tools/Spawn/ESceneSpawnTools.h"
#include "../../Tools/Spawn/ESceneSpawnControls.h"
#include "../../../UI/Tools/UISpawnTool.h"
#include "../../Entry/Shape/EShape.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../xrECore/Editor/EditObject.h"

// chunks
static const u16 SPAWN_TOOLS_VERSION = 0x0000;

enum
{
    CHUNK_VERSION = 0x1001ul,
    CHUNK_FLAGS   = 0x1002ul,
};

bool ESceneSpawnTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != SPAWN_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    inherited::LoadLTX(ini);

    m_Flags.assign(ini.r_u32("main", "flags"));

    return true;
}

void ESceneSpawnTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);

    ini.w_u32("main", "version", SPAWN_TOOLS_VERSION);

    ini.w_u32("main", "flags", m_Flags.get());
}

bool ESceneSpawnTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(CHUNK_VERSION, &version))
        if (version != SPAWN_TOOLS_VERSION)
        {
            Msg("%s tools: Unsupported version.", ClassDesc());
            return false;
        }

    if (!inherited::LoadStream(F))
        return false;

    if (F.find_chunk(CHUNK_FLAGS))
        m_Flags.assign(F.r_u32());

    return true;
}

void ESceneSpawnTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.w_chunk(CHUNK_VERSION, (u16*)&SPAWN_TOOLS_VERSION, sizeof(SPAWN_TOOLS_VERSION));

    F.open_chunk(CHUNK_FLAGS);
    F.w_u32(m_Flags.get());
    F.close_chunk();
}

bool ESceneSpawnTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(CHUNK_VERSION, &version))
        return false;
    if (version != SPAWN_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void ESceneSpawnTool::SaveSelection(IWriter& F)
{
    F.w_chunk(CHUNK_VERSION, (u16*)&SPAWN_TOOLS_VERSION, sizeof(SPAWN_TOOLS_VERSION));

    inherited::SaveSelection(F);
}
