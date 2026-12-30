#pragma once
#include "xrSDKEntity.h"

// Compiled once in each game's xrServer_Factory.cpp. Use the game's registered
// native and script constructors. The normal gameplay factory is unchanged.
bool CObjectFactory::CanSpawnForSDK(const CLASS_ID& Clsid) const
{
    actualize();
    const_iterator It = std::lower_bound(clsids().begin(), clsids().end(), Clsid, CObjectItemPredicate());
    return It != clsids().end() && (*It)->clsid() == Clsid && (*It)->HasServerClass();
}

#include "xrSDKClassFields.inl"

static u32 SDKEditableALifeFlags(const CSE_ALifeObject& Life)
{
    static_assert(unsigned(CSE_ALifeObject::flSwitchOnline) == xrSDKALifeProperties::Online &&
        unsigned(CSE_ALifeObject::flSwitchOffline) == xrSDKALifeProperties::Offline &&
        unsigned(CSE_ALifeObject::flInteractive) == xrSDKALifeProperties::Interactive &&
        unsigned(CSE_ALifeObject::flUsedAI_Locations) == xrSDKALifeProperties::UseAILocations);
    u32 Mask = CSE_ALifeObject::flInteractive | CSE_ALifeObject::flUsedAI_Locations;
    if (Life.m_flags.is(CSE_ALifeObject::flUseSwitches))
        Mask |= CSE_ALifeObject::flSwitchOnline | CSE_ALifeObject::flSwitchOffline;
    return Mask;
}

