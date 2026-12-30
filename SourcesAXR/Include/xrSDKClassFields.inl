// Class field names, limits and conditions follow the three AXR server entity FillProps implementations.
// Only scalar values and borrowed strings cross the optional SDK interface.
struct SDKClassFields
{
    using Field = xrSDKClassField;
    CSE_Abstract& Entity;
    void* Context;
    xrSDKVisitField Receive;
    const Field* Edit = nullptr;
    bool Changed = false;

    bool Match(const Field& Current)
    {
        if (Receive)
            Receive(Context, Current);
        return Edit && Edit->Key && Edit->Kind == Current.Kind && !strcmp(Current.Key, Edit->Key);
    }

    template<class T>
    void Number(LPCSTR Key, T& Value, Field::Type Kind, double Min, double Max, double Step)
    {
        if (Match({Key, Kind, double(Value), Min, Max, Step, nullptr}) &&
            Edit->Number >= Min && Edit->Number <= Max &&
            (Kind == Field::Decimal || Kind == Field::Angle || floor(Edit->Number) == Edit->Number))
        {
            Value = static_cast<T>(Edit->Number);
            Changed = true;
        }
    }

    template<class T, class M>
    void Flag(LPCSTR Key, T& Flags, M Mask)
    {
        BOOL Value = Flags.is(Mask) != FALSE;
        const bool Before = Changed;
        Number(Key, Value, Field::Boolean, 0, 1, 1);
        if (Changed != Before)
            Flags.set(Mask, Value);
    }

    bool String(LPCSTR Key, shared_str& Value, Field::Picker Picker = Field::None, LPCSTR Filter = nullptr, u32 Count = 1, LPCSTR const* Options = nullptr)
    {
        if (!Match({Key, Field::String, 0, 0, 0, 0, Value.size() ? *Value : "", Picker, Filter, Count, Options}) || !Edit->Text)
            return false;
        NET_Packet Packet;
        Entity.Spawn_Write(Packet, TRUE);
        if (Packet.B.count < Value.size() || xr_strlen(Edit->Text) >= NET_PacketSizeLimit - (Packet.B.count - Value.size()))
            return false;
        Value = Edit->Text;
        Changed = true;
        return true;
    }

    bool List(LPCSTR Key, shared_str& Value, const xr_vector<LPCSTR>& Options)
    {
        if (Edit && (!Edit->Text || std::none_of(Options.begin(), Options.end(),
            [&](LPCSTR Option) { return !strcmp(Option, Edit->Text); })))
            return false;
        return String(Key, Value, Field::List, nullptr, u32(Options.size()), Options.data());
    }

#if XR_SDK_ENTITY_EDITION >= 2
    void CoverDescription(CSE_SmartCover& Cover)
    {
        luabind::object Definitions;
        if (!ai().script_engine().function_object("smart_covers.descriptions", Definitions, LUA_TTABLE))
            return;
        xr_vector<LPCSTR> Names;
        for (auto I = Definitions.begin(); I != Definitions.end(); ++I)
            if (I.key().type() == LUA_TSTRING && (*I).type() == LUA_TTABLE)
                Names.push_back(luabind::object_cast<LPCSTR>(I.key()));
        std::sort(Names.begin(), Names.end(), [](LPCSTR A, LPCSTR B) { return strcmp(A, B) < 0; });
        const bool NewDescription = List("description", Cover.m_description, Names);
#if XR_SDK_ENTITY_EDITION == 3
        if (NewDescription)
            Cover.m_need_to_reparse_loopholes = true;
        auto& Available = Cover.m_available_loopholes;
        if (!Cover.m_description.size() || !Available.is_valid() || Available.type() != LUA_TTABLE)
            return;
        luabind::object Definition = Definitions[*Cover.m_description];
        if (Definition.type() != LUA_TTABLE)
            return;
        luabind::object Holes = Definition["loopholes"];
        if (Holes.type() != LUA_TTABLE)
            return;
        if (NewDescription)
        {
            auto State = Available.lua_state();
            Available.pushvalue();
            lua_pushnil(State);
            while (lua_next(State, -2))
            {
                lua_pop(State, 1);
                lua_pushvalue(State, -1);
                lua_pushnil(State);
                lua_rawset(State, -4);
            }
            lua_pop(State, 1);
            luabind::object Self(State, &Cover);
            Self["last_description"] = *Cover.m_description;
        }
        for (auto I = Holes.begin(); I != Holes.end(); ++I)
        {
            luabind::object Hole = *I;
            if (Hole.type() != LUA_TTABLE)
                continue;
            luabind::object ID = Hole["id"];
            if (ID.type() != LUA_TSTRING)
                continue;
            LPCSTR Name = luabind::object_cast<LPCSTR>(ID);
            if (NewDescription)
                Available[Name] = true;
            luabind::object Current = Available[Name];
            BOOL Enabled = Current.type() == LUA_TBOOLEAN && luabind::object_cast<bool>(Current);
            const xr_string Key = xr_string("loopholes\\") + Name;
            const bool Before = Changed;
            Number(Key.c_str(), Enabled, Field::Boolean, 0, 1, 1);
            if (Changed != Before)
            {
                Available[Name] = Enabled != FALSE;
                Cover.m_need_to_reparse_loopholes = true;
            }
        }
#endif
    }
#endif

