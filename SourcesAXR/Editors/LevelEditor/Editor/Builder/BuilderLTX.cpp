// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../Tools/Base/ESceneCustomOTools.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "Builder.h"
#include "../Entry/Shape/EShape.h"
#include "../Entry/Sector/sector.h"

BOOL SceneBuilder::BuildLTX()
{
    bool bResult  = true;
    int  objcount = LUI->Scene.ObjCount();
    if (objcount <= 0)
        return true;

    xr_string ltx_filename = MakeLevelPath("level.ltx");


    // -- defaults --
    IWriter* F = FS.w_open(ltx_filename.c_str());

    if (F)
    {
        string256 buff;
        F->w_string("[map_usage]");
        xr_sprintf(buff, "ver=%s", LUI->Scene.m_LevelOp.m_map_version.c_str());
        F->w_string(buff);
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDDeathmatch))
            F->w_string("deathmatch");
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDTeamDeathmatch))
            F->w_string("teamdeathmatch");
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDArtefactHunt))
            F->w_string("artefacthunt");
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDCaptureTheArtefact))
            F->w_string("capturetheartefact");
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDDominationZone))
            F->w_string("dominationzone");
        if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDTeamDominationZone))
            F->w_string("teamdominationzone");

        //----
        F->w_string(";");

        Fbox bb;
        Fbox bg;
        LUI->Scene.GetBox(bb, OBJCLASS_SCENEOBJECT);
        bool r1 = LUI->Scene.GetBox(bg, OBJCLASS_GROUP);
        if (r1)
            bb.merge(bg);

        ObjectList& shapes = LUI->Scene.ListObj(OBJCLASS_SHAPE);
        for (ObjectIt sit = shapes.begin(); sit != shapes.end(); ++sit)
        {
            CEditShape* E = dynamic_cast<CEditShape*>(*sit);
            R_ASSERT(E);
            if (E->m_shape_type == eShapeLevelBound)
            {
                E->GetBox(bb);
                break;
            }
        }

        F->w_string("[level_map]");
        xr_sprintf(buff, "bound_rect = %f,%f,%f,%f", bb.min.x, bb.min.z, bb.max.x, bb.max.z);
        F->w_string(buff);
        xr_sprintf(buff, "texture = map\\map_%s", LUI->Scene.m_LevelOp.m_FNLevelPath.c_str());
        F->w_string(buff);

        F->w_string(";");
        if (LUI->Scene.m_LevelOp.m_BOPText.size())
            F->w_stringZ(LUI->Scene.m_LevelOp.m_BOPText);

        //----
        ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_SECTOR).begin();
        ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_SECTOR).end();

        F->w_string(";");
        F->w_string("[sub_level_map]");
        for (; _F != _E; ++_F)
        {
            CSector* _S = (CSector*)(*_F);
            xr_sprintf(buff, "%d = %d", _S->m_sector_num, _S->m_map_idx);
            F->w_string(buff);
        }

        FS.w_close(F);
    }
    else
    {
        bResult = false;
    }

    return bResult;
}
