// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene
#include "../../../xrCore/xrCore.h"
#include "Scene.h"
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Tools/Base/ESceneCustomOTools.h"
#include "../Editor/Entry/CustomObject.h"
#include "../Editor/Entry/StaticObject/SceneObject.h"
#include "../../xrECore/Editor/pick_defs.h"
#include "../Editor/Tools/AIMap/ESceneAIMapTools.h"
#include "../AI/level_graph_editor.h"
#include "../AI/game_graph_editor.h"
#include "../Editor/Entry/Spawn/SpawnPoint.h"
#include "../../../Layers/xrAPI/xrGameManager.h"

#include "../Editor/Builder/Builder.h"

void EScene::Play()
{
    if (!LUI->IsPlayInEditor())
        BuildForPCPlay(true);
}

// HybridXRay SceneSpawn.cpp. AXR's compiler reads the exported level.ai and
// level.spawn from the project, not the donor's in-memory editor level.
bool EScene::BuildForPCPlay(bool InEditor)
{
    if (!m_LevelOp.m_FNLevelPath.size() || locked() || LTools->IsCompilerRunning() || LTools->IsGameRunning())
    {
        ELog.Msg(mtError, "! Cannot build play data, check the level name and active tasks");
        return false;
    }
    for (LPCSTR File : { "level", "level.ltx", "level.geom", "level.cform" })
    {
        string_path Path;
        const auto Relative = xr_string("levels\\") + *m_LevelOp.m_FNLevelPath + "\\" + File;
        FS.update_path(Path, "$sdk_library$", Relative.c_str());
        if (GetFileAttributesA(Path) == INVALID_FILE_ATTRIBUTES)
        {
            ELog.Msg(mtError, "! Compile the level first, missing %s", Path);
            return false;
        }
    }
    return ExportPlayLevel() && LTools->BuildPlaySpawn(InEditor);
}

bool EScene::ExportPlayLevel()
{
    if (!BuildCForm() || !BuildGameGraph() || !Builder.MakeGame(false))
        return false;
    CMemoryWriter Map;
    if (!m_level_graph->save(Map, xrGameManager::GetGame() == EGame::SHOC) ||
        !Map.save_to(Builder.MakeLevelPath("level.ai").c_str()))
    {
        ELog.Msg(mtError, "! Cannot export level.ai");
        return false;
    }
    return true;
}

bool EScene::BuildAIMap()
{
    auto AIMapTool = dynamic_cast<ESceneAIMapTool*>(GetTool(OBJCLASS_AIMAP));
    if (!AIMapTool || locked())
        return false;
    if (!m_RTFlags.is(flIsBuildedAIMap) || AIMapTool->IsChanged())
    {
        m_RTFlags.set(flIsBuildedAIMap | flIsBuildedGameGraph, FALSE);
        AIMapTool->EnumerateNodes();
        m_game_graph.reset();
        m_level_graph = std::make_shared<CLevelGraphEditor>();
        if (!m_level_graph->build(AIMapTool->Nodes(), AIMapTool->AIParams().fPatchSize))
        {
            Msg("! Cannot build level graph: empty or invalid AI map");
            return false;
        }
        m_RTFlags.set(flIsBuildedAIMap, TRUE);
        UI->RedrawScene();
    }
    return true;
}

bool EScene::BuildGameGraph()
{
    if (locked() || !BuildAIMap())
        return false;
    auto SpawnTool = GetOTool(OBJCLASS_SPAWNPOINT);
    if (!SpawnTool)
        return false;
    if (!m_RTFlags.is(flIsBuildedGameGraph) || SpawnTool->IsChanged())
    {
        m_RTFlags.set(flIsBuildedGameGraph, FALSE);
        m_game_graph.reset();
        xr_vector<SGraphPoint> Points;
        for (auto Object : SpawnTool->GetObjects())
        {
            auto Spawn = dynamic_cast<CSpawnPoint*>(Object);
            SGraphPoint Point = {};
            if (!Spawn || !Spawn->m_SpawnData.m_Data.GetGraphPoint(Point.Locations))
                continue;
            Point.Position = Spawn->GetPosition();
            Point.Name = Spawn->GetName();
            Points.push_back(Point);
        }
        auto Graph = std::make_shared<CGameGraphEditor>();
        if (!Graph->build(*m_level_graph, Points, m_LevelOp.m_FNLevelPath, xrGameManager::GetGame() == EGame::SHOC))
        {
            Msg("! Cannot build game graph, check graph points and AI links");
            return false;
        }
        m_game_graph = std::move(Graph);
        m_RTFlags.set(flIsBuildedGameGraph, TRUE);
        UI->RedrawScene();
    }
    return true;
}

