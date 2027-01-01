// Roman-n/HybridXRay e9e52c53, LevelEditor/AI/patrol_path_storage.cpp and xrAI/patrol_path_storage.cpp
////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_storage.cpp
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path storage
////////////////////////////////////////////////////////////////////////////

#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Scene/Scene.h"
#include "../Editor/Entry/WayPoint/WayPoint.h"
#include "patrol_path_storage.h"
#include "patrol_path.h"
#include "patrol_point.h"

CPatrolPathStorage::~CPatrolPathStorage()
{
    delete_data(m_registry);
}

bool CPatrolPathStorage::load_editor(const ILevelGraph* level_graph, const IGameLevelCrossTable* cross,
                                      const IGameGraph* game_graph, const xr_list<CCustomObject*>& Objects)
{
    xr_set<shared_str> Names;
    for (auto Obj : Objects)
    {
        auto Way = dynamic_cast<CWayObject*>(Obj);
        if (!Way || !Way->GetName() || !*Way->GetName())
            return false;
        const shared_str Name = Way->GetName();
        if (m_registry.find(Name) != m_registry.end() || !Names.insert(Name).second)
        {
            Msg("! Duplicated patrol path found: %s", *Name);
            return false;
        }
    }
    for (auto Obj : Objects)
    {
        auto Way = static_cast<CWayObject*>(Obj);
        shared_str Name = Way->GetName();
        m_registry.insert(std::make_pair(Name, &xr_new<CPatrolPath>(Name)->load_editor(level_graph, cross, game_graph, Way)));
    }
    return true;
}

bool CPatrolPathStorage::load_raw(const ILevelGraph* level_graph, const IGameLevelCrossTable* cross, const IGameGraph* game_graph, IReader& stream)
{
    IReader* chunk = stream.open_chunk(WAY_PATROLPATH_CHUNK);
    if (!chunk)
        return true;
    bool Valid = true;
    u32 Id;
    for (IReader* Path = chunk->open_chunk_iterator(Id); Path; Path = chunk->open_chunk_iterator(Id, Path))
    {
        const u32 VersionSize = Path->find_chunk(WAYOBJECT_CHUNK_VERSION);
        if (VersionSize != sizeof(u16) || Path->r_u16() != WAYOBJECT_VERSION)
            Valid = false;
        const auto NameSize = Path->find_chunk(WAYOBJECT_CHUNK_NAME);
        if (!NameSize || !memchr(Path->pointer(), 0, NameSize))
            Valid = false;
        shared_str Name;
        if (Valid)
        {
            Path->r_stringZ(Name);
            Valid = Name.size() && m_registry.find(Name) == m_registry.end();
        }
        if (!Valid)
        {
            Msg("! SDK spawn: invalid or duplicate patrol path %s", Name.size() ? *Name : "");
            Path->close();
            break;
        }
        auto Route = xr_new<CPatrolPath>(Name);
        if (!Route->load_raw(level_graph, cross, game_graph, *Path))
        {
            Msg("! SDK spawn: invalid patrol points or links in %s", *Name);
            xr_delete(Route);
            Path->close();
            Valid = false;
            break;
        }
        m_registry.insert(std::make_pair(Name, Route));
    }
    chunk->close();
    return Valid;
}

void CPatrolPathStorage::load(IReader& stream)
{
    IReader* chunk;

    chunk    = stream.open_chunk(0);
    u32 size = chunk->r_u32();
    chunk->close();

    delete_data(m_registry);

    PATROL_REGISTRY::value_type pair;

    chunk = stream.open_chunk(1);
    for (u32 i = 0; i < size; ++i)
    {
        IReader* chunk1;
        chunk1 = chunk->open_chunk(i);

        IReader* chunk2;
        chunk2 = chunk1->open_chunk(0);
        load_data(pair.first, *chunk2);
        chunk2->close();

        chunk2 = chunk1->open_chunk(1);
        pair.second = nullptr;
        load_data(pair.second, *chunk2);
        chunk2->close();

        chunk1->close();

        const_iterator I = m_registry.find(pair.first);
        VERIFY3(I == m_registry.end(), "Duplicated patrol path found ", *pair.first);

#ifdef DEBUG
        pair.second->name(pair.first);
#endif

        m_registry.insert(pair);
    }

    chunk->close();
}

void CPatrolPathStorage::save(IWriter& stream)
{
    stream.open_chunk(0);
    stream.w_u32(m_registry.size());
    stream.close_chunk();

    stream.open_chunk(1);

    PATROL_REGISTRY::iterator I = m_registry.begin();
    PATROL_REGISTRY::iterator E = m_registry.end();
    for (int i = 0; I != E; ++I, ++i)
    {
        stream.open_chunk(i);

        stream.open_chunk(0);
        save_data((*I).first, stream);
        stream.close_chunk();

        stream.open_chunk(1);
        save_data((*I).second, stream);
        stream.close_chunk();

        stream.close_chunk();
    }

    stream.close_chunk();
}