    void Visit();
};

void SDKClassFields::Visit()
{
    if (Entity.m_tClassID == MK_CLSID('O','_','S','W','I','T','C','H'))
    {
        luabind::object Self(ai().script_engine().lua(), &Entity);
        luabind::object State = Self["m_state"];
        if (State.type() == LUA_TNUMBER)
        {
            u32 Value = luabind::object_cast<u32>(State);
            Number("switcher\\state", Value, Field::Integer, 0, u32(-1), 1);
            if (Changed)
                Self["m_state"] = Value;
        }
    }
    if (auto V = Entity.visual())
    {
        Flag("Model\\Obstacle", V->flags, CSE_Visual::flObstacle);
    }
    if (auto V = smart_cast<CSE_ALifeInventoryItem*>(&Entity))
    {
        auto Life = smart_cast<CSE_ALifeObject*>(&Entity);
        if (!Life)
            return;
        Number("Item condition", V->m_fCondition, Field::Decimal, 0.f, 1.f, 0.01);
        Flag("ALife\\Useful for AI", Life->m_flags, CSE_ALifeObject::flUsefulForAI);
        Flag("ALife\\Visible for AI", Life->m_flags, CSE_ALifeObject::flVisibleForAI);
    }
    if (auto V = smart_cast<CSE_ALifeItemWeapon*>(&Entity))
    {
        Number("Ammo type:", V->ammo_type, Field::Integer, 0, 255, 1);
        Number("Ammo: in magazine", V->a_elapsed, Field::Integer, 0, 30, 1);
        if (int(V->m_scope_status) == int(ALife::eAddonAttachable))
            Flag("Addons\\Scope", V->m_addon_flags, CSE_ALifeItemWeapon::eWeaponAddonScope);
        if (int(V->m_silencer_status) == int(ALife::eAddonAttachable))
            Flag("Addons\\Silencer", V->m_addon_flags, CSE_ALifeItemWeapon::eWeaponAddonSilencer);
        if (int(V->m_grenade_launcher_status) == int(ALife::eAddonAttachable))
            Flag("Addons\\Podstvolnik", V->m_addon_flags, CSE_ALifeItemWeapon::eWeaponAddonGrenadeLauncher);
        if (int(V->m_laser_designator_status) == int(ALife::eAddonAttachable))
            Flag("Addons\\LaserDesignator", V->m_addon_flags, CSE_ALifeItemWeapon::eWeaponAddonLaserDesignator);
        if (int(V->m_tactical_torch_status) == int(ALife::eAddonAttachable))
            Flag("Addons\\TacticalTorch", V->m_addon_flags, CSE_ALifeItemWeapon::eWeaponAddonTacticalTorch);
    }
    if (auto V = smart_cast<CSE_ALifeItemAmmo*>(&Entity))
    {
        Number("Ammo: left", V->a_elapsed, Field::Integer, 0, V->m_boxSize, std::max<u32>(1, V->m_boxSize));
    }
    if (auto V = smart_cast<CSE_ALifeItemArtefact*>(&Entity))
    {
        Number("Anomaly value:", V->m_fAnomalyValue, Field::Decimal, 0.f, 200.f, 0.01);
    }
    if (auto V = smart_cast<CSE_ALifeItemDocument*>(&Entity))
    {
        String("Info portion :", V->m_wDoc);
    }
    if (auto V = smart_cast<CSE_ALifeCustomZone*>(&Entity))
    {
        Number("on/off mode\\Shift time (sec)", V->m_start_time_shift, Field::Integer, 0, 100000, 1);
        Number("on/off mode\\Enabled time (sec)", V->m_enabled_time, Field::Integer, 0, 100000, 1);
        Number("on/off mode\\Disabled time (sec)", V->m_disabled_time, Field::Integer, 0, 100000, 1);
    }
    if (auto V = smart_cast<CSE_ALifeAnomalousZone*>(&Entity))
    {
        Number("offline interactive radius", V->m_offline_interactive_radius, Field::Decimal, 0.f, 100.f, 0.01);
        Number("ALife\\Artefact spawn places count", V->m_artefact_spawn_count, Field::Integer, 32, 256, 1);
        Flag("ALife\\Visible for AI", V->m_flags, CSE_ALifeAnomalousZone::flVisibleForAI);
    }
    if (auto V = smart_cast<CSE_ALifeZoneVisual*>(&Entity))
    {
        String("Attack animation", V->attack_animation, Field::Animation, (Entity.visual() ? *Entity.visual()->visual_name : nullptr), 1);
    }
    if (auto V = smart_cast<CSE_ALifeCreatureAbstract*>(&Entity))
    {
        Number("Team", V->s_team, Field::Integer, 0, 64, 1);
        Number("Squad", V->s_squad, Field::Integer, 0, 64, 1);
        Number("Group", V->s_group, Field::Integer, 0, 64, 1);
#if XR_SDK_ENTITY_EDITION == 1
        Number("Personal\\Health", V->fHealth, Field::Decimal, 0, 2, 0.01);
#else
        float Health = V->get_health();
        Number("Personal\\Health", Health, Field::Decimal, 0, 2, 0.01);
        if (Health != V->get_health())
            V->set_health(Health);
#endif
    }
    if (auto V = smart_cast<CSE_ALifeMonsterAbstract*>(&Entity))
    {
        Flag("ALife\\No move in offline", V->m_flags, CSE_ALifeMonsterAbstract::flOfflineNoMove);
        Flag("Use smart terrain tasks", V->m_flags, CSE_ALifeMonsterAbstract::flUseSmartTerrains);
        if (pSettings->line_exist(V->s_name, "SpaceRestrictionSection"))
            String("out space restrictions", V->m_out_space_restrictors, Field::Restriction, pSettings->r_string(V->s_name, "SpaceRestrictionSection"), 16);
        if (pSettings->line_exist(V->s_name, "SpaceRestrictionSection"))
            String("in space restrictions", V->m_in_space_restrictors, Field::Restriction, pSettings->r_string(V->s_name, "SpaceRestrictionSection"), 16);
    }
#if XR_SDK_ENTITY_EDITION == 2 || XR_SDK_ENTITY_EDITION == 3
    if (auto V = smart_cast<CSE_ALifeMonsterRat*>(&Entity))
    {
        Number("Personal\\Field of view", V->fEyeFov, Field::Decimal, 0, 170, 10);
        Number("Personal\\Eye range", V->fEyeRange, Field::Decimal, 0, 300, 10);
        Number("Personal\\Minimum speed", V->fMinSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Maximum speed", V->fMaxSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Attack speed", V->fAttackSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Pursuit distance", V->fMaxPursuitRadius, Field::Decimal, 0, 300, 10);
        Number("Personal\\Home distance", V->fMaxHomeRadius, Field::Decimal, 0, 300, 10);
        Number("Morale\\Success attack quant", V->fMoraleSuccessAttackQuant, Field::Decimal, -100, 100, 5);
        Number("Morale\\Death quant", V->fMoraleDeathQuant, Field::Decimal, -100, 100, 5);
        Number("Morale\\Fear quant", V->fMoraleFearQuant, Field::Decimal, -100, 100, 5);
        Number("Morale\\Restore quant", V->fMoraleRestoreQuant, Field::Decimal, -100, 100, 5);
        Number("Morale\\Restore time interval", V->u16MoraleRestoreTimeInterval, Field::Integer, 0, 65535, 500);
        Number("Morale\\Minimum value", V->fMoraleMinValue, Field::Decimal, -100, 100, 5);
        Number("Morale\\Maximum value", V->fMoraleMaxValue, Field::Decimal, -100, 100, 5);
        Number("Morale\\Normal value", V->fMoraleNormalValue, Field::Decimal, -100, 100, 5);
        Number("Attack\\Hit power", V->fHitPower, Field::Decimal, 0, 200, 5);
        Number("Attack\\Hit interval", V->u16HitInterval, Field::Integer, 0, 65535, 500);
        Number("Attack\\Distance", V->fAttackDistance, Field::Decimal, 0, 300, 10);
        Number("Attack\\Maximum angle", V->fAttackAngle, Field::Decimal, 0, 180, 10);
        Number("Attack\\Success probability", V->fAttackSuccessProbability, Field::Decimal, 0, 100, 1);
    }
#endif
    if (auto V = smart_cast<CSE_ALifeMonsterZombie*>(&Entity))
    {
        Number("Personal\\Field of view", V->fEyeFov, Field::Decimal, 0, 170, 10);
        Number("Personal\\Eye range", V->fEyeRange, Field::Decimal, 0, 300, 10);
        Number("Personal\\Minimum speed", V->fMinSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Maximum speed", V->fMaxSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Attack speed", V->fAttackSpeed, Field::Decimal, 0, 10, 0.1f);
        Number("Personal\\Pursuit distance", V->fMaxPursuitRadius, Field::Decimal, 0, 300, 10);
        Number("Personal\\Home distance", V->fMaxHomeRadius, Field::Decimal, 0, 300, 10);
        Number("Attack\\Hit power", V->fHitPower, Field::Decimal, 0, 200, 5);
        Number("Attack\\Hit interval", V->u16HitInterval, Field::Integer, 0, 65535, 500);
        Number("Attack\\Distance", V->fAttackDistance, Field::Decimal, 0, 300, 10);
        Number("Attack\\Maximum angle", V->fAttackAngle, Field::Decimal, 0, 100, 1);
    }
    if (auto V = smart_cast<CSE_ALifeHumanAbstract*>(&Entity))
    {
        Flag("Group behaviour", V->m_flags, CSE_ALifeHumanAbstract::flGroupBehaviour);
    }
#if XR_SDK_ENTITY_EDITION >= 2
    if (auto V = smart_cast<CSE_SmartCover*>(&Entity))
    {
        Number("hold position time", V->m_hold_position_time, Field::Decimal, 0, 60, 0.01);
        CoverDescription(*V);
        Number("enter min enemy distance", V->m_enter_min_enemy_distance, Field::Decimal, 0, 100, 0.01);
        Number("exit min enemy distance", V->m_exit_min_enemy_distance, Field::Decimal, 0, 100, 0.01);
        Number("is combat cover", V->m_is_combat_cover, Field::Boolean, 0, 1, 1);
#if XR_SDK_ENTITY_EDITION == 3
        Number("can fire", V->m_can_fire, Field::Boolean, 0, 1, 1);
#endif
    }
#endif
    if (auto V = smart_cast<CSE_ALifeTraderAbstract*>(&Entity))
    {
        Number("Money", V->m_dwMoney, Field::Integer, 0, u32(-1), 1);
        Flag("Trader\\Infinite ammo", V->m_trader_flags, CSE_ALifeTraderAbstract::eTraderFlagInfiniteAmmo);
        if (!CCharacterInfo::Items())
            CCharacterInfo::InitInternal();
        xr_vector<LPCSTR> Profiles;
        for (const auto& Entry : *CCharacterInfo::Items())
            Profiles.push_back(*Entry.id);
        if (List("npc profile", V->m_sCharacterProfile, Profiles))
            V->m_SpecificCharacter = nullptr;
    }
    if (auto V = smart_cast<CSE_ALifeGroupAbstract*>(&Entity))
    {
        Number("ALife\\Count", V->m_wCount, Field::Integer, 0, 0xff, 1);
    }
    if (auto V = smart_cast<CSE_ALifeObjectPhysic*>(&Entity))
    {
        Number("Type", V->type, Field::PhysicsType, 0, 3, 1);
        Number("Mass", V->mass, Field::Decimal, 0.1f, 10000.f, 0.01);
        Flag("Active", V->_flags, CSE_ALifeObjectPhysic::flActive);
        String("Model\\Fixed bones", V->fixed_bones, Field::Bones, (Entity.visual() ? *Entity.visual()->visual_name : nullptr), 8);
    }
    if (auto V = smart_cast<CSE_ALifeObjectHangingLamp*>(&Entity))
    {
        Flag("Flags\\Physic", V->flags, CSE_ALifeObjectHangingLamp::flPhysic);
        Flag("Flags\\Cast Shadow", V->flags, CSE_ALifeObjectHangingLamp::flCastShadow);
        Flag("Flags\\Allow R1", V->flags, CSE_ALifeObjectHangingLamp::flR1);
        Flag("Flags\\Allow R2", V->flags, CSE_ALifeObjectHangingLamp::flR2);
        Flag("Flags\\Allow Ambient", V->flags, CSE_ALifeObjectHangingLamp::flPointAmbient);
        Flag("Light\\Type", V->flags, CSE_ALifeObjectHangingLamp::flTypeSpot);
        Number("Light\\Main\\Color", V->color, Field::Color, 0, u32(-1), 1);
        Number("Light\\Main\\Brightness", V->brightness, Field::Decimal, 0.1f, 5.f, 0.01);
        String("Light\\Main\\Color Animator", V->color_animator, Field::LightAnimation, nullptr, 1);
        Number("Light\\Main\\Range", V->range, Field::Decimal, 0.1f, 1000.f, 0.01);
        Number("Light\\Main\\Virtual Size", V->m_virtual_size, Field::Decimal, 0.f, 100.f, 0.01);
        String("Light\\Main\\Texture", V->light_texture, Field::Texture, "lights", 1);
        String("Light\\Main\\Bone", V->light_main_bone, Field::Bones, (Entity.visual() ? *Entity.visual()->visual_name : nullptr), 1);
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flTypeSpot))
            Number("Light\\Main\\Cone Angle", V->spot_cone_angle, Field::Angle, deg2rad(1.f), deg2rad(120.f), 0.01);
#if XR_SDK_ENTITY_EDITION == 2 || XR_SDK_ENTITY_EDITION == 3
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flTypeSpot))
            Flag("Flags\\Volumetric", V->flags, CSE_ALifeObjectHangingLamp::flVolumetric);
