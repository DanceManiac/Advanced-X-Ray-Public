// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../Tools/Base/ESceneCustomOTools.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "Builder.h"
#include "../../../../xrEngine/xrHemisphere.h"

static void simple_hemi_callback(float x, float y, float z, float E, LPVOID P)
{
    SceneBuilder::BLVec*      dst = (SceneBuilder::BLVec*)P;
    SceneBuilder::SBuildLight T;
    T.energy = E;
    T.light.direction.set(x, y, z);
    dst->push_back(T);
}

#define CHECK_BREAK      \
    if (UI->NeedAbort()) \
        break;
#define VERIFY_COMPILE(x, c1, c2)                   \
    CHECK_BREAK                                     \
    if (!x)                                         \
    {                                               \
        error_text = xr_string("ERROR: ") + c1 + " " + c2; \
        break;                                      \
    }

BOOL SceneBuilder::Compile(bool b_selected_only, bool show_message)
{
    UI->ResetBreak();
    if (m_save_as_object)
    {
        EvictResource();
        const BOOL Result = GetBounding() && CompileStatic(b_selected_only);
        Clear();
        EvictResource();
        return Result;
    }

    xr_string error_text = "";
    UI->ResetBreak();
    if (UI->ContainEState(esBuildLevel))
        return false;
    ELog.Msg(mtInformation, "# Building started...");

    UI->BeginEState(esBuildLevel);
    try
    {
        do
        {
            // check debug
            bool bTestPortal = LUI->Scene.ListObj(OBJCLASS_SECTOR).size() || LUI->Scene.ListObj(OBJCLASS_PORTAL).size();
            // validate scene
            VERIFY_COMPILE(LUI->Scene.Validate(false, bTestPortal, true, true, true, true), "Validation failed.", "Invalid scene.");
            // fill simple hemi
            simple_hemi.clear();
            xrHemisphereBuild(1, 2.f, simple_hemi_callback, &simple_hemi);
            // build
            VERIFY_COMPILE(PreparePath(), "Failed to prepare level path", "");
            VERIFY_COMPILE(EvictResource(), "Failed to evict resource", "");
            VERIFY_COMPILE(GetBounding(), "Failed to acquire level bounding volume", "");
            VERIFY_COMPILE(RenumerateSectors(), "Failed to renumerate sectors", "");
            VERIFY_COMPILE(CompileStatic(false), "Failed static remote build", "");
            VERIFY_COMPILE(EvictResource(), "Failed to evict resource", "");
            VERIFY_COMPILE(BuildLTX(), "Failed to build level description", "");
            VERIFY_COMPILE(BuildGame(), "Failed to build game", "");
            VERIFY_COMPILE(BuildSceneStat(), "Failed to build scene statistic", "");
            BuildHOMModel();
            BuildSOMModel();
            // build tools
            auto _I = LUI->Scene.FirstTool();
            auto _E = LUI->Scene.LastTool();
            for (; _I != _E; ++_I)
            {
                if (_I->first != OBJCLASS_DUMMY)
                {
                    if (_I->second->Valid())
                    {
                        VERIFY_COMPILE(_I->second->Export(m_LevelPath), _I->second->ClassDesc(), "export failed.");
                        ELog.Msg(mtInformation, "+ Process %s - done.", _I->second->ClassDesc());
                    }
                    else
                    {
                        ELog.Msg(mtInformation, "~ Skipped empty layer: %s", _I->second->ClassDesc());
                    }
                }
            }
            Clear();
        }
        while (0);

        if (!error_text.empty())
            ELog.DlgMsg(mtError, error_text.c_str());
        else if (UI->NeedAbort())
            ELog.DlgMsg(mtInformation, "& Building terminated.");
        else if (show_message)
            ELog.DlgMsg(mtInformation, "+ Building OK.");
    }
    catch (...)
    {
        ELog.DlgMsg(mtError, "! Error has occured in builder routine. Editor aborted.");
        UI->EndEState();
        return false;
    }
    UI->EndEState();

    return error_text.empty() && !UI->NeedAbort();
}

