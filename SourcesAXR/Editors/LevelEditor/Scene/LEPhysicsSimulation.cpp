// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/LEPhysics.cpp and UI_LevelTools.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Entry/Spawn/SpawnPoint.h"
#include "Scene.h"
#include "LEPhysics.h"
#include "../../../xrEngine/device.h"
#include "../../../xrCDB/xr_area.h"
#include "../../../xrCDB/ISpatial.h"
#include "../../../xrPhysics/xrPhysics.h"
#include "../../../xrPhysics/IPHWorld.h"

CScenePhyscs g_scene_physics;

bool CScenePhyscs::Simulating() const
{
    return m_object_space && physics_world();
}

bool CScenePhyscs::CreateObjectSpace()
{
    // AXR owns both spatial databases. mesh_create_object_space would replace them.
    if (!g_SpatialSpace || !g_SpatialSpacePhysic || !strstr(Core.Params, "-sdk") ||
        !LUI->Scene.BuildCForm())
        return false;
    m_object_space = xr_new<CObjectSpace>();
    LUI->Scene.m_cfrom_builder.Load(m_object_space, nullptr);
    return true;
}

void CScenePhyscs::DestroyObjectSpace()
{
    xr_delete(m_object_space);
}

void CScenePhyscs::CreateWorld()
{
    VERIFY(!physics_world() && m_object_space);
    create_physics_world(false, m_object_space, nullptr, &Device);
}

void CScenePhyscs::DestroyWorld()
{
    if (Simulating())
        destroy_physics_world();
}

void CScenePhyscs::CreateShellsSelected()
{
    if (physics_world() || LUI->Scene.locked())
        return;
    ObjectList lst;
    LUI->Scene.GetQueryObjects(lst, OBJCLASS_SPAWNPOINT, 1, 1, 0);
    if (lst.empty() || !CreateObjectSpace())
        return;

    CreateWorld();
    bool Created = false;
    for (auto Object : lst)
    {
        auto O = dynamic_cast<CSpawnPoint*>(Object);
        if (O && O->ObjectKinematics())
        {
            O->CreatePhysicsShell(&O->FTransform);
            Created |= O->HasPhysicsShell();
        }
    }
    if (!Created)
        DestroyAll();
}

void CScenePhyscs::UseSimulatePoses()
{
    if (!Simulating() || LUI->Scene.locked())
        return;
    ObjectList lst;
    bool Applied = false;
    LUI->Scene.GetQueryObjects(lst, OBJCLASS_SPAWNPOINT, 1, 1, 0);
    for (auto Object : lst)
    {
        auto O = dynamic_cast<CSpawnPoint*>(Object);
        if (O && O->HasPhysicsShell())
        {
            O->UseSimulatePose();
            Applied = true;
        }
    }
    if (Applied)
    {
        LUI->Scene.UndoSave();
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
        UI->RedrawScene();
    }
}

void CScenePhyscs::DestroyAll()
{
    if (!m_object_space)
        return;
    // A simulated object may have become hidden, deselected or locked.
    ObjectList lst;
    LUI->Scene.GetQueryObjects(lst, OBJCLASS_SPAWNPOINT, -1, -1, -1);
    for (auto Object : lst)
        if (auto O = dynamic_cast<CSpawnPoint*>(Object))
            O->DeletePhysicsShell();
    DestroyWorld();
    DestroyObjectSpace();
}

void CLevelTool::Simulate()
{
    if (!g_scene_physics.Simulating())
        g_scene_physics.CreateShellsSelected();
    else
        g_scene_physics.DestroyAll();
    UI->RedrawScene();
}

void CLevelTool::UseSimulatePositions()
{
    g_scene_physics.UseSimulatePoses();
}
