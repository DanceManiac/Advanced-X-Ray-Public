#pragma once

#include <cstddef>

class NET_Packet;

struct xrSDKALifeProperties
{
    enum : unsigned int { Online = 1u << 1, Offline = 1u << 2, Interactive = 1u << 3, UseAILocations = 1u << 7 };
    unsigned int StoryID, SpawnStoryID, Flags, EditableFlags;
};

struct xrSDKClassField
{
    enum Type : unsigned int { Integer, Decimal, Boolean, String, Color, Angle, PhysicsType };
    const char* Key;
    Type Kind;
    double Number, Minimum, Maximum, Step;
    const char* Text;
    enum Picker : unsigned int { None, Texture, Sound, LightAnimation, Bones, Animation, Restriction, List };
    Picker Select;
    const char* Filter;
    unsigned int Count;
    const char* const* Options;
};

using xrSDKVisitField = void (__cdecl*)(void*, const xrSDKClassField&);

struct xrSDKRestrictor
{
    unsigned char Type;
    bool CheckSeparator;
};

struct xrSDKLevelChange
{
    const char* Level;
    const char* Point;
    bool Silent;
};

struct xrSDKSpawnPlacement
{
    unsigned short SpawnID, GameVertex;
    unsigned int Node;
    float Distance;
};

// The game owns the object, its allocator and the edition-specific packet layout.
// No CSE_Abstract or editor ISE_Abstract vtable crosses the DLL boundary.
struct xrSDKEntity
{
    void* Object;
    void (__cdecl* Destroy)(void*);
    bool (__cdecl* Read)(void*, NET_Packet&);
    void (__cdecl* Write)(void*, NET_Packet&, bool);
    void (__cdecl* GetTransform)(void*, float*, float*);
    void (__cdecl* SetTransform)(void*, const float*, const float*);
    const char* (__cdecl* GetName)(void*);
    void (__cdecl* SetName)(void*, const char*);
    bool (__cdecl* Validate)(void*);
    void (__cdecl* SetPlayer)(void*, bool);
    const char* (__cdecl* Visual)(void*);
    const char* (__cdecl* Animation)(void*);
    const char* (__cdecl* Motion)(void*);
    bool (__cdecl* SetVisual)(void*, const char*, const char*);
    bool (__cdecl* SetMotion)(void*, const char*);
    bool (__cdecl* HasShape)(void*);
    bool (__cdecl* GetGraphPoint)(void*, unsigned char*, const char**, const char**);
    bool (__cdecl* SetClimbMaterial)(void*, const char*);
    bool (__cdecl* AssignShapes)(void*, const void*, unsigned int, unsigned int);

    bool (__cdecl* ReadUpdate)(void*, NET_Packet&);
    bool (__cdecl* WriteUpdate)(void*, NET_Packet&);
    bool (__cdecl* GetALife)(void*, xrSDKALifeProperties&);
    bool (__cdecl* SetALife)(void*, const xrSDKALifeProperties&);
    bool (__cdecl* SetGraphPoint)(void*, const unsigned char*, const char*, const char*);
    const char* (__cdecl* CustomData)(void*);
    bool (__cdecl* SetCustomData)(void*, const char*);
    void (__cdecl* ClassFields)(void*, void*, xrSDKVisitField);
    bool (__cdecl* SetClassField)(void*, const xrSDKClassField&);
    bool (__cdecl* GetRestrictor)(void*, xrSDKRestrictor&);
    bool (__cdecl* SetRestrictor)(void*, const xrSDKRestrictor&);
    bool (__cdecl* GetLevelChange)(void*, xrSDKLevelChange&);
    bool (__cdecl* SetLevelChange)(void*, const xrSDKLevelChange&);
    bool (__cdecl* UsesAINodes)(void*);
    bool (__cdecl* IsActor)(void*);
    bool (__cdecl* GetArtefactZone)(void*, float*, unsigned short*);
    bool (__cdecl* SetArtefactRange)(void*, unsigned int, unsigned short);
    bool (__cdecl* Place)(void*, const xrSDKSpawnPlacement&);
    bool (__cdecl* SetDestination)(void*, unsigned short, unsigned int, const float*, const float*);
};

constexpr unsigned int xrSDKEntityV3Size = offsetof(xrSDKEntity, ClassFields);
constexpr unsigned int xrSDKEntityV2Size = offsetof(xrSDKEntity, CustomData);
constexpr unsigned int xrSDKEntityV1Size = offsetof(xrSDKEntity, ReadUpdate);

using xrSDKCreateEntity = bool (__cdecl*)(const char*, unsigned int, xrSDKEntity*);