ESceneCustomOTool* EScene::GetOTool(ObjClassID Class)
{
    return dynamic_cast<ESceneCustomOTool*>(GetTool(Class));
}

bool EScene::GetBox(Fbox& Box, ObjClassID Class)
{
    auto Tool = GetOTool(Class);
    Box.invalidate();
    return Tool && GetBox(Box, Tool->GetObjects());
}

bool EScene::GetBox(Fbox& box, ObjectList& lst)
{
    box.invalidate();
    bool bRes = false;
    for (ObjectIt it = lst.begin(); it != lst.end(); it++)
    {
        Fbox bb;

        if ((*it)->GetBox(bb))
        {
            box.modify(bb.min);
            box.modify(bb.max);
            bRes = true;
        }
    }
    return bRes;
}

ObjectList& EScene::ListObj(ObjClassID Class)
{
    ESceneCustomOTool* Tool = GetOTool(Class);
    VERIFY(Tool);
    return Tool->GetObjects();
}

int EScene::RayQuery(SPickQuery& PQ, const Fvector& start, const Fvector& dir, float dist, u32 flags, CDB::MODEL* model)
{
    CDB::COLLIDER Collider;
    PQ.prepare_rq(start, dir, dist, flags);
    Collider.ray_options(flags);
    Collider.ray_query(model, start, dir, dist);
    for (int r = 0; r < Collider.r_count(); r++)
        PQ.append(Collider.r_begin() + r, 0, 0);
    return PQ.r_count();
}

int EScene::BoxQuery(SPickQuery& PQ, const Fbox& bb, u32 flags, CDB::MODEL* model)
{
    CDB::COLLIDER Collider;
    PQ.prepare_bq(bb, flags);
    Collider.box_options(flags);
    Fvector c, d;
    bb.getcenter(c);
    bb.getradius(d);
    Collider.box_query(model, c, d);
    for (int r = 0; r < Collider.r_count(); r++)
        PQ.append(Collider.r_begin() + r, 0, 0);
    return PQ.r_count();
}

int EScene::RayQuery(SPickQuery& PQ, const Fvector& start, const Fvector& dir, float dist, u32 flags, ObjectList* snap_list)
{
    VERIFY(snap_list);
    PQ.prepare_rq(start, dir, dist, flags);
    for (ObjectIt _F = snap_list->begin(); _F != snap_list->end(); _F++)
    {
        auto Object = dynamic_cast<CSceneObject*>(*_F);
        if (!Object || !Object->GetReference() || Object->IsDeleted())
            continue;
        Fmatrix World, Inverse;
        Object->GetFullTransformToWorld(World);
        if (!Inverse.invert_b(World))
            continue;
        auto Parent = Object->GetReference();
        for (auto& Mesh : Parent->Meshes())
            Mesh.RayQuery(World, Inverse, *Parent, PQ);
    }
    return PQ.r_count();
}

int EScene::BoxQuery(SPickQuery& PQ, const Fbox& bb, u32 flags, ObjectList* snap_list)
{
    VERIFY(snap_list);
    PQ.prepare_bq(bb, flags);
    for (ObjectIt _F = snap_list->begin(); _F != snap_list->end(); _F++)
    {
        auto Object = dynamic_cast<CSceneObject*>(*_F);
        if (!Object || !Object->GetReference() || Object->IsDeleted())
            continue;
        Fmatrix World, Inverse;
        Object->GetFullTransformToWorld(World);
        if (!Inverse.invert_b(World))
            continue;
        auto Parent = Object->GetReference();
        for (auto& Mesh : Parent->Meshes())
            Mesh.BoxQuery(World, Inverse, *Parent, PQ);
    }
    return PQ.r_count();
}

int EScene::FrustumPick(const CFrustum& frustum, ObjClassID classfilter, ObjectList& ol)
{
    int count = 0;

    if (classfilter == OBJCLASS_DUMMY)
    {
        auto _I = m_SceneTools.begin();
        auto _E = m_SceneTools.end();
        for (; _I != _E; _I++)
        {
            ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
            if (mt)
                count += mt->FrustumPick(ol, frustum);
        }
    }
    else
    {
        ESceneCustomOTool* mt = GetOTool(classfilter);
        if (mt)
            count += mt->FrustumPick(ol, frustum);
    }

    return count;
}

