// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/LEPhysics.h
#pragma once

class CObjectSpace;
class CScenePhyscs
{
    CObjectSpace* m_object_space;

public:
    CScenePhyscs(): m_object_space(0) {}

    void CreateWorld();
    void DestroyWorld();
    void CreateShellsSelected();
    void DestroyAll();
    void UseSimulatePoses();
    bool Simulating() const;

private:
    bool CreateObjectSpace();
    void DestroyObjectSpace();
};

extern CScenePhyscs g_scene_physics;
