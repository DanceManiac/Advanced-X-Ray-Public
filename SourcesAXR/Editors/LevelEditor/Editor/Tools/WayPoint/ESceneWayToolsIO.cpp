// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/WayPoint/ESceneWayToolsIO.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/WayPoint/WayPoint.h"
#include "../../Tools/WayPoint/ESceneWayTools.h"
#include "../../Tools/WayPoint/ESceneWayControls.h"
#include "../../../UI/Tools/UIWayTool.h"

// chunks
static const u16 WAY_TOOLS_VERSION = 0x0000;

enum
{
    CHUNK_VERSION = 0x1001ul,
};

bool ESceneWayTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != WAY_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    inherited::LoadLTX(ini);
    return true;
}

void ESceneWayTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);

    ini.w_u32("main", "version", WAY_TOOLS_VERSION);
}

bool ESceneWayTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(CHUNK_VERSION, &version))
        if (version != WAY_TOOLS_VERSION)
        {
            Msg("%s tools: Unsupported version.", ClassDesc());
            return false;
        }

    if (!inherited::LoadStream(F))
        return false;

    return true;
}

void ESceneWayTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.w_chunk(CHUNK_VERSION, (u16*)&WAY_TOOLS_VERSION, sizeof(WAY_TOOLS_VERSION));
}

bool ESceneWayTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(CHUNK_VERSION, &version))
        return false;
    if (version != WAY_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void ESceneWayTool::SaveSelection(IWriter& F)
{
    F.w_chunk(CHUNK_VERSION, (u16*)&WAY_TOOLS_VERSION, sizeof(WAY_TOOLS_VERSION));

    inherited::SaveSelection(F);
}
