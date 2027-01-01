// Run inside the actual profile DLL with the stock editor's Build Spawn command.
static bool CheckJoinedSpawn(const xr_string& Root, bool SoC)
{
    string_path Library;
    xr_sprintf(Library, "%s\\", Root.c_str());
    ScopedCheckPath Mount("$sdk_library$", Library);
    ScopedCheckPath Config("$sdk_configs$", Library);
    const auto Levels = Root + "\\levels\\";
    if (!CreateDirectoryA(Levels.c_str(), nullptr))
        return false;
    std::ofstream ConfigFile((Root + "\\game_levels.ltx").c_str());
    ConfigFile << "[levels]\nfirst\nsecond\n[first]\nname=west\nid=3\noffset=0,0,0\n"
        "[second]\nname=east\nid=7\noffset=50,0,0\n";
    ConfigFile.close();
    if (!ConfigFile)
        return false;
    for (u32 Side = 0; Side < 2; ++Side)
    {
        const auto Folder = Levels + (Side ? "east\\" : "west\\");
        if (!CreateDirectoryA(Folder.c_str(), nullptr))
            return false;
        SAINode Nodes[3];
        xr_vector<SAINode*> Inputs;
        for (u32 N = 0; N < 3; ++N)
        {
            Nodes[N].idx = N;
            Nodes[N].Pos.set(float(N), 0, 0);
            Nodes[N].Plane.n.set(0, 1, 0);
            Nodes[N].Plane.d = 0;
            Nodes[N].n1 = N ? &Nodes[N - 1] : nullptr;
            Nodes[N].n3 = N < 2 ? &Nodes[N + 1] : nullptr;
            Inputs.push_back(&Nodes[N]);
        }
        CLevelGraphEditor AI;
        CMemoryWriter Map, Entities;
        if (!AI.build(Inputs, 1.f) || !AI.save(Map, SoC) || !Map.save_to((Folder + "level.ai").c_str()))
            return false;
        const auto Emit = [&](u32 Index, LPCSTR Section, LPCSTR Name, float X)
        {
            xrSEFactoryManager E;
            const float Position[] = {X, 0, 0}, Rotation[] = {0, 0, 0};
            if (!E.CreateEntity(Section) || !E.SetName(Name) || !E.SetTransform(Position, Rotation))
                return false;
            if (!strcmp(Section, "graph_point"))
            {
                const u8 Types[] = {0, 0, 0, 0};
                if (!E.SetGraphPoint(Types, Side ? "first" : "second", Side ? "west_gate" : "east_gate"))
                    return false;
            }
            if (!strcmp(Section, "level_changer") && !E.SetLevelChange({"second", "east_gate", true}))
                return false;
            if (!strcmp(Name, "east_zone"))
            {
                float Radius;
                u16 Count;
                if (!E.GetArtefactZone(Radius, Count) ||
                    !E.SetClassField({"offline interactive radius", xrSDKClassField::Decimal, 5}) ||
                    !E.SetClassField({"ALife\\Artefact spawn places count", xrSDKClassField::Integer, 32}))
                    return false;
            }
            if (E.IsActor())
                E.SetPlayer(true);
            NET_Packet Packet;
            if (!E.Write(Packet, true))
                return false;
            Entities.w_chunk(Index, Packet.B.data, Packet.B.count);
            return true;
        };
        if (!Emit(0, "graph_point", Side ? "east_gate" : "west_gate", Side ? 2.f : 0.f) ||
            !Emit(1, Side ? "physic_object" : "actor", Side ? "east_prop" : "west_actor", 1.f) ||
            (!Side && !Emit(2, "level_changer", "crossing", 0.f)) ||
            (Side && !Emit(2, SoC ? "zone_mosquito_bald_weak" : "zone_mine_acidic_weak", "east_zone", 1.f)) ||
            !Entities.save_to((Folder + "level.spawn").c_str()))
            return false;
    }
    CLevelToolResources Build;
    if (!Build.Run(CLevelToolResources::BuildSpawn, "-all_levels", "joined"))
        return false;
    while (Build.IsCompilerRunning())
        Build.PollCompiler();
    if (Build.BuildResult() != ERROR_SUCCESS)
        return false;
    const auto Bytes = [](const xr_string& Name)
    {
        std::ifstream File(Name.c_str(), std::ios::binary);
        return std::vector<char>(std::istreambuf_iterator<char>(File), {});
    };
    const auto Data = Bytes(Root + "\\spawns\\joined.spawn");
    if (Data.size() < 44)
        return false;
    IReader Spawn(const_cast<char*>(Data.data()), int(Data.size()));
    if (Spawn.find_chunk(0) != 44 || Spawn.r_u32() != (SoC ? 8 : 10))
        return false;
    Spawn.advance(sizeof(xrGUID));
    xrGUID GraphID;
    Spawn.r(&GraphID, sizeof(GraphID));
    if (Spawn.r_u32() != 4 || Spawn.r_u32() != 2 || Spawn.find_chunk(2) < sizeof(u32) || Spawn.r_u32() != 3)
        return false;
    u32 GraphSize = Spawn.find_chunk(4);
    if (SoC != (GraphSize == 0))
        return false;
    const auto Separate = SoC ? Bytes(Root + "\\game.graph") : std::vector<char>();
    if (SoC && (Separate.empty() || Bytes(Levels + "west\\level.gct").empty() || Bytes(Levels + "east\\level.gct").empty()))
        return false;
    IReader Graph(SoC ? static_cast<void*>(const_cast<char*>(Separate.data())) : Spawn.pointer(),
        SoC ? int(Separate.size()) : int(GraphSize));
    GameGraph::CHeader H;
    H.load(&Graph);
    if (H.guid() != GraphID || H.vertex_count() != 2 || H.levels().size() != 2 || H.edge_count() != 2 ||
        H.levels().find(3) == H.levels().end() || H.levels().find(7) == H.levels().end())
        return false;
    const auto Nodes = static_cast<const GameGraph::CVertex*>(Graph.pointer());
    for (u32 N = 0; N < 2; ++N)
    {
        if (Nodes[N].level_id() != (N ? 7 : 3) || Nodes[N].edge_count() != 1)
            return false;
        const auto Edge = reinterpret_cast<const GameGraph::CEdge*>(static_cast<const u8*>(Graph.pointer()) + Nodes[N].edge_offset());
        if (Edge->vertex_id() != 1 - N || !fsimilar(Edge->distance(), 52.f))
            return false;
    }
    // The editor must reject a truncated waypoint without touching the published spawn.
    CMemoryWriter BadPath;
    BadPath.open_chunk(WAY_PATROLPATH_CHUNK);
    BadPath.open_chunk(0);
    BadPath.open_chunk(WAYOBJECT_CHUNK_VERSION);
    BadPath.w_u16(WAYOBJECT_VERSION);
    BadPath.close_chunk();
    BadPath.open_chunk(WAYOBJECT_CHUNK_NAME);
    BadPath.w_stringZ("broken");
    BadPath.close_chunk();
    BadPath.open_chunk(WAYOBJECT_CHUNK_POINTS);
    BadPath.w_u16(1);
    BadPath.w_float(0);
    BadPath.close_chunk();
    BadPath.close_chunk();
    BadPath.close_chunk();
    const auto PatrolFile = Levels + "east\\level.game";
    if (!BadPath.save_to(PatrolFile.c_str()) ||
        !Build.Run(CLevelToolResources::BuildSpawn, "-all_levels", "joined"))
        return false;
    while (Build.IsCompilerRunning())
        Build.PollCompiler();
    if (Build.BuildResult() == ERROR_SUCCESS || Data != Bytes(Root + "\\spawns\\joined.spawn") ||
        !DeleteFileA(PatrolFile.c_str()))
        return false;
    // A missing input must leave the last valid multi-file output intact.
    if (!DeleteFileA((Levels + "east\\level.ai").c_str()) ||
        !Build.Run(CLevelToolResources::BuildSpawn, "-all_levels", "joined"))
        return false;
    while (Build.IsCompilerRunning())
        Build.PollCompiler();
    return Build.BuildResult() != ERROR_SUCCESS && Data == Bytes(Root + "\\spawns\\joined.spawn") &&
        (!SoC || Separate == Bytes(Root + "\\game.graph"));
}