int EScene::SpherePick(const Fvector& center, float radius, ObjClassID classfilter, ObjectList& ol)
{
    int count = 0;

    if (classfilter == OBJCLASS_DUMMY)
    {
        auto _I = m_SceneTools.begin();
        auto _E = m_SceneTools.end();
        for (; _I != _E; _I++)
        {
            ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
            if (mt)
                count += mt->SpherePick(ol, center, radius);
        }
    }
    else
    {
        ESceneCustomOTool* mt = GetOTool(classfilter);
        if (mt)
            count += mt->SpherePick(ol, center, radius);
    }

    return count;
}

CCustomObject* EScene::RayPickObject(float nearest_dist, const Fvector& start, const Fvector& direction, ObjClassID classfilter, SRayPickInfo* pinf, ObjectList* from_list)
{
    if (m_SceneTools.empty())
        return 0;

    CCustomObject* nearest_object = 0;
    if (from_list)
    {
        for (ObjectIt _F = from_list->begin(); _F != from_list->end(); _F++)
            if ((*_F)->Visible() && (*_F)->RayPick(nearest_dist, start, direction, pinf))
                nearest_object = (*_F);
    }
    else
    {
        if (classfilter == OBJCLASS_DUMMY)
        {
            CCustomObject*      obj = 0;
            SceneToolsMapPairIt _I  = m_SceneTools.begin();
            SceneToolsMapPairIt _E  = m_SceneTools.end();
            for (; _I != _E; _I++)
            {
                ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
                if (mt && mt->RayPick(obj, nearest_dist, start, direction, pinf))
                    nearest_object = obj;
            }
        }
        else
        {
            ESceneCustomOTool* mt = GetOTool(classfilter);
            if (mt)
                mt->RayPick(nearest_object, nearest_dist, start, direction, pinf);
        }
    }
    return nearest_object;
}
int EScene::GetQueryObjects(ObjectList& lst, ObjClassID classfilter, int iSel, int iVis, int iLock)
{
    if (classfilter == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt _I = m_SceneTools.begin();
        SceneToolsMapPairIt _E = m_SceneTools.end();
        for (; _I != _E; ++_I)
        {
            ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
            if (mt)
                mt->GetQueryObjects(lst, iSel, iVis, iLock);
        }
    }
    else
    {
        ESceneCustomOTool* mt = GetOTool(classfilter);
        if (mt)
            mt->GetQueryObjects(lst, iSel, iVis, iLock);
    }
    return lst.size();
}
bool EScene::ContainsObject(CCustomObject* object, ObjClassID classfilter)
{
    VERIFY(object);
    VERIFY(!m_SceneTools.empty());
    ObjectList& lst = ListObj(classfilter);
    ObjectIt    it  = std::find(lst.begin(), lst.end(), object);
    if (it != lst.end())
        return true;
    return false;
}
int EScene::ObjCount()
{
    int                 cnt = 0;
    SceneToolsMapPairIt _I  = m_SceneTools.begin();
    SceneToolsMapPairIt _E  = m_SceneTools.end();
    for (; _I != _E; _I++)
    {
        ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
        if (mt)
            cnt += mt->ObjCount();
    }
    return cnt;
}
void EScene::AppendObject(CCustomObject* object, bool bUndo)
{
    VERIFY(object);
    VERIFY(!m_SceneTools.empty());

    switch (object->FClassID)
    {
        case OBJCLASS_SCENEOBJECT:
            m_RTFlags.set(flIsBuildedCForm, FALSE);
            UI->RedrawScene();
            break;

        case OBJCLASS_SPAWNPOINT:
            m_RTFlags.set(flIsBuildedGameGraph, FALSE);
            UI->RedrawScene();
            break;
    }

    ESceneCustomOTool* mt = GetOTool(object->FClassID);
    VERIFY3(mt, "Can't find Object Tools:", GetTool(object->FClassID)->ClassDesc());
    mt->_AppendObject(object);
    UI->UpdateScene();
    if (bUndo)
    {
        object->Select(true);
        UndoSave();
    }
}
bool EScene::RemoveObject(CCustomObject* object, bool bUndo, bool bDeleting)
{
    VERIFY(object);
    VERIFY(!m_SceneTools.empty());

    switch (object->FClassID)
    {
        case OBJCLASS_SCENEOBJECT:
            m_RTFlags.set(flIsBuildedCForm, FALSE);
            UI->RedrawScene();
            break;
        case OBJCLASS_SPAWNPOINT:
            m_RTFlags.set(flIsBuildedGameGraph, FALSE);
            UI->RedrawScene();
            break;
    }

    ESceneCustomOTool* mt = GetOTool(object->FClassID);
    if (mt && mt->IsEditable())
    {
        mt->_RemoveObject(object);
        // signal everyone "I'm deleting"
        //        if (object->ClassID==OBJCLASS_SCENEOBJECT)
        {
            m_ESO_SnapObjects.remove(object);

            SceneToolsMapPairIt _I = m_SceneTools.begin();
            SceneToolsMapPairIt _E = m_SceneTools.end();
            for (; _I != _E; _I++)
            {
                ESceneToolBase* mt = _I->second;
                if (mt)
                    mt->OnObjectRemove(object, bDeleting);
            }
            UpdateSnapList();
        }
        UI->UpdateScene();
    }
    if (bUndo)
        UndoSave();
    return true;
}
bool EScene::AddToSnapList(CCustomObject* O, bool bUpdateScene)
{
    if (!O)
        return false;
    ObjectList* snap_objects = GetSnapList(true);
    if (snap_objects)
    {
        if (std::find(snap_objects->begin(), snap_objects->end(), O) == snap_objects->end())
        {
            snap_objects->push_back(O);
            if (bUpdateScene)
            {
                UI->RedrawScene();
                UpdateSnapList();
                UndoSave();
            }
            return true;
        }
    }
    return false;
}

