// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Portal/EScenePortalToolsIO.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Entry/Sector/sector.h"
#include "../../Entry/Portal/portal.h"
#include "../../Tools/Sector/ESceneSectorTools.h"
#include "../../Tools/Portal/EScenePortalTools.h"
#include "../../Tools/Sector/ESceneSectorControls.h"
#include "../../Tools/Portal/EScenePortalControls.h"
#include "../../Utils/portalutils.h"
#include "../../../UI/Tools/UISectorTool.h"
#include "../../../UI/Tools/UIPortalTool.h"
#include "../../../../FreeMagic/MgcConvexHull2D.h"
#include "../../../../FreeMagic/MgcAppr3DPlaneFit.h"
#include "../../../../ShaderEditor/SHCompilerTools.h"

// chunks
static const u16 PORTAL_TOOLS_VERSION = 0x0000;

enum
{
    CHUNK_VERSION = 0x1001ul,
    CHUNK_FLAGS   = 0x1002ul,
};

bool EScenePortalTool::LoadLTX(CInifile& ini)
{
    u32 version = ini.r_u32("main", "version");
    if (version != PORTAL_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    inherited::LoadLTX(ini);

    m_Flags.assign(ini.r_u32("main", "flags"));

    return true;
}
void EScenePortalTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);
    ini.w_u32("main", "version", PORTAL_TOOLS_VERSION);
    ini.w_u32("main", "flags", m_Flags.get());
}

bool EScenePortalTool::LoadStream(IReader& F)
{
    u16 version = 0;
    if (F.r_chunk(CHUNK_VERSION, &version))
        if (version != PORTAL_TOOLS_VERSION)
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

void EScenePortalTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);

    F.w_chunk(CHUNK_VERSION, (u16*)&PORTAL_TOOLS_VERSION, sizeof(PORTAL_TOOLS_VERSION));

    F.open_chunk(CHUNK_FLAGS);
    F.w_u32(m_Flags.get());
    F.close_chunk();
}

bool EScenePortalTool::LoadSelection(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(CHUNK_VERSION, &version))
        return false;
    if (version != PORTAL_TOOLS_VERSION)
    {
        Msg("%s tools: Unsupported version.", ClassDesc());
        return false;
    }

    return inherited::LoadSelection(F);
}

void EScenePortalTool::SaveSelection(IWriter& F)
{
    F.w_chunk(CHUNK_VERSION, (u16*)&PORTAL_TOOLS_VERSION, sizeof(PORTAL_TOOLS_VERSION));

    inherited::SaveSelection(F);
}