#endif
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flPointAmbient))
            Number("Light\\Ambient\\Radius", V->m_ambient_radius, Field::Decimal, 0.f, 1000.f, 0.01);
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flPointAmbient))
            Number("Light\\Ambient\\Power", V->m_ambient_power, Field::Decimal, 0, 1, 0.01);
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flPointAmbient))
            String("Light\\Ambient\\Texture", V->m_ambient_texture, Field::Texture, "lights", 1);
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flPointAmbient))
            String("Light\\Ambient\\Bone", V->light_ambient_bone, Field::Bones, (Entity.visual() ? *Entity.visual()->visual_name : nullptr), 1);
#if XR_SDK_ENTITY_EDITION == 2 || XR_SDK_ENTITY_EDITION == 3
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flVolumetric))
            Number("Light\\Volumetric\\Quality", V->m_volumetric_quality, Field::Decimal, 0.f, 1.f, 0.01);
#endif
#if XR_SDK_ENTITY_EDITION == 2 || XR_SDK_ENTITY_EDITION == 3
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flVolumetric))
            Number("Light\\Volumetric\\Intensity", V->m_volumetric_intensity, Field::Decimal, 0.f, 10.f, 0.01);
#endif
#if XR_SDK_ENTITY_EDITION == 2 || XR_SDK_ENTITY_EDITION == 3
        if (V->flags.is(CSE_ALifeObjectHangingLamp::flVolumetric))
            Number("Light\\Volumetric\\Distance", V->m_volumetric_distance, Field::Decimal, 0.f, 1.f, 0.01);
#endif
        String("Model\\Fixed bones", V->fixed_bones, Field::Bones, (Entity.visual() ? *Entity.visual()->visual_name : nullptr), 8);
        Number("Glow\\Radius", V->glow_radius, Field::Decimal, 0.01f, 100.f, 0.01);
        String("Glow\\Texture", V->glow_texture, Field::Texture, "glow", 1);
        Number("Game\\Health", V->m_health, Field::Decimal, 0.f, 100.f, 0.01);
    }
    if (auto V = smart_cast<CSE_ALifeHelicopter*>(&Entity))
    {
        String("Engine Sound", V->engine_sound, Field::Sound, nullptr, 1);
    }
    if (auto V = smart_cast<CSE_ALifeCar*>(&Entity))
    {
        Number("Health", V->health, Field::Decimal, 0.f, 1.0f, 0.01);
    }
    if (auto V = smart_cast<CSE_ALifeObjectBreakable*>(&Entity))
    {
        Number("Health", V->m_health, Field::Decimal, 0.f, 100.f, 0.01);
    }
    if (auto V = smart_cast<CSE_ALifeTeamBaseZone*>(&Entity))
    {
        Number("team", V->m_team, Field::Integer, 0, 16, 1);
    }
}