bool EScene::DelFromSnapList(CCustomObject* O, bool bUpdateScene)
{
    ObjectList* snap_objects = GetSnapList(true);
    if (snap_objects)
    {
        ObjectIt it = std::find(snap_objects->begin(), snap_objects->end(), O);
        if (it != snap_objects->end())
        {
            snap_objects->erase(it);
            if (bUpdateScene)
            {
                UI->RedrawScene();
                UpdateSnapList();
                UndoSave();
            }
            return true;
        }
    }
    return false;
}

int EScene::AddSelToSnapList()
{
    int count = 0;
    if (GetSnapList(true))
    {
        ObjectList lst;
        int        count = GetQueryObjects(lst, OBJCLASS_SCENEOBJECT, 1, 1, 0);
        if (count)
        {
            count = 0;
            for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                if (AddToSnapList(*_F, false))
                    count++;
            if (count)
            {
                UI->RedrawScene();
                UpdateSnapList();
                UndoSave();
            }
        }
    }
    return count;
}

int EScene::DelSelFromSnapList()
{
    int count = 0;
    if (GetSnapList(true))
    {
        ObjectList lst;
        int        count = GetQueryObjects(lst, OBJCLASS_SCENEOBJECT, 1, 1, 0);
        if (count)
        {
            count = 0;
            for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                if (DelFromSnapList(*_F, false))
                    count++;
            if (count)
            {
                UI->RedrawScene();
                UpdateSnapList();
                UndoSave();
            }
        }
    }
    return count;
}

int EScene::SetSnapList()
{
    ClearSnapList(true);
    ObjectList* snap_objects = GetSnapList(true);
    int         count        = 0;
    if (snap_objects)
    {
        ObjectList& lst = ListObj(OBJCLASS_SCENEOBJECT);
        for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
            if ((*_F)->Visible() && (*_F)->Selected())
            {
                snap_objects->push_back(*_F);
                count++;
            }
        UI->RedrawScene();
        UpdateSnapList();
        UndoSave();
    }
    return count;
}

void EScene::ClearSnapList(bool bCurrentOnly)
{
    if (bCurrentOnly)
    {
        ObjectList* snap_objects = GetSnapList(true);
        if (snap_objects)
        {
            snap_objects->clear();
            UpdateSnapList();
            UndoSave();
        }
    }
    else
    {
        m_ESO_SnapObjects.clear();
        for (int i = 0; i < OBJCLASS_COUNT; i++)
        {
            ESceneToolBase* mt = GetTool(ObjClassID(i));
            if (mt && mt->GetSnapList())
                mt->GetSnapList()->clear();
        }
        UpdateSnapList();
    }
}

void EScene::SelectSnapList()
{
    ObjectList* snap_objects = GetSnapList(true);
    if (snap_objects)
    {
        SelectObjects(FALSE, OBJCLASS_SCENEOBJECT);
        for (ObjectIt _F = snap_objects->begin(); _F != snap_objects->end(); _F++)
            (*_F)->Select(TRUE);
        UI->RedrawScene();
    }
}

void EScene::UpdateSnapList()
{
    m_RTFlags.set(flUpdateSnapList, TRUE);
}

void EScene::UpdateSnapListReal()
{
    if (NULL == LTools)
        return;
    ObjClassID cls = LTools->CurrentClassID();
    switch (cls)
    {
        case OBJCLASS_DUMMY:
            break;
        default:
            ESceneToolBase* mt = GetTool(cls);
            if (mt)
                mt->UpdateSnapList();
    }
    // visual update
    // if (fraLeftBar) fraLeftBar->UpdateSnapList();

    m_RTFlags.set(flUpdateSnapList, FALSE);
}
