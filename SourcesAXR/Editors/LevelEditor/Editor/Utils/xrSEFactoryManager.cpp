#include <Windows.h>
#include <cmath>
#include <cstring>
#include "xrSEFactoryManager.h"
#include "../../../../Layers/xrAPI/xrGameManager.h"

xrSEFactoryManager::~xrSEFactoryManager()
{
    DestroyEntity();
}

bool xrSEFactoryManager::CreateEntity(const char* Section, NET_Packet* Spawn)
{
    if (!Section || !*Section)
        return false;

    // xrGameManager::GetGame() maps an uninitialized profile to CoP.
    // A document must never be interpreted as another edition.
    LPCWSTR Library;
    switch (xrGameManager::GetPath())
    {
    case EGamePath::SHOC_10006:
        Library = L"xrGameSoC.dll";
        break;
    case EGamePath::CS_1510:
        Library = L"xrGameCS.dll";
        break;
    case EGamePath::COP_1602:
        Library = L"xrGame.dll";
        break;
    default:
        return false;
    }

    // AXR owns startup, console, object factory and script registration.
    // Hold a reference to the already loaded DLL for the object's lifetime.
    HMODULE Game = nullptr;
    if (!GetModuleHandleExW(0, Library, &Game))
        return false;
    auto Create = reinterpret_cast<xrSDKCreateEntity>(GetProcAddress(Game, "xrSDK_CreateEntity"));
    xrSDKEntity Incoming{};
    if (!Create || (!Create(Section, sizeof(Incoming), &Incoming) && !Create(Section, xrSDKEntityV3Size, &Incoming) &&
        !Create(Section, xrSDKEntityV2Size, &Incoming) &&
        !Create(Section, xrSDKEntityV1Size, &Incoming)))
    {
        FreeLibrary(Game);
        return false;
    }
    if (Spawn && !Incoming.Read(Incoming.Object, *Spawn))
    {
        Incoming.Destroy(Incoming.Object);
        FreeLibrary(Game);
        return false;
    }

    DestroyEntity();
    Module = Game;
    Entity = Incoming;
    return true;
}

void xrSEFactoryManager::DestroyEntity()
{
    if (Entity.Object)
        Entity.Destroy(Entity.Object);
    Entity = {};
    if (Module)
        FreeLibrary(Module);
    Module = nullptr;
}

bool xrSEFactoryManager::Write(NET_Packet& Packet, bool Local) const
{
    if (!Entity.Object)
        return false;
    Entity.Write(Entity.Object, Packet, Local);
    return true;
}

bool xrSEFactoryManager::GetTransform(float (&Position)[3], float (&Angle)[3]) const
{
    if (!Entity.Object)
        return false;
    Entity.GetTransform(Entity.Object, Position, Angle);
    return true;
}

bool xrSEFactoryManager::SetTransform(const float (&Position)[3], const float (&Angle)[3])
{
    if (!Entity.Object)
        return false;
    for (int I = 0; I < 3; ++I)
        if (!std::isfinite(Position[I]) || !std::isfinite(Angle[I]))
            return false;
    Entity.SetTransform(Entity.Object, Position, Angle);
    return true;
}

const char* xrSEFactoryManager::GetName() const
{
    return Entity.Object ? Entity.GetName(Entity.Object) : nullptr;
}

bool xrSEFactoryManager::SetName(const char* Name)
{
    if (!Entity.Object || !Name || std::strlen(Name) >= 256)
        return false;
    Entity.SetName(Entity.Object, Name);
    return true;
}