BOOL SceneBuilder::MakeGame(bool ShowMessage)
{
    xr_string error_text = "";
    UI->ResetBreak();
    if (UI->ContainEState(esBuildLevel))
        return false;
    ELog.Msg(mtInformation, "# Making started...");

    UI->BeginEState(esBuildLevel);
    try
    {
        do
        {
            // clear error
            Tools->ClearDebugDraw();
            // validate scene
            VERIFY_COMPILE(LUI->Scene.Validate(false, false, false, false, false, false), "Validation failed.", "Invalid scene.");
            // build
            VERIFY_COMPILE(PreparePath(), "Failed to prepare level path.", "");
            VERIFY_COMPILE(GetBounding(), "Failed to acquire level bounding volume.", "");
            VERIFY_COMPILE(RenumerateSectors(), "Failed to renumerate sectors", "");
            VERIFY_COMPILE(BuildLTX(), "Failed to build level description.", "");
            VERIFY_COMPILE(BuildGame(), "Failed to build game.", "");
        }
        while (0);

        if (!error_text.empty())
            ELog.DlgMsg(mtError, error_text.c_str());
        else if (UI->NeedAbort())
            ELog.DlgMsg(mtInformation, "& Making terminated.");
        else if (ShowMessage)
            ELog.DlgMsg(mtInformation, "+ Making finished.");
    }
    catch (...)
    {
        ELog.DlgMsg(mtError, "! Error has occured in builder routine. Editor aborted.");
        UI->EndEState();
        return FALSE;
    }
    UI->EndEState();

    return error_text.empty() && !UI->NeedAbort();
}

BOOL SceneBuilder::MakeAIMap()
{
    xr_string error_text;
    UI->ResetBreak();
    do
    {
        VERIFY_COMPILE(PreparePath(), "Failed to prepare level path.", "");
        VERIFY_COMPILE(BuildAIMap(), "Failed to build AI-Map.", "");
    }
    while (0);
    if (!error_text.empty())
        ELog.DlgMsg(mtError, error_text.c_str());
    else if (UI->NeedAbort())
        ELog.DlgMsg(mtInformation, "& Building terminated.");
    else
        ELog.DlgMsg(mtInformation, "+ AI-Map succesfully exported.");

    return error_text.empty() && !UI->NeedAbort();
}

BOOL SceneBuilder::MakeDetails()
{
    xr_string error_text;
    UI->ResetBreak();
    do
    {
        VERIFY_COMPILE(PreparePath(), "Failed to prepare level path.", "");
        // save details
        VERIFY_COMPILE(LUI->Scene.GetTool(OBJCLASS_DO)->Export(m_LevelPath), "Export failed.", "");
    }
    while (0);
    if (!error_text.empty())
        ELog.DlgMsg(mtError, error_text.c_str());
    else if (UI->NeedAbort())
        ELog.DlgMsg(mtInformation, "& Building terminated.");
    else
        ELog.DlgMsg(mtInformation, "+ Details succesfully exported.");

    return error_text.empty() && !UI->NeedAbort();
}

BOOL SceneBuilder::MakeHOM()
{
    xr_string error_text = "";
    UI->ResetBreak();
    if (UI->ContainEState(esBuildLevel))
        return false;
    ELog.Msg(mtInformation, "# Making started...");

    UI->BeginEState(esBuildLevel);
    try
    {
        do
        {
            // build
            VERIFY_COMPILE(PreparePath(), "Failed to prepare level path.", "");
            VERIFY_COMPILE(BuildHOMModel(), "Failed to build HOM model.", "");
        }
        while (0);

        if (!error_text.empty())
            ELog.DlgMsg(mtError, error_text.c_str());
        else if (UI->NeedAbort())
            ELog.DlgMsg(mtInformation, "& Building terminated...");
        else
            ELog.DlgMsg(mtInformation, "+ Building OK...");
    }
    catch (...)
    {
        ELog.DlgMsg(mtError, "! Error has occured in builder routine. Editor aborted.");
        UI->EndEState();
        return FALSE;
    }
    UI->EndEState();

    return error_text.empty() && !UI->NeedAbort();
}

BOOL SceneBuilder::MakeSOM()
{
    xr_string error_text = "";
    UI->ResetBreak();
    if (UI->ContainEState(esBuildLevel))
        return false;
    ELog.Msg(mtInformation, "# Making started...");

    UI->BeginEState(esBuildLevel);
    try
    {
        do
        {
            // build
            VERIFY_COMPILE(PreparePath(), "Failed to prepare level path.", "");
            VERIFY_COMPILE(BuildSOMModel(), "Failed to build SOM model.", "");
        }
        while (0);

        if (!error_text.empty())
            ELog.DlgMsg(mtError, error_text.c_str());
        else if (UI->NeedAbort())
            ELog.DlgMsg(mtInformation, "& Building terminated...");
        else
            ELog.DlgMsg(mtInformation, "+ Building OK...");
    }
    catch (...)
    {
        ELog.DlgMsg(mtError, "! Error has occured in builder routine. Editor aborted.");
        UI->EndEState();
        return FALSE;
    }
    UI->EndEState();

    return error_text.empty() && !UI->NeedAbort();
}


void SceneBuilder::OnRender()
{
    if (object_for_render)
    {
        LTools->RenderRespawn(*object_for_render, Fidentity);
    }
}