// Exercise lists populated by the active game and fields backed by the server object's Lua table.
static bool CheckSpawnChoices()
{
    struct Choice
    {
        LPCSTR Key;
        xr_string First;
        xr_string Hole;
        bool Enabled = false;
        static void __cdecl Read(void* Context, const xrSDKClassField& F)
        {
            auto& Value = *static_cast<Choice*>(Context);
            if (!strcmp(F.Key, Value.Key) && F.Select == xrSDKClassField::List && F.Count)
                Value.First = F.Options[0];
            if (Value.Hole.empty() && !strncmp(F.Key, "loopholes\\", 10))
            {
                Value.Hole = F.Key;
                Value.Enabled = F.Number != 0;
            }
        }
    };
    const auto Game = xrGameManager::GetGame();
    for (LPCSTR Section : {"stalker", "smart_cover"})
    {
        const bool Cover = !strcmp(Section, "smart_cover");
        if (Cover && Game == EGame::SHOC)
            continue;
        xrSEFactoryManager Source, Restored;
        if (!Source.CreateEntity(Section))
            return false;
        Choice Fields{Cover ? "description" : "npc profile"};
        Source.ClassFields(&Fields, Choice::Read);
        if (Fields.First.empty())
        {
            Msg("! SDK profile: empty choices for %s", Fields.Key);
            return false;
        }
        xrSDKClassField Selected{Fields.Key, xrSDKClassField::String};
        Selected.Text = Fields.First.c_str();
        if (!Source.SetClassField(Selected))
            return false;
        Selected.Text = "sdk_missing_choice";
        if (Source.SetClassField(Selected))
            return false;
        if (Cover && Game == EGame::COP)
        {
            Fields.Hole.clear();
            Source.ClassFields(&Fields, Choice::Read);
            if (Fields.Hole.empty() || !Fields.Enabled ||
                !Source.SetClassField({Fields.Hole.c_str(), xrSDKClassField::Boolean, 0}))
            {
                Msg("! SDK profile: unavailable loopholes for %s", Fields.First.c_str());
                return false;
            }
        }
        NET_Packet Packet;
        if (!Source.Write(Packet, true) || !Restored.CreateEntity(Section, &Packet))
            return false;
        struct Result { const Choice& Fields; bool Selected = false, Disabled = false; } Check{Fields};
        Restored.ClassFields(&Check, [](void* Context, const xrSDKClassField& F)
        {
            auto& Out = *static_cast<Result*>(Context);
            if (!strcmp(F.Key, Out.Fields.Key))
                Out.Selected = F.Text && Out.Fields.First == F.Text;
            if (!Out.Fields.Hole.empty() && Out.Fields.Hole == F.Key)
                Out.Disabled = F.Number == 0;
        });
        if (!Check.Selected || (!Fields.Hole.empty() && !Check.Disabled))
            return false;
        Msg("* SDK profile: %s %s restored from game packet", Section, Fields.Key);
    }
    return true;
}

static bool CheckNativeMultiLevel()
{
    string_path Base;
    FS.update_path(Base, "$local_root$", "");
    const auto Root = xr_string(Base) + make_string("spawn-check-%lu", GetCurrentProcessId()).c_str();
    if (!CreateDirectoryA(Root.c_str(), nullptr))
        return false;
    const bool Passed = CheckJoinedSpawn(Root, xrGameManager::GetGame() == EGame::SHOC);
    std::error_code Error;
    std::filesystem::remove_all(std::filesystem::path(Root.c_str()), Error);
    Msg("* SDK profile: two-level spawn, cross-level links and failed rebuild: %s", Passed && !Error ? "PASS" : "FAILED");
    return Passed && !Error;
}
