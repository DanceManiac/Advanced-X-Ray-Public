// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/UI_LevelMain.cpp
#include "UI_LevelMain.h"
#include "Builder/Builder.h"
#include "UI_LevelTools.h"
#include "Tools/Base/ESceneCustomMTools.h"
#include "Tools/Base/ESceneCustomOTools.h"
#include "../Scene/Scene.h"
#include "../Scene/SceneCompilerErrors.h"
#include "../Scene/BinaryScenePart.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

static constexpr u32 CHUNK_TOOLS_GUID = 0x7000;
static constexpr u32 CHUNK_TOOLS_DATA = 0x8000;
#include <fstream>
#include "../Scene/LEPhysics.h"
#include "../UI/ObjectList/UIObjectList.h"
#include "../UI/Tools/UIToolCustom.h"
#include "../UI/UIMainForm.h"
#include "../UI/UIEditLibrary.h"
#include "../UI/UIPropertiesModal.h"
#include "Entry/StaticObject/SceneObject.h"
#include "Entry/Group/GroupObject.h"
#include "../UI/UILeftBarForm.h"
#include "../../xrECore/Editor/EditorPreferences.h"
#include "../../../xrEngine/device.h"
#include "../../../xrCore/FileSystem.h"

bool CLevelTool::Load(LPCSTR Name)
{
    if (!Name || !*Name || Scene.locked())
        return false;
    SDKSourceReport Report;
    const xr_string File(Name);
    EScene Incoming(Scene.GetMaterials());
    if (!Incoming.Load(File.c_str(), Report))
    {
        ELog.Msg(mtError, "! Cannot open level '%s' (%u missing references)", File.c_str(), Report.Missing);
        return false;
    }
    xr_vector<shared_str> PreviousSnaps;
    for (auto Object : Scene.m_ESO_SnapObjects)
        PreviousSnaps.emplace_back(Object->GetName());
    Scene.m_ESO_SnapObjects.clear();
    Scene.SwapDocument(Incoming);
    RestoreSceneObjects();
    if (!InitializeLayers(!Report.IsLtx))
    {
        Scene.SwapDocument(Incoming);
        RestoreSceneObjects();
        for (const auto& Name : PreviousSnaps)
            if (auto Object = Scene.FindObjectByName(*Name, OBJCLASS_SCENEOBJECT))
                Scene.m_ESO_SnapObjects.push_back(Object);
        Scene.UpdateSnapList();
        ELog.Msg(mtError, "! Cannot read the tool layers of '%s'", File.c_str());
        return false;
    }
    Scene.MarkLoaded();
    m_LastFileName = File;
    m_LastSelectionName.clear();
    if (Scene.Document.HasCamera)
        UI->Camera.Set(Scene.Document.HPB, Scene.Document.Position);
    else
        UI->Camera.Reset();
    for (const auto& Snap : Scene.Document.SnapObjects)
        if (auto Object = Scene.FindObjectByName(Snap.c_str(), OBJCLASS_SCENEOBJECT))
            Scene.m_ESO_SnapObjects.push_back(Object);
    Scene.UpdateSnapList();
    return true;
}

void CLevelTool::Reload()
{
    if (!m_LastFileName.empty())
        ExecCommand(COMMAND_LOAD, xr_string(m_LastFileName));
}

void CLevelTool::Clear()
{
    if (Scene.locked())
        return;
    EScene Empty(Scene.GetMaterials());
    Empty.m_LevelOp.Reset();
    Scene.Install(Empty);
    if (InitializeLayers(false))
        Scene.MarkLoaded();
    UI->Camera.Reset();
    m_LastFileName.clear();
    m_LastSelectionName.clear();
}

CCommandVar CommandUpdateCaption(CCommandVar, CCommandVar)
{
    const xr_string Caption = xr_string("AXR SDK | ") + LUI->EditorDesc() + " | " + LUI->GetCaption();
    return BOOL(SetWindowTextA(Device.m_hWnd, Caption.c_str()));
}

CCommandVar CommandLoad(CCommandVar p1, CCommandVar)
{
    if (LUI->Scene.locked())
        return FALSE;
    if (!p1.IsString())
    {
        xr_string Name = LTools->m_LastFileName;
        if (!EFS.GetOpenName("$maps$", Name))
            return FALSE;
        return ExecCommand(COMMAND_LOAD, Name);
    }
    xr_string Name = p1;
    if (Name.empty())
        return FALSE;
    xr_strlwr(&Name[0]); // The AXR file index stores lowercase paths.
    if (!FS.exist(Name.c_str()) || !LUI->Scene.IfModified())
        return FALSE;
    UI->SetStatus("# Level loading...");
    const bool Loaded = LTools->Load(Name.c_str());
    UI->ResetStatus();
    if (!Loaded)
        return FALSE;
    ExecCommand(COMMAND_UPDATE_CAPTION);
    ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
    EPrefs->AppendRecentFile(Name.c_str());
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandSave(CCommandVar p1, CCommandVar p2)
{
    if (LUI->Scene.locked())
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }

    if (p2 == 1)
    {
        xr_string temp_fn = LTools->m_LastFileName.c_str();
        if (EFS.GetSaveName("$maps$", temp_fn))
            return ExecCommand(COMMAND_SAVE, temp_fn, 66);
        else
            return FALSE;
    }

    if (p1.IsInteger())
        return ExecCommand(COMMAND_SAVE, xr_string(LTools->m_LastFileName.c_str()), 0);

    xr_string temp_fn = xr_string(p1);
    if (temp_fn.empty())
        return ExecCommand(COMMAND_SAVE, temp_fn, 1);

    UI->SetStatus("# Level saving...");
    const bool Saved = LTools->Save(temp_fn.c_str());
    UI->ResetStatus();
    if (!Saved)
    {
        ELog.Msg(mtError, "! Can't save map '%s'", temp_fn.c_str());
        return FALSE;
    }
    ExecCommand(COMMAND_UPDATE_CAPTION);
    EPrefs->AppendRecentFile(temp_fn.c_str());
    return TRUE;
}