extern "C" DLL_API bool __cdecl xrSDK_CreateEntity(const char* Section, unsigned int Size, xrSDKEntity* Result)
{
    if (!Result || (Size != sizeof(xrSDKEntity) && Size != xrSDKEntityV3Size && Size != xrSDKEntityV2Size && Size != xrSDKEntityV1Size) || !Section || !*Section || !pSettings ||
        !pSettings->section_exist(Section) || !pSettings->line_exist(Section, "class"))
        return false;

    LPCSTR Class = pSettings->r_string(Section, "class");
    if (!Class || !*Class || xr_strlen(Class) > sizeof(CLASS_ID) || !object_factory().CanSpawnForSDK(TEXT2CLSID(Class)))
        return false;

    CSE_Abstract* Entity = F_entity_Create(Section);
    if (!Entity)
        return false;

    Result->Object = Entity;
    Result->Destroy = [](void* Object)
    {
        auto Instance = static_cast<CSE_Abstract*>(Object);
        F_entity_Destroy(Instance);
    };
    Result->Read = [](void* Object, NET_Packet& Packet)
    {
        // Spawn_Read asserts on a wrong message and reads the replacement
        // name into string256. Reject mismatched sections before mutating it.
        auto Instance = static_cast<CSE_Abstract*>(Object);
        LPCSTR SectionName = Instance->name();
        if (!SectionName)
            return false;
        if (Packet.inistream)
        {
            // The editor validates numbered fields before giving the stream to AXR.
            u16 Message;
            string256 Profile;
            Packet.read_start();
            Packet.r_u16(Message);
            Packet.r_stringZ_s(Profile);
            Packet.read_start();
            if (Message != M_SPAWN || xr_strcmp(Profile, SectionName))
                return false;
            return Instance->Spawn_Read(Packet) != FALSE;
        }
        if (Packet.B.count >= NET_PacketSizeLimit)
            return false;
        const size_t Length = xr_strlen(SectionName) + 1;
        const size_t Offset = sizeof(u16) + Length;
        if (Packet.B.count <= Offset || memcmp(Packet.B.data + sizeof(u16), SectionName, Length))
            return false;
        u16 Type;
        CopyMemory(&Type, Packet.B.data, sizeof(Type));
        auto Name = Packet.B.data + Offset;
        auto End = static_cast<const BYTE*>(memchr(Name, 0, Packet.B.count - Offset));
        if (Type != M_SPAWN || !End || End - Name >= sizeof(string256) ||
            Packet.B.data + Packet.B.count - End < 1 + 2 + 6 * sizeof(float) + 5 * sizeof(u16))
            return false;
        return Instance->Spawn_Read(Packet) != FALSE;
    };
    Result->Write = [](void* Object, NET_Packet& Packet, bool Local)
    {
        static_cast<CSE_Abstract*>(Object)->Spawn_Write(Packet, Local);
    };
    Result->GetTransform = [](void* Object, float* Position, float* Angle)
    {
        auto Instance = static_cast<CSE_Abstract*>(Object);
        const auto& P = Instance->position();
        const auto& A = Instance->angle();
        Position[0] = P.x;
        Position[1] = P.y;
        Position[2] = P.z;
        Angle[0] = A.x;
        Angle[1] = A.y;
        Angle[2] = A.z;
    };
    Result->SetTransform = [](void* Object, const float* Position, const float* Angle)
    {
        auto Instance = static_cast<CSE_Abstract*>(Object);
        Instance->position().set(Position[0], Position[1], Position[2]);
        Instance->angle().set(Angle[0], Angle[1], Angle[2]);
    };
    Result->GetName = [](void* Object) -> const char*
    {
        return static_cast<CSE_Abstract*>(Object)->name_replace();
    };
    Result->SetName = [](void* Object, const char* Name)
    {
        auto Instance = static_cast<CSE_Abstract*>(Object);
        if (Name && Instance->name_replace() != Name && xr_strlen(Name) < sizeof(string256))
            Instance->set_name_replace(Name);
    };
    Result->Validate = [](void* Object)
    {
        return static_cast<CSE_Abstract*>(Object)->validate();
    };
    Result->SetPlayer = [](void* Object, bool Value)
    {
        static_cast<CSE_Abstract*>(Object)->flags().set(M_SPAWN_OBJECT_ASPLAYER, Value);
    };
    Result->Visual = [](void* Object) -> LPCSTR
    {
        auto V = static_cast<CSE_Abstract*>(Object)->visual();
        return V ? (V->visual_name.size() ? *V->visual_name : "") : nullptr;
    };
    Result->Animation = [](void* Object) -> LPCSTR
    {
        auto V = static_cast<CSE_Abstract*>(Object)->visual();
        return V ? *V->startup_animation : nullptr;
    };
    Result->Motion = [](void* Object) -> LPCSTR
    {
        auto M = static_cast<CSE_Abstract*>(Object)->motion();
        return M ? (M->motion_name.size() ? *M->motion_name : "") : nullptr;
    };
    Result->SetVisual = [](void* Object, LPCSTR Name, LPCSTR Animation)
    {
        auto V = static_cast<CSE_Abstract*>(Object)->visual();
        if (!V || !Name)
            return false;
        V->visual_name = Name;
        V->startup_animation = Animation;
        return true;
    };
    Result->SetMotion = [](void* Object, LPCSTR Name)
    {
        auto M = static_cast<CSE_Abstract*>(Object)->motion();
        if (!M || !Name)
            return false;
        M->motion_name = Name;
        return true;
    };
#ifdef XR_SDK_CLIMABLE_MATERIAL
    Result->SetClimbMaterial = [](void* Object, LPCSTR Material)
    {
        auto Climbable = smart_cast<CSE_ALifeObjectClimable*>(static_cast<CSE_Abstract*>(Object));
        if (!Climbable || !Material || !*Material)
            return false;
        Climbable->material = Material;
        return true;
    };
#else
    Result->SetClimbMaterial = nullptr; // The SoC entity has no material field.
#endif
    Result->GetGraphPoint = [](void* Object, unsigned char* Locations, LPCSTR* Level, LPCSTR* Point)
    {
        auto GraphPoint = smart_cast<CSE_ALifeGraphPoint*>(static_cast<CSE_Abstract*>(Object));
        if (!GraphPoint || !Locations)
            return false;
        static_assert(sizeof(GraphPoint->m_tLocations) == 4);
        CopyMemory(Locations, GraphPoint->m_tLocations, sizeof(GraphPoint->m_tLocations));
        if (Level)
            *Level = GraphPoint->m_caConnectionLevelName.c_str();
        if (Point)
            *Point = GraphPoint->m_caConnectionPointName.c_str();
        return true;
    };
    Result->HasShape = [](void* Object)
    {
        return static_cast<CSE_Abstract*>(Object)->shape() != nullptr;
    };
    Result->AssignShapes = [](void* Object, const void* Data, unsigned int Count, unsigned int Stride)
    {
        ISE_Shape* Shape = static_cast<CSE_Abstract*>(Object)->shape();
        if (!Shape || !Data || !Count || Count > 255 || Stride != sizeof(CShapeData::shape_def))
            return false;
        CShapeData::ShapeVec Shapes(Count);
        CopyMemory(Shapes.data(), Data, Count * Stride);
        for (const auto& Item : Shapes)
            if (Item.type != CShapeData::cfSphere && Item.type != CShapeData::cfBox)
                return false;
        Shape->assign_shapes(Shapes.data(), Count);
        return true;
    };
    if (Size == xrSDKEntityV1Size)
        return true;

    Result->ReadUpdate = [](void* Object, NET_Packet& Packet)
    {
        if (Packet.inistream || Packet.B.count < sizeof(u16) || Packet.B.count >= NET_PacketSizeLimit)
            return false;
        u16 Type;
        Packet.r_begin(Type);
        if (Type != M_UPDATE)
            return false;
        static_cast<CSE_Abstract*>(Object)->UPDATE_Read(Packet);
        return Packet.r_tell() <= Packet.B.count;
    };
    Result->WriteUpdate = [](void* Object, NET_Packet& Packet)
    {
        if (Packet.inistream)
            return false;
        Packet.w_begin(M_UPDATE);
        static_cast<CSE_Abstract*>(Object)->UPDATE_Write(Packet);
        return Packet.B.count >= sizeof(u16) && Packet.B.count < NET_PacketSizeLimit;
    };
    Result->GetALife = [](void* Object, xrSDKALifeProperties& Values)
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        if (!Life)
            return false;
        Values.EditableFlags = SDKEditableALifeFlags(*Life);
        Values.Flags = Life->m_flags.get() & Values.EditableFlags;
        Values.StoryID = Life->m_story_id;
        Values.SpawnStoryID = Life->m_spawn_story_id;
        return true;
    };
    Result->SetALife = [](void* Object, const xrSDKALifeProperties& Values)
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        if (!Life)
            return false;
        const u32 Mask = SDKEditableALifeFlags(*Life);
        Life->m_flags.assign((Life->m_flags.get() & ~Mask) | (Values.Flags & Mask));
        Life->m_story_id = Values.StoryID;
        Life->m_spawn_story_id = Values.SpawnStoryID;
        return true;
    };
    Result->SetGraphPoint = [](void* Object, const unsigned char* Locations, LPCSTR Level, LPCSTR Point)
    {
        auto Graph = smart_cast<CSE_ALifeGraphPoint*>(static_cast<CSE_Abstract*>(Object));
        if (!Graph || !Locations || !Level || !Point)
            return false;
        CopyMemory(Graph->m_tLocations, Locations, sizeof(Graph->m_tLocations));
        Graph->m_caConnectionLevelName = Level;
        Graph->m_caConnectionPointName = Point;
        return true;
    };
    if (Size == xrSDKEntityV2Size)
        return true;
    Result->CustomData = [](void* Object) -> LPCSTR
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        return Life ? (Life->m_ini_string.size() ? *Life->m_ini_string : "") : nullptr;
    };
    Result->SetCustomData = [](void* Object, LPCSTR Text)
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        if (!Life || !Text)
            return false;
        // Include the rest of this concrete entity's serialized state in its packet budget.
        NET_Packet Packet;
        Life->Spawn_Write(Packet, TRUE);
        if (Packet.B.count < Life->m_ini_string.size() ||
            strlen(Text) >= NET_PacketSizeLimit - (Packet.B.count - Life->m_ini_string.size()))
            return false;
        xr_delete(Life->m_ini_file);
        Life->m_ini_string = Text;
        return true;
    };
    if (Size == xrSDKEntityV3Size)
        return true;
    Result->ClassFields = [](void* Object, void* Context, xrSDKVisitField Visit)
    {
        if (Visit)
            SDKClassFields{*static_cast<CSE_Abstract*>(Object), Context, Visit}.Visit();
    };
    Result->SetClassField = [](void* Object, const xrSDKClassField& Value)
    {
        SDKClassFields Fields{*static_cast<CSE_Abstract*>(Object), nullptr, nullptr, &Value};
        Fields.Visit();
        return Fields.Changed;
    };
    Result->GetRestrictor = [](void* Object, xrSDKRestrictor& Value)
    {
        auto R = smart_cast<CSE_ALifeSpaceRestrictor*>(static_cast<CSE_Abstract*>(Object));
        if (!R)
            return false;
        Value = {R->m_space_restrictor_type, R->m_flags.is(CSE_ALifeObject::flCheckForSeparator) != FALSE};
        return true;
    };
    Result->SetRestrictor = [](void* Object, const xrSDKRestrictor& Value)
    {
        auto R = smart_cast<CSE_ALifeSpaceRestrictor*>(static_cast<CSE_Abstract*>(Object));
        if (!R || Value.Type > 3)
            return false;
        R->m_space_restrictor_type = Value.Type;
        R->m_flags.set(CSE_ALifeObject::flCheckForSeparator, Value.CheckSeparator);
        return true;
    };
    Result->GetLevelChange = [](void* Object, xrSDKLevelChange& Value)
    {
        auto C = smart_cast<CSE_ALifeLevelChanger*>(static_cast<CSE_Abstract*>(Object));
        if (!C)
            return false;
        Value = {C->m_caLevelToChange.c_str(), C->m_caLevelPointToChange.c_str(), C->m_bSilentMode != FALSE};
        return true;
    };
    Result->SetLevelChange = [](void* Object, const xrSDKLevelChange& Value)
    {
        auto C = smart_cast<CSE_ALifeLevelChanger*>(static_cast<CSE_Abstract*>(Object));
        if (!C || !Value.Level || !Value.Point || strlen(Value.Level) >= 256 || strlen(Value.Point) >= 256)
            return false;
        C->m_caLevelToChange = Value.Level;
        C->m_caLevelPointToChange = Value.Point;
        C->m_bSilentMode = Value.Silent;
        return true;
    };
    Result->UsesAINodes = [](void* Object)
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        return Life && Life->used_ai_locations();
    };
    Result->IsActor = [](void* Object)
    {
        return smart_cast<CSE_ALifeCreatureActor*>(static_cast<CSE_Abstract*>(Object)) != nullptr;
    };
    Result->GetArtefactZone = [](void* Object, float* Radius, unsigned short* Count)
    {
        auto Zone = smart_cast<CSE_ALifeAnomalousZone*>(static_cast<CSE_Abstract*>(Object));
        if (!Zone || !Radius || !Count)
            return false;
        *Radius = Zone->m_offline_interactive_radius;
        *Count = Zone->m_artefact_spawn_count;
        return true;
    };
    Result->SetArtefactRange = [](void* Object, unsigned int Offset, unsigned short Count)
    {
        auto Zone = smart_cast<CSE_ALifeAnomalousZone*>(static_cast<CSE_Abstract*>(Object));
        if (!Zone)
            return false;
        Zone->m_artefact_position_offset = Offset;
        Zone->m_artefact_spawn_count = Count;
        return true;
    };
    Result->Place = [](void* Object, const xrSDKSpawnPlacement& Value)
    {
        auto Life = smart_cast<CSE_ALifeObject*>(static_cast<CSE_Abstract*>(Object));
        if (!Life)
            return false;
        Life->m_tSpawnID = Value.SpawnID;
        Life->m_tGraphID = Value.GameVertex;
        Life->m_tNodeID = Value.Node;
        Life->m_fDistance = Value.Distance;
        return true;
    };
    Result->SetDestination = [](void* Object, unsigned short GameVertex, unsigned int Node, const float* Pos, const float* Angles)
    {
        auto C = smart_cast<CSE_ALifeLevelChanger*>(static_cast<CSE_Abstract*>(Object));
        if (!C || !Pos || !Angles)
            return false;
        C->m_tNextGraphID = GameVertex;
        C->m_dwNextNodeID = Node;
        C->m_tNextPosition.set(Pos[0], Pos[1], Pos[2]);
        C->m_tAngles.set(Angles[0], Angles[1], Angles[2]);
        return true;
    };
    return true;
}
