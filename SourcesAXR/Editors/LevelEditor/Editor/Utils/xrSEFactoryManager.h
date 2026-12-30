#pragma once
#include "../../../../Include/xrSDKEntity.h"

// Adapted from Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils.
// One owner per spawn. Release before the engine shuts down its scripting VM.
class xrSEFactoryManager
{
public:
    xrSEFactoryManager() = default;
    ~xrSEFactoryManager();
    xrSEFactoryManager(const xrSEFactoryManager&) = delete;
    xrSEFactoryManager& operator=(const xrSEFactoryManager&) = delete;

    bool CreateEntity(const char* Section, NET_Packet* Spawn = nullptr);
    void DestroyEntity();
    bool Write(NET_Packet& Packet, bool Local) const;
    bool ReadUpdate(NET_Packet& Packet) const { return Entity.ReadUpdate && Entity.ReadUpdate(Entity.Object, Packet); }
    bool WriteUpdate(NET_Packet& Packet) const { return Entity.WriteUpdate && Entity.WriteUpdate(Entity.Object, Packet); }
    bool GetALife(xrSDKALifeProperties& Values) const { return Entity.GetALife && Entity.GetALife(Entity.Object, Values); }
    bool SetALife(const xrSDKALifeProperties& Values) { return Entity.SetALife && Entity.SetALife(Entity.Object, Values); }
    const char* CustomData() const { return Entity.CustomData ? Entity.CustomData(Entity.Object) : nullptr; }
    bool SetCustomData(const char* Text) { return Entity.SetCustomData && Entity.SetCustomData(Entity.Object, Text); }
    void ClassFields(void* Context, xrSDKVisitField Visit) const
    {
        if (Entity.ClassFields)
            Entity.ClassFields(Entity.Object, Context, Visit);
    }
    bool SetClassField(const xrSDKClassField& Value)
    {
        return Entity.SetClassField && Entity.SetClassField(Entity.Object, Value);
    }
    bool GetRestrictor(xrSDKRestrictor& Value) const { return Entity.GetRestrictor && Entity.GetRestrictor(Entity.Object, Value); }
    bool SetRestrictor(const xrSDKRestrictor& Value) { return Entity.SetRestrictor && Entity.SetRestrictor(Entity.Object, Value); }
    bool GetLevelChange(xrSDKLevelChange& Value) const { return Entity.GetLevelChange && Entity.GetLevelChange(Entity.Object, Value); }
    bool SetLevelChange(const xrSDKLevelChange& Value) { return Entity.SetLevelChange && Entity.SetLevelChange(Entity.Object, Value); }
    bool IsActor() const { return Entity.IsActor && Entity.IsActor(Entity.Object); }
    bool GetArtefactZone(float& Radius, unsigned short& Count) const
    {
        return Entity.GetArtefactZone && Entity.GetArtefactZone(Entity.Object, &Radius, &Count);
    }
    bool SetArtefactRange(unsigned int Offset, unsigned short Count)
    {
        return Entity.SetArtefactRange && Entity.SetArtefactRange(Entity.Object, Offset, Count);
    }
    bool UsesAINodes() const { return Entity.UsesAINodes && Entity.UsesAINodes(Entity.Object); }
    bool Place(const xrSDKSpawnPlacement& Value) { return Entity.Place && Entity.Place(Entity.Object, Value); }
    bool SetDestination(unsigned short GameVertex, unsigned int Node, const float* Position, const float* Angles)
    {
        return Entity.SetDestination && Entity.SetDestination(Entity.Object, GameVertex, Node, Position, Angles);
    }
    bool CanEditGraphPoint() const { return Entity.SetGraphPoint != nullptr; }
    bool SetGraphPoint(const unsigned char (&Locations)[4], const char* Level, const char* Point)
    {
        return Entity.SetGraphPoint && Entity.SetGraphPoint(Entity.Object, Locations, Level, Point);
    }
    bool GetTransform(float (&Position)[3], float (&Angle)[3]) const;
    bool SetTransform(const float (&Position)[3], const float (&Angle)[3]);
    const char* GetName() const;
    bool SetName(const char* Name);
    bool GetGraphPoint(unsigned char (&Locations)[4], const char** Level = nullptr, const char** Point = nullptr) const
    {
        return Entity.Object && Entity.GetGraphPoint(Entity.Object, Locations, Level, Point);
    }
    bool SetClimbMaterial(const char* Material)
    {
        return Entity.Object && Entity.SetClimbMaterial && Entity.SetClimbMaterial(Entity.Object, Material);
    }
    explicit operator bool() const { return Entity.Object != nullptr; }
    bool Validate() const { return Entity.Object && Entity.Validate(Entity.Object); }
    void SetPlayer(bool Player) { if (Entity.Object) Entity.SetPlayer(Entity.Object, Player); }
    const char* Visual() const { return Entity.Object ? Entity.Visual(Entity.Object) : nullptr; }
    const char* Animation() const { return Entity.Object ? Entity.Animation(Entity.Object) : nullptr; }
    const char* Motion() const { return Entity.Object ? Entity.Motion(Entity.Object) : nullptr; }
    bool SetVisual(const char* Model, const char* AnimationName)
    {
        return Entity.Object && Entity.SetVisual(Entity.Object, Model, AnimationName);
    }
    bool SetMotion(const char* Name) { return Entity.Object && Entity.SetMotion(Entity.Object, Name); }
    bool HasShape() const { return Entity.Object && Entity.HasShape(Entity.Object); }
    template<class T> bool AssignShapes(const T& Shapes)
    {
        return Entity.Object && Shapes.size() <= 255 &&
            Entity.AssignShapes(Entity.Object, Shapes.data(), unsigned(Shapes.size()), sizeof(Shapes.front()));
    }

private:
    xrSDKEntity Entity{};
    struct HINSTANCE__* Module = nullptr;
};