CCommandVar CommandLoadFirstRecent(CCommandVar p1, CCommandVar p2)
{
    if (EPrefs->FirstRecentFile())
        return ExecCommand(COMMAND_LOAD, xr_string(EPrefs->FirstRecentFile()));
    return FALSE;
}

CCommandVar CommandSaveBackup(CCommandVar p1, CCommandVar p2)
{
    string_path fn;
    strconcat(sizeof(fn), fn, Core.CompName, "_", Core.UserName, "_backup.level");
    FS.update_path(fn, "$maps$", fn);
    return LTools->Save(fn, true);
}

CCommandVar CommandClear(CCommandVar, CCommandVar)
{
    if (!LUI->Scene.IfModified())
        return FALSE;
    LTools->Clear();
    ExecCommand(COMMAND_UPDATE_CAPTION);
    ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT);
    ExecCommand(COMMAND_CHANGE_ACTION, etaSelect, estDefault);
    ExecCommand(COMMAND_UPDATE_PROPERTIES, 1);
    return TRUE;
}


CCommandVar CommandInvertSelectionAll(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.InvertSelection(LTools->CurrentClassID());
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandSelectAll(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.SelectObjects(true, LTools->CurrentClassID());
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandDeselectAll(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.SelectObjects(false, LTools->CurrentClassID());
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandDeleteSelection(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.RemoveSelection(LTools->CurrentClassID());
        LUI->Scene.UndoSave();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandHideUnsel(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.ShowObjects(false, LTools->CurrentClassID(), true, false);
        LUI->Scene.UndoSave();
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandHideSel(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.ShowObjects(bool(p1), LTools->CurrentClassID(), true, true);
        LUI->Scene.UndoSave();
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandHideAll(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.ShowObjects(bool(p1), LTools->CurrentClassID(), false);
        LUI->Scene.UndoSave();
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandValidateScene(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        return LUI->Scene.Validate(true, true, true, true, true, true);
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandBuild(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to build level?"))
            return Builder.Compile(false);
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandMakeAIMap(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to export ai-map?"))
            return Builder.MakeAIMap();
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandMakeGame(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to export game?"))
            return Builder.MakeGame();
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandMakeDetails(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to export details?"))
            return Builder.MakeDetails();
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandMakeHOM(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to export HOM?"))
            return Builder.MakeHOM();
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandMakeSOM(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to export Sound Occlusion Model?"))
            return Builder.MakeSOM();
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandSetSnapObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.SetSnapList();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandAddSelSnapObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.AddSelToSnapList();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandDelSelSnapObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.DelSelFromSnapList();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandClearSnapObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.ClearSnapList(true);
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandSelectSnapObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.SelectSnapList();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CLevelTool::CommandShowTarget(CCommandVar p1, CCommandVar p2)
{
    ESceneToolBase* M = LUI->Scene.GetTool(p1);
    if (!M)
        return FALSE;
    UI->RedrawScene();
    if (p2)
        M->m_EditFlags.set(ESceneToolBase::flVisible, TRUE);
    else
        M->m_EditFlags.set(ESceneToolBase::flVisible, FALSE);

    return TRUE;
}
CCommandVar CommandRefreshSoundEnvGeometry(CCommandVar, CCommandVar)
{
    LTools->SoundManager.RefreshEnvGeometry();
    return TRUE;
}

CCommandVar CommandRefreshSoundEnvs(CCommandVar, CCommandVar)
{
    LTools->SoundManager.RefreshEnvLibrary();
    return TRUE;
}

CCommandVar CommandRefreshSnapObjects(CCommandVar p1, CCommandVar p2)
{
    LUI->Scene.UpdateSnapList();
    UI->RedrawScene();
    return TRUE;
}

// HybridXRay UI_LevelMain.cpp used form placement here. Docking keeps
// the active workspace layout in the ImGui settings file.
CCommandVar CommandRestoreUIBar(CCommandVar, CCommandVar)
{
    UI->ActivateLayout(UI->EditorName());
    return TRUE;
}

CCommandVar CommandSaveUIBar(CCommandVar, CCommandVar)
{
    ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
    return TRUE;
}

CCommandVar CommandUpdateToolBar(CCommandVar p1, CCommandVar p2)
{
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandUndo(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (!LUI->Scene.StepHistory(false))
            ELog.DlgMsg(mtInformation, "Undo buffer empty");
        else
        {
            LTools->Reset();
            LTools->UpdateProperties(FALSE);
            UI->RedrawScene();
            ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
            return TRUE;
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandRedo(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (!LUI->Scene.StepHistory(true))
            ELog.DlgMsg(mtInformation, "Redo buffer empty");
        else
        {
            LTools->Reset();
            LTools->UpdateProperties(FALSE);
            UI->RedrawScene();
            ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
            return TRUE;
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CLevelTool::CommandMultiRenameObjects(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        if (mrYes == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Are you sure to rename selected objects?"))
        {
            int cnt = LUI->Scene.MultiRenameObjects();
            if (cnt)
            {
                ExecCommand(COMMAND_UPDATE_PROPERTIES);
                LUI->Scene.UndoSave();
                return TRUE;
            }
            ELog.DlgMsg(mtInformation, "%d - objects are renamed.", cnt);
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandToggleAiMapVisibility(CCommandVar p1, CCommandVar p2)
{
    extern BOOL ai_map_shown;
    ai_map_shown = !ai_map_shown;
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandClearDebugDraw(CCommandVar p1, CCommandVar p2)
{
    Tools->ClearDebugDraw();
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandOptions(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        ExecCommand(COMMAND_SHOW_PROPERTIES, p1, p2);
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandCut(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        return LUI->Scene.CutSelection(LTools->CurrentClassID()) ? TRUE : FALSE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
    return FALSE;
}

CCommandVar CommandCopy(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        return LUI->Scene.CopySelection(LTools->CurrentClassID()) ? TRUE : FALSE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
    return FALSE;
}

CCommandVar CommandPaste(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        return LUI->Scene.PasteSelection() ? TRUE : FALSE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
    return FALSE;
}

CCommandVar CommandDuplicate(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        return LUI->Scene.DuplicateSelection(LTools->CurrentClassID()) ? TRUE : FALSE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
    return FALSE;
}

CCommandVar CommandLoadSelection(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        xr_string fn = p1.IsString() ? xr_string(p1) : LTools->m_LastSelectionName;
        if (p1.IsString() ? (!fn.empty() && fn.size() < sizeof(string_path)) : EFS.GetOpenName("$maps$", fn))
        {
            LPCSTR maps_path = FS.get_path("$maps$")->m_Path;
            if (fn.c_str() == strstr(fn.c_str(), maps_path))
                LTools->m_LastSelectionName = fn.c_str() + xr_strlen(maps_path);
            UI->SetStatus("Fragment loading...");

            const bool Loaded = LUI->Scene.LoadSelection(fn.c_str());

            UI->ResetStatus();
            if (!Loaded)
                return FALSE;
            ExecCommand(COMMAND_CHANGE_ACTION, etaSelect);
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
            UI->RedrawScene();
            return TRUE;
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandSaveSelection(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        xr_string fn = p1.IsString() ? xr_string(p1) : LTools->m_LastSelectionName;
        if (p1.IsString() ? (!fn.empty() && fn.size() < sizeof(string_path)) : EFS.GetSaveName("$maps$", fn))
        {
            LPCSTR maps_path = FS.get_path("$maps$")->m_Path;
            if (fn.c_str() == strstr(fn.c_str(), maps_path))
                LTools->m_LastSelectionName = fn.c_str() + xr_strlen(maps_path);
            UI->SetStatus("Fragment saving...");
            const bool Saved = LUI->Scene.SaveSelection(LTools->CurrentClassID(), fn.c_str());
            UI->ResetStatus();
            return Saved ? TRUE : FALSE;
        }
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
    }
    return FALSE;
}

CCommandVar CommandLAnimEditor(CCommandVar p1, CCommandVar p2)
{
    return ExecCommand(COMMAND_LIGHTANIM_EDITOR);
}

static void CollectLibraryObjects(const ObjectList& Objects, xr_set<CEditableObject*>& Used)
{
    for (auto Object : Objects)
    {
        if (Object->FClassID == OBJCLASS_SCENEOBJECT)
            Used.insert(static_cast<CSceneObject*>(Object)->GetReference());
        else if (Object->FClassID == OBJCLASS_GROUP)
        {
            ObjectList Members;
            static_cast<CGroupObject*>(Object)->GetObjects(Members);
            CollectLibraryObjects(Members, Used);
        }
    }
}

void EScene::CleanLibrary()
{
    if (locked())
        return;
    xr_set<CEditableObject*> Used;
    CollectLibraryObjects(ListObj(OBJCLASS_SCENEOBJECT), Used);
    CollectLibraryObjects(ListObj(OBJCLASS_GROUP), Used);
    for (const auto& Instance : Instances)
        Used.insert(Instance.Model);
    // History resolves a fresh model by name when it restores the template.
    for (auto& Entry : Templates)
        if (!Used.count(Entry.Object.Model))
            Entry.Object.Model = nullptr;
    for (auto It = Objects.begin(); It != Objects.end();)
    {
        CEditableObject* Object = It->second;
        if (Object && (Used.count(Object) || Object->IsModified()))
            ++It;
        else
        {
            xr_delete(It->second);
            It = Objects.erase(It);
        }
    }
}

void EScene::EvictObjects()
{
    for (auto& Entry : Objects)
        if (Entry.second)
            for (auto& Mesh : Entry.second->Meshes())
            {
                Mesh.UnloadCForm();
                Mesh.UnloadRenderBuffers();
            }
}

CCommandVar CommandEvictObjects(CCommandVar p1, CCommandVar p2)
{
    LUI->Scene.EvictObjects();
    return TRUE;
}

CCommandVar CommandLibraryEditor(CCommandVar p1, CCommandVar p2)
{
    if (LUI->Scene.ObjCount() || (LUI->GetEState() != esEditScene))
    {
        if (LUI->GetEState() == esEditLibrary)
            UIEditLibrary::Show();
        else
            ELog.DlgMsg(mtError, "! Scene must be empty before editing library!");
    }
    else
        UIEditLibrary::Show();

    return TRUE;
}

CCommandVar CommandCleanLibrary(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked())
    {
        LUI->Scene.CleanLibrary();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene must be empty before refreshing library!");
        return FALSE;
    }
}

CCommandVar CommandReloadObjects(CCommandVar p1, CCommandVar p2)
{
    const bool Reloaded = LUI->Scene.ReloadObjects();
    UI->RedrawScene();
    if (!Reloaded)
        ELog.DlgMsg(mtError, "! Unable to reload all library objects.");
    return Reloaded ? TRUE : FALSE;
}

CCommandVar CommandImportCompilerError(CCommandVar p1, CCommandVar p2)
{
    xr_string fn;
    if (EFS.GetOpenName("$logs$", fn))
    {
        IReader* File = FS.r_open(fn.c_str());
        const bool Loaded = File && LoadCompilerError(*File, Tools->m_DebugDraw);
        if (File)
            FS.r_close(File);
        if (!Loaded)
        {
            ELog.DlgMsg(mtError, "! Cannot read compiler errors from '%s'", fn.c_str());
            return FALSE;
        }
    }
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandImportXrAICompilerError(CCommandVar p1, CCommandVar p2)
{
    xr_string fn;
    if (EFS.GetOpenName("$app_root$", fn))
    {
        std::ifstream File(fn.c_str());
        if (!File || !LoadXrAICompilerError(File, Tools->m_DebugDraw))
        {
            ELog.DlgMsg(mtError, "! Cannot read xrAI node positions from '%s'", fn.c_str());
            return FALSE;
        }
    }
    UI->RedrawScene();
    return TRUE;
}

CCommandVar CommandExportCompilerError(CCommandVar p1, CCommandVar p2)
{
    xr_string fn;
    if (EFS.GetSaveName("$logs$", fn))
    {
        CMemoryWriter Output;
        SaveCompilerError(Output, Tools->m_DebugDraw);
        if (!Output.save_to(fn.c_str()))
        {
            ELog.DlgMsg(mtError, "! Cannot save compiler errors to '%s'", fn.c_str());
            return FALSE;
        }
    }
    return TRUE;
}

CCommandVar CommandClearSceneSummary(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked() && !LTools->ShowingSummary)
    {
        LUI->Scene.ClearSummaryInfo();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandCollectSceneSummary(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked() && !LTools->ShowingSummary)
    {
        LUI->Scene.CollectSummaryInfo();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandShowSceneSummary(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked() && !LTools->ShowingSummary)
    {
        if (UIPropertiesModal::IsActive())
            return FALSE;
        LUI->Scene.ShowSummaryInfo();
        return TRUE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandExportSceneSummary(CCommandVar p1, CCommandVar p2)
{
    if (!LUI->Scene.locked() && p1.IsString())
    {
        return LUI->Scene.ExportSummaryInfo(xr_string(p1).c_str()) ? TRUE : FALSE;
    }
    else
    {
        ELog.DlgMsg(mtError, "! Scene sharing violation");
        return FALSE;
    }
}

CCommandVar CommandSceneHighlightTexture(CCommandVar p1, CCommandVar p2)
{
    if (LUI->Scene.locked())
        return FALSE;
    if (p1.IsString())
    {
        const xr_string Name(p1);
        if (Name.empty())
            return FALSE;
        LUI->Scene.HighlightTexture(Name.c_str(), false, 0, 0, false);
        return TRUE;
    }
    if (UIChooseForm::IsActive())
        return FALSE;
    UIChooseForm::SelectItem(smTexture, 1, nullptr, 0, nullptr, 0, nullptr, 0);
    LTools->ChoosingHighlightTexture = true;
    return TRUE;
}

// HybridXRay SceneIO.cpp, LoadLevelPartLTX/Stream and UnloadLevelPart.
// Read the real per-tool files, including .part1 and subsequent fragments.
static bool LoadLevelPartStream(ESceneToolBase& Tool, IReader& File, bool Embedded)
{
    u32 Offset, Size;
    const auto& Header = LUI->Scene.Document;
    if (!FindSceneChunk(File, CHUNK_TOOLS_GUID, Offset, Size) || Size != sizeof(Header.Guid) ||
        memcmp(File.pointer(), Header.Guid, Size))
        return false;
    if (!FindSceneChunk(File, CHUNK_TOOLS_DATA + Tool.FClassID, Offset, Size))
        return Embedded;
    IReader Body(File.pointer(), Size);
    return Size && Tool.LoadStream(Body);
}

static bool LoadLevelPartLTX(ESceneToolBase& Tool, LPCSTR Filename, int Index)
{
    CInifile Ini(Filename);
    SLevelDocument Header;
    if (!Header.Read(Ini) || memcmp(Header.Guid, LUI->Scene.Document.Guid, sizeof(Header.Guid)))
        return false;

    auto Objects = dynamic_cast<ESceneCustomOTool*>(&Tool);
    const size_t Previous = Objects ? Objects->GetObjects().size() : 0;
    if (!Tool.LoadLTX(Ini))
        return false;
    if (Objects)
    {
        size_t Position = 0;
        for (auto Object : Objects->GetObjects())
            if (Position++ >= Previous)
                Object->save_id = Index;
    }
    return true;
}

static bool LoadLevelPart(ESceneToolBase& Tool)
{
    const auto& Level = LUI->Scene.FileName;
    if (Level.empty())
        return true;
    const auto Base = Level.substr(0, Level.find_last_of('.')) + "\\" + Tool.ClassName() + ".part";
    // The command can reopen a layer from an embedded snapshot in any profile.
    {
        auto File = FS.r_open(Level.c_str());
        if (!File)
            return false;
        const bool Binary = File->length() && *static_cast<const char*>(File->pointer()) != '[';
        const bool Embedded = Binary && File->find_chunk(CHUNK_TOOLS_DATA + Tool.FClassID) != 0;
        const bool Result = !Embedded || LoadLevelPartStream(Tool, *File, true);
        FS.r_close(File);
        if (Embedded)
            return Result;
    }

    for (int Index = 0; ; ++Index)
    {
        string32 Suffix = {};
        if (Index)
            xr_sprintf(Suffix, "%d", Index);
        const auto Path = Base + Suffix;
        if (!FS.exist(Path.c_str()))
            return true;
        auto File = FS.r_open(Path.c_str());
        if (!File)
            return false;
        const bool Text = Tool.can_use_inifile() && File->elapsed() && *static_cast<const char*>(File->pointer()) == '[';
        const bool Loaded = Text ? LoadLevelPartLTX(Tool, Path.c_str(), Index) :
                                   LoadLevelPartStream(Tool, *File, false);
        FS.r_close(File);
        if (!Loaded)
        {
            ELog.Msg(mtError, "! Cannot read level part '%s'", Path.c_str());
            return false;
        }
    }
}

// Seed the same per-tool history for a new project and for binary SoC scenes.
// LoadStream resolves objects against the live scene. Only the in-memory history
// uses the LTX representation. Saving a SoC level still calls the native SaveStream.
bool CLevelTool::InitializeLayers(bool Binary)
{
    const auto Seed = [&](ObjClassID Class, auto& Layer, auto... Validate)
    {
        if (Layer.Available())
            return true;
        auto Tool = Scene.GetTool(Class);
        if (!Tool)
            return false;
        CMemoryWriter Body;
        Tool->SaveStream(Body);
        if (!Layer.Initialize(Body, Scene.Document.Guid, Validate...))
        {
            Msg("! SDK: cannot initialize binary history for %s", Tool->ClassName());
            return false;
        }
        Tool->SetChanged(FALSE);
        return true;
    };
    if (!Seed(OBJCLASS_DO, Scene.Details, OBJCLASS_DO, ValidateDetailPart) ||
        !Seed(OBJCLASS_WM, Scene.Wallmarks, OBJCLASS_WM, ValidateWallmarkPart) ||
        !Seed(OBJCLASS_AIMAP, Scene.AIMap))
        return false;
    auto Read = [&](ObjClassID Class, auto& Parts)
    {
        auto Tool = Scene.GetOTool(Class);
        if (!Tool || Parts.Available())
            return true;
        if (Binary && !LoadLevelPart(*Tool))
        {
            Msg("! SDK: failed to load binary layer %s", Tool->ClassName());
            return false;
        }
        return true;
    };
    auto Visit = [&](auto Action)
    {
        return Action(OBJCLASS_SHAPE, Scene.Shapes) && Action(OBJCLASS_SPAWNPOINT, Scene.Spawns) &&
            Action(OBJCLASS_LIGHT, Scene.Lights) && Action(OBJCLASS_GLOW, Scene.Glows) &&
            Action(OBJCLASS_WAY, Scene.Routes) && Action(OBJCLASS_PS, Scene.Effects) &&
            Action(OBJCLASS_SOUND_SRC, Scene.Sources) && Action(OBJCLASS_SOUND_ENV, Scene.Zones) &&
            Action(OBJCLASS_FOG_VOL, Scene.Fog) && Action(OBJCLASS_GROUP, Scene.Groups) &&
            Action(OBJCLASS_SECTOR, Scene.Sectors) && Action(OBJCLASS_PORTAL, Scene.Portals);
    };
    if (!Visit(Read))
        return false;
    if (Binary)
    {
        Scene.OnObjectsUpdate();
        SoundManager.RefreshEnvGeometry();
    }
    return Visit([&](ObjClassID Class, auto& Parts)
    {
        auto Tool = Scene.GetOTool(Class);
        if (!Tool || Parts.Available())
            return true;
        int Count = 1;
        for (auto Object : Tool->GetObjects())
            Count = _max(Count, Object->save_id + 1);
        for (int Index = 0; Index < Count; ++Index)
        {
            CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
            Tool->SaveLTX(Ini, Index);
            Scene.Document.SaveGuid(Ini);
            CMemoryWriter Data;
            Ini.save_as(Data);
            if (!Parts.InitializePart(Index, Data))
            {
                Msg("! SDK: failed to read initial state of layer %s", Tool->ClassName());
                return false;
            }
        }
        Tool->SetChanged(FALSE);
        return true;
    });
}

static void ClearLevelPart(ESceneToolBase& Tool)
{
    auto Objects = dynamic_cast<ESceneCustomOTool*>(&Tool);
    if (!Objects)
    {
        Tool.Clear();
        return;
    }

    // Members of a group are also registered with their class tool. Keep them
    // alive when unloading that class. The group owns their serialization.
    ObjectList Members;
    auto& Entries = Objects->GetObjects();
    for (auto It = Entries.begin(); It != Entries.end();)
    {
        auto Current = It++;
        if ((*Current)->GetOwner())
            Members.splice(Members.end(), Entries, Current);
    }
    if (Tool.FClassID == OBJCLASS_GROUP)
    {
        while (!Entries.empty())
        {
            auto Group = Entries.front();
            Objects->_RemoveObject(Group);
            xr_delete(Group);
        }
    }
    Tool.Clear();
    Entries.splice(Entries.end(), Members);
}

static void RefreshLevelPart(ESceneToolBase& Tool)
{
    Tool.SetChanged(FALSE);
    LUI->Scene.OnObjectsUpdate();
    if (Tool.FClassID == OBJCLASS_SOUND_ENV)
        LTools->SoundManager.RefreshEnvGeometry();
    UIObjectList::Refresh();
    LTools->UpdateProperties(FALSE);
    UI->RedrawScene();
}

CCommandVar CommandLoadLevelPart(CCommandVar p1, CCommandVar p2)
{
    auto& Scene = LUI->Scene;
    auto Tool = Scene.GetTool(p1);
    if (!Tool || Scene.locked() || !Tool->AllowEnabling())
        return FALSE;
    if (Tool->IsEnabled())
        return TRUE;
    if (Tool->FClassID == OBJCLASS_PORTAL && !Scene.GetTool(OBJCLASS_SECTOR)->IsEnabled())
        return FALSE;
    Tool->m_EditFlags.set(ESceneToolBase::flEnable, TRUE);
    ClearLevelPart(*Tool);
    const bool Loaded = LoadLevelPart(*Tool);
    if (!Loaded)
    {
        ClearLevelPart(*Tool);
        Tool->m_EditFlags.set(ESceneToolBase::flEnable, FALSE);
    }
    RefreshLevelPart(*Tool);
    return Loaded ? TRUE : FALSE;
}

CCommandVar CommandUnloadLevelPart(CCommandVar p1, CCommandVar p2)
{
    auto& Scene = LUI->Scene;
    auto Tool = Scene.GetTool(p1);
    if (!Tool || Scene.locked() || !Tool->AllowEnabling())
        return FALSE;
    if (!Tool->IsEnabled())
        return TRUE;
    if (Tool->FClassID == OBJCLASS_SECTOR && Scene.GetTool(OBJCLASS_PORTAL)->IsEnabled() &&
        !Scene.ListObj(OBJCLASS_PORTAL).empty())
    {
        ELog.DlgMsg(mtError, "! Disable portals before unloading sectors.");
        return FALSE;
    }
    if (!Scene.IfModified() || Scene.IsModified() || Tool->IsChanged())
        return FALSE;
    if (LTools->GetTarget() == Tool->FClassID)
        ExecCommand(COMMAND_CHANGE_TARGET, OBJCLASS_SCENEOBJECT);
    g_scene_physics.DestroyAll();
    LTools->GetProperties()->ClearProperties();
    ClearLevelPart(*Tool);
    Tool->m_EditFlags.set(ESceneToolBase::flEnable, FALSE);
    RefreshLevelPart(*Tool);
    return TRUE;
}

CCommandVar CLevelTool::CommandEnableTarget(CCommandVar p1, CCommandVar p2)
{
    auto Tool = Scene.GetTool(p1);
    if (!Tool || !Tool->AllowEnabling())
        return FALSE;
    const BOOL Result = ExecCommand(p2 ? COMMAND_LOAD_LEVEL_PART : COMMAND_UNLOAD_LEVEL_PART, Tool->FClassID, TRUE);
    ExecCommand(COMMAND_REFRESH_UI_BAR);
    return Result;
}

CCommandVar CLevelTool::CommandReadonlyTarget(CCommandVar p1, CCommandVar p2)
{
    auto Tool = Scene.GetTool(p1);
    if (!Tool || Scene.locked())
        return FALSE;
    if (p2 && (!Scene.IfModified() || Scene.IsModified() || Tool->IsChanged()))
        return FALSE;
    Tool->m_EditFlags.set(ESceneToolBase::flForceReadonly, p2 ? TRUE : FALSE);
    Reset();
    UpdateProperties(FALSE);
    ExecCommand(COMMAND_REFRESH_UI_BAR);
    return TRUE;
}

void CLevelMain::RegisterCommands()
{
    inherited::RegisterCommands();
    REGISTER_CMD_SE(COMMAND_LOAD, "File\\Load Level", xr_shortcut('L', false, true, false), CommandLoad, true);
    REGISTER_SUB_CMD_SE(COMMAND_SAVE, "File", CommandSave, true);
    APPEND_SUB_CMD("Save", xr_shortcut('S', false, true, false), 0, 0);
    APPEND_SUB_CMD("Save As", xr_shortcut('S', false, true, true), 0, 1);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_S(COMMAND_SAVE_BACKUP, CommandSaveBackup);
    REGISTER_CMD_S(COMMAND_REFRESH_UI_BAR, CommandUpdateToolBar);
    REGISTER_CMD_S(COMMAND_RESTORE_UI_BAR, CommandRestoreUIBar);
    REGISTER_CMD_S(COMMAND_SAVE_UI_BAR, CommandSaveUIBar);
    REGISTER_CMD_SE(COMMAND_CLEAR, "File\\Clear Scene", xr_shortcut('N', false, true, false), CommandClear, true);
    REGISTER_CMD_SE(COMMAND_LOAD_FIRSTRECENT, "File\\Load First Recent", xr_shortcut('R', false, true, false), CommandLoadFirstRecent, true);
    REGISTER_CMD_S(COMMAND_UPDATE_CAPTION, CommandUpdateCaption);
    REGISTER_CMD_SE(COMMAND_UNDO, "Edit\\Undo", xr_shortcut('Z', false, true, false), CommandUndo, false);
    REGISTER_CMD_SE(COMMAND_REDO, "Edit\\Redo", xr_shortcut('Y', false, true, false), CommandRedo, false);
    // tools
    REGISTER_SUB_CMD_CE(COMMAND_CHANGE_TARGET, "Change Target", LTools, CLevelTool::CommandChangeTarget, true);
    APPEND_SUB_CMD("Object", xr_shortcut('1', false, false, false), OBJCLASS_SCENEOBJECT, 0);
    APPEND_SUB_CMD("Light", xr_shortcut('2', false, false, false), OBJCLASS_LIGHT, 0);
    APPEND_SUB_CMD("Sound Source", xr_shortcut('3', false, false, false), OBJCLASS_SOUND_SRC, 0);
    APPEND_SUB_CMD("Sound Env", xr_shortcut('4', false, false, false), OBJCLASS_SOUND_ENV, 0);
    APPEND_SUB_CMD("Glow", xr_shortcut('5', false, false, false), OBJCLASS_GLOW, 0);
    APPEND_SUB_CMD("Shape", xr_shortcut('6', false, false, false), OBJCLASS_SHAPE, 0);
    APPEND_SUB_CMD("Spawn Point", xr_shortcut('7', false, false, false), OBJCLASS_SPAWNPOINT, 0);
    APPEND_SUB_CMD("Way", xr_shortcut('8', false, false, false), OBJCLASS_WAY, 0);
    APPEND_SUB_CMD("Way Point", xr_shortcut('8', false, true, false), OBJCLASS_WAY, 1);
    APPEND_SUB_CMD("Toggle Way Mode", xr_shortcut('Q', false, false, false), OBJCLASS_WAY, 2);
    APPEND_SUB_CMD("Sector", xr_shortcut('0', false, false, false), OBJCLASS_SECTOR, 0);
    APPEND_SUB_CMD("Portal", xr_shortcut('9', false, false, false), OBJCLASS_PORTAL, 0);
    APPEND_SUB_CMD("Group", xr_shortcut('1', false, true, false), OBJCLASS_GROUP, 0);
    APPEND_SUB_CMD("Particle System", xr_shortcut('2', false, true, false), OBJCLASS_PS, 0);
    APPEND_SUB_CMD("Detail Objects", xr_shortcut('3', false, true, false), OBJCLASS_DO, 0);
    APPEND_SUB_CMD("AI Map", xr_shortcut('4', false, true, false), OBJCLASS_AIMAP, 0);
    APPEND_SUB_CMD("Static Wallmark", xr_shortcut('5', false, true, false), OBJCLASS_WM, 0);
    REGISTER_SUB_CMD_END;
    REGISTER_CMD_C(COMMAND_MULTI_RENAME_OBJECTS, LTools, CLevelTool::CommandMultiRenameObjects);
    REGISTER_CMD_S(COMMAND_CLEAR_DEBUG_DRAW, CommandClearDebugDraw);
    REGISTER_CMD_SE(COMMAND_CUT, "Edit\\Cut", xr_shortcut('X', false, true, false), CommandCut, false);
    REGISTER_CMD_SE(COMMAND_COPY, "Edit\\Copy", xr_shortcut('C', false, true, false), CommandCopy, false);
    REGISTER_CMD_SE(COMMAND_DUPLICATE, "Edit\\Duplicate", xr_shortcut(), CommandDuplicate, false);
    REGISTER_CMD_SE(COMMAND_PASTE, "Edit\\Paste", xr_shortcut('V', false, true, false), CommandPaste, false);
    REGISTER_CMD_S(COMMAND_LOAD_SELECTION, CommandLoadSelection);
    REGISTER_CMD_S(COMMAND_SAVE_SELECTION, CommandSaveSelection);
    REGISTER_CMD_SE(COMMAND_OPTIONS, "Scene\\Options", xr_shortcut('O', false, true, false), CommandOptions, false);
    REGISTER_CMD_SE(COMMAND_TOGGLE_AIMAP_VISIBILITY, "Visibility\\Toggle AIMap", xr_shortcut(VK_OEM_5, false, false, false), CommandToggleAiMapVisibility, true);
    REGISTER_CMD_S(COMMAND_LANIM_EDITOR, CommandLAnimEditor);
    REGISTER_CMD_S(COMMAND_EVICT_OBJECTS, CommandEvictObjects);
    REGISTER_CMD_S(COMMAND_LIBRARY_EDITOR, CommandLibraryEditor);
    REGISTER_CMD_S(COMMAND_CLEAN_LIBRARY, CommandCleanLibrary);
    REGISTER_CMD_S(COMMAND_RELOAD_OBJECTS, CommandReloadObjects);
    REGISTER_CMD_S(COMMAND_IMPORT_COMPILER_ERROR, CommandImportCompilerError);
    REGISTER_CMD_S(COMMAND_IMPORT_AICOMPILER_ERROR, CommandImportXrAICompilerError);
    REGISTER_CMD_S(COMMAND_EXPORT_COMPILER_ERROR, CommandExportCompilerError);
    REGISTER_CMD_S(COMMAND_CLEAR_SCENE_SUMMARY, CommandClearSceneSummary);
    REGISTER_CMD_S(COMMAND_COLLECT_SCENE_SUMMARY, CommandCollectSceneSummary);
    REGISTER_CMD_S(COMMAND_SHOW_SCENE_SUMMARY, CommandShowSceneSummary);
    REGISTER_CMD_S(COMMAND_EXPORT_SCENE_SUMMARY, CommandExportSceneSummary);
    REGISTER_CMD_S(COMMAND_SCENE_HIGHLIGHT_TEXTURE, CommandSceneHighlightTexture);
    REGISTER_CMD_C(COMMAND_ENABLE_TARGET, LTools, CLevelTool::CommandEnableTarget);
    REGISTER_CMD_C(COMMAND_READONLY_TARGET, LTools, CLevelTool::CommandReadonlyTarget);
    REGISTER_CMD_S(COMMAND_LOAD_LEVEL_PART, CommandLoadLevelPart);
    REGISTER_CMD_S(COMMAND_UNLOAD_LEVEL_PART, CommandUnloadLevelPart);
    REGISTER_CMD_C(COMMAND_SHOW_TARGET, LTools, CLevelTool::CommandShowTarget);
    REGISTER_CMD_CE(COMMAND_SHOW_OBJECTLIST, "Scene\\Show Object List", xr_shortcut('W', false, true, false), LTools, CLevelTool::CommandShowObjectList, false);
    REGISTER_CMD_SE(COMMAND_INVERT_SELECTION_ALL, "Selection\\Invert", xr_shortcut('I', false, false, false), CommandInvertSelectionAll, false);
    REGISTER_CMD_SE(COMMAND_SELECT_ALL, "Selection\\Select All", xr_shortcut('A', false, true, false), CommandSelectAll, false);
    REGISTER_CMD_SE(COMMAND_DESELECT_ALL, "Selection\\Unselect All", xr_shortcut(VK_SPACE, false, false, false), CommandDeselectAll, false);
    REGISTER_CMD_SE(COMMAND_DELETE_SELECTION, "Edit\\Delete", xr_shortcut(VK_DELETE, false, false, false), CommandDeleteSelection, false);
    REGISTER_CMD_SE(COMMAND_HIDE_UNSEL, "Visibility\\Hide Unselected", xr_shortcut(VK_OEM_PLUS, false, false, false), CommandHideUnsel, false);
    REGISTER_CMD_SE(COMMAND_HIDE_SEL, "Visibility\\Hide Selected", xr_shortcut(VK_OEM_MINUS, false, false, false), CommandHideSel, false);
    REGISTER_CMD_SE(COMMAND_HIDE_ALL, "Visibility\\Hide All", xr_shortcut(), CommandHideAll, false);
    REGISTER_CMD_S(COMMAND_SET_SNAP_OBJECTS, CommandSetSnapObjects);
    REGISTER_CMD_S(COMMAND_ADD_SEL_SNAP_OBJECTS, CommandAddSelSnapObjects);
    REGISTER_CMD_S(COMMAND_DEL_SEL_SNAP_OBJECTS, CommandDelSelSnapObjects);
    REGISTER_CMD_S(COMMAND_CLEAR_SNAP_OBJECTS, CommandClearSnapObjects);
    REGISTER_CMD_S(COMMAND_SELECT_SNAP_OBJECTS, CommandSelectSnapObjects);
    REGISTER_CMD_S(COMMAND_REFRESH_SOUND_ENV_GEOMETRY, CommandRefreshSoundEnvGeometry);
    REGISTER_CMD_S(COMMAND_REFRESH_SOUND_ENVS, CommandRefreshSoundEnvs);
    REGISTER_CMD_S(COMMAND_VALIDATE_SCENE, CommandValidateScene);
    REGISTER_CMD_SE(COMMAND_BUILD, "Compile\\Build", xr_shortcut(VK_F9, false, false, false), CommandBuild, false);
    REGISTER_CMD_SE(COMMAND_MAKE_GAME, "Compile\\Make Game", xr_shortcut(VK_F5, false, false, false), CommandMakeGame, false);
    REGISTER_CMD_SE(COMMAND_MAKE_AIMAP, "Compile\\Make AI Map", xr_shortcut(), CommandMakeAIMap, false);
    REGISTER_CMD_SE(COMMAND_MAKE_DETAILS, "Compile\\Make Details", xr_shortcut(), CommandMakeDetails, false);
    REGISTER_CMD_SE(COMMAND_MAKE_HOM, "Compile\\Make HOM", xr_shortcut(), CommandMakeHOM, false);
    REGISTER_CMD_SE(COMMAND_MAKE_SOM, "Compile\\Make SOM", xr_shortcut(), CommandMakeSOM, false);
    REGISTER_CMD_S(COMMAND_REFRESH_SNAP_OBJECTS, CommandRefreshSnapObjects);
    REGISTER_CMD_S(COMMAND_UPDATE_TOOLBAR, CommandUpdateToolBar);
}

void CLevelMain::OnDrawUI()
{
    inherited::OnDrawUI();
    UIObjectList::Update();
    UIEditLibrary::Update();
    if (LTools->ShowingSummary)
    {
        bool Accepted = false;
        if (UIPropertiesModal::GetResult(Accepted))
            LTools->ShowingSummary = false;
        else
            UIPropertiesModal::Update();
    }

    if (LTools->GetToolForm())
    {
        LTools->GetToolForm()->OnDrawUI();
    }
}
void CLevelMain::ProgressDraw()
{
    inherited::ProgressDraw();
    // fraBottomBar->RedrawBar();
}

void CLevelTool::OnDestroy()
{
    StopWeatherRain();
    g_scene_physics.DestroyAll();
    UIEditLibrary::Close();
    UIPropertiesModal::Shutdown();
    Scene.ClearSummaryInfo();
    UIObjectList::Close();
    if (pCurTool)
        pCurTool->OnDeactivate();
    m_ToolForm = nullptr;
    pCurTool = nullptr;
    Scene.RestoreSceneObjects.clear();
    Scene.CommitSceneObjects.clear();
    Scene.PickSceneObject.clear();
    Scene.DestroySceneTools();
    SoundManager.Clear();
    inherited::OnDestroy();
}

void CLevelTool::ZoomObject(BOOL bSelectedOnly)
{
    if (!Scene.locked())
    {
        Scene.ZoomExtents(CurrentClassID(), bSelectedOnly);
    }
    else
    {
        if (UI->GetEState() == esEditLibrary)
        {
            UIEditLibrary::ZoomObject();
        }
    }
}
bool CLevelTool::Pick(TShiftState Shift)
{
    if (Scene.locked() && (esEditLibrary == UI->GetEState()))
    {
        UI->m_CurrentCp = LUI->GetRenderMousePosition();
        UI->m_StartCp   = UI->m_CurrentCp;
        UI->Camera.MouseRayFromPoint(UI->m_CurrentRStart, UI->m_CurrentRDir, UI->m_CurrentCp);
        // TfrmEditLibrary::RayPick(UI->m_CurrentRStart,UI->m_CurrentRDir,&pinf);
        return true;
    }
    return false;
}
