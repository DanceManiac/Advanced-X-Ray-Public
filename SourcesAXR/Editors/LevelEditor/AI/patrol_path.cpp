// Roman-n/HybridXRay e9e52c53, LevelEditor/AI/patrol_path.cpp
////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path.cpp
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path
////////////////////////////////////////////////////////////////////////////

#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Scene/Scene.h"
#include "../Editor/Entry/WayPoint/WayPoint.h"
#include "patrol_path.h"


CPatrolPath::CPatrolPath(shared_str name)
{
#ifdef DEBUG
    m_name = name;
#endif
}

bool CPatrolPath::load_raw(const ILevelGraph* level_graph, const IGameLevelCrossTable* cross, const IGameGraph* game_graph, IReader& stream)
{
    const u32 PointsSize = stream.find_chunk(WAYOBJECT_CHUNK_POINTS);
    if (PointsSize < sizeof(u16))
        return false;
    const u32 PointsEnd = stream.tell() + PointsSize;
    const u16 PointCount = stream.r_u16();
    for (u32 I = 0; I < PointCount; ++I)
    {
        constexpr size_t FixedSize = sizeof(Fvector) + sizeof(u32);
        const u32 Remaining = PointsEnd - stream.tell();
        const auto Point = static_cast<const u8*>(stream.pointer());
        if (Remaining <= FixedSize || !memchr(Point + FixedSize, 0, Remaining - FixedSize))
            return false;
        Fvector Position;
        CopyMemory(&Position, Point, sizeof(Position));
        if (!_valid(Position))
            return false;
        add_vertex(CPatrolPoint(this).load_raw(level_graph, cross, game_graph, stream), I);
    }
    if (u32(stream.tell()) != PointsEnd)
        return false;
    const u32 LinksSize = stream.find_chunk(WAYOBJECT_CHUNK_LINKS);
    if (LinksSize < sizeof(u16))
        return false;
    const u16 LinkCount = stream.r_u16();
    if (LinksSize != sizeof(u16) + LinkCount * (2 * sizeof(u16) + sizeof(float)))
        return false;
    for (u32 I = 0; I < LinkCount; ++I)
    {
        const u16 From = stream.r_u16();
        const u16 To = stream.r_u16();
        const float Probability = stream.r_float();
        if (From >= PointCount || To >= PointCount || !_valid(Probability) || edge(From, To))
            return false;
        add_edge(From, To, Probability);
    }
    return true;
}

CPatrolPath::~CPatrolPath() {}

CPatrolPath& CPatrolPath::load_editor(const ILevelGraph* level_graph, const IGameLevelCrossTable* cross, const IGameGraph* game_graph, CWayObject* object)
{
    u32 vertex_count = object->m_WayPoints.size();
    int l_cnt        = 0;
    for (u32 i = 0; i < vertex_count; ++i)
    {
        add_vertex(CPatrolPoint(this).load_editor(level_graph, cross, game_graph, object, i), i);
    }

    for (auto it = object->m_WayPoints.begin(); it != object->m_WayPoints.end(); it++)
    {
        CWayPoint* W    = *it;
        int        from = it - object->m_WayPoints.begin();
        for (WPLIt l_it = W->m_Links.begin(); l_it != W->m_Links.end(); l_it++)
        {
            WPIt to = std::find(object->m_WayPoints.begin(), object->m_WayPoints.end(), (*l_it)->way_point);
            R_ASSERT(to != object->m_WayPoints.end());
            u16   vertex0     = (u16)from;
            u16   vertex1     = (u16)(to - object->m_WayPoints.begin());
            float probability = (*l_it)->probability;
            add_edge(vertex0, vertex1, probability);
        }
    }
    return (*this);
}

#ifdef DEBUG
void CPatrolPath::load(IReader& stream)
{
    inherited::load(stream);
    vertex_iterator I = vertices().begin();
    vertex_iterator E = vertices().end();
    for (; I != E; ++I)
        (*I).second->data().path(this);
}
#endif
