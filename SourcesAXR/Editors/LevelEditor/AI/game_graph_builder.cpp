////////////////////////////////////////////////////////////////////////////
//	Module 		: game_graph_builder.cpp
//	Created 	: 14.12.2005
//  Modified 	: 14.12.2005
//	Author		: Dmitriy Iassenev
//	Description : Game graph builder
////////////////////////////////////////////////////////////////////////////

#include <random>
#include "game_graph_builder.h"
#pragma push_macro("THROW2")
#ifndef THROW2
#define THROW2 VERIFY2
#endif
#include "graph_engine_editor.h"
#pragma pop_macro("THROW2")

bool CGameGraphEditor::build(CLevelGraphEditor& Level, const xr_vector<SGraphPoint>& Points,
    const shared_str& Name, bool SoC)
{
    CGameGraphBuilder Builder;
    return Builder.build_graph(Level, Points, Name, SoC, *this);
}

CGameGraphBuilder::CGameGraphBuilder()
{
    m_level_graph = 0;
    m_graph       = 0;
    m_cross_table = 0;
}

CGameGraphBuilder::~CGameGraphBuilder()
{
    Msg("- Freeing resources");
    xr_delete(m_graph);
    xr_delete(m_cross_table);
}

void CGameGraphBuilder::create_graph()
{
    xr_delete(m_graph);
    m_graph      = xr_new<graph_type>();

    GUID Id;
    m_Failed = FAILED(CoCreateGuid(&Id));
    if (!m_Failed)
        CopyMemory(&m_graph_guid, &Id, sizeof(Id));
}

void CGameGraphBuilder::load_graph_point(const SGraphPoint& Point)
{
    vertex_type vertex = {};
    vertex.tLocalPoint = Point.Position;
    // check for duplicate graph point positions
    {
        graph_type::const_vertex_iterator I = graph().vertices().begin();
        graph_type::const_vertex_iterator E = graph().vertices().end();
        for (; I != E; ++I)
        {
            if ((*I).second->data().tLocalPoint.distance_to_sqr(vertex.tLocalPoint) < EPS_L)
            {
                Msg("! removing graph point [%s][%f][%f][%f] because it is too close to the another graph point", *Point.Name, VPUSH(Point.Position));
                return;
            }
        }
    }

    vertex.tGlobalPoint = Point.Position;
    const u32 NodeID = level_graph().valid_vertex_position(vertex.tLocalPoint) ? level_graph().vertex_id(vertex.tLocalPoint) : u32(-1);
    if (!level_graph().valid_vertex_id(NodeID))
    {
        Msg("! removing graph point [%s][%f][%f][%f] because it is outside of the AI map", *Point.Name, VPUSH(Point.Position));
        return;
    }

    {
        graph_type::const_vertex_iterator I = graph().vertices().begin();
        graph_type::const_vertex_iterator E = graph().vertices().end();
        for (; I != E; ++I)
        {
            if ((*I).second->data().tNodeID == NodeID)
            {
                Msg("! removing graph point [%s][%f][%f][%f] because it has the same AI node as another graph point", *Point.Name, VPUSH(Point.Position));
                return;
            }
        }
    }

    vertex.tNodeID = NodeID;
    vertex.tNeighbourCount = 0;
    Memory.mem_copy(vertex.tVertexTypes, Point.Locations, GameGraph::LOCATION_TYPE_COUNT * sizeof(GameGraph::_LOCATION_ID));
    vertex.tLevelID         = 0;
    vertex.tDeathPointCount = 0;
    vertex.dwPointOffset    = 0;

    graph().add_vertex(vertex, graph().vertices().size());
}

template<typename T> IC bool sort_predicate_less(const T& first, const T& second)
{
    return (first.first < second.first);
}

template<typename T> IC bool sort_predicate_greater(const T& first, const T& second)
{
    return (first.first > second.first);
}

void CGameGraphBuilder::mark_vertices(u32 level_vertex_id)
{
    ILevelGraph::const_iterator I, E;
    m_mark_stack.reserve(8192);
    m_mark_stack.push_back(level_vertex_id);

    for (; !m_mark_stack.empty();)
    {
        level_vertex_id = m_mark_stack.back();
        m_mark_stack.resize(m_mark_stack.size() - 1);
        ILevelGraph::CVertex* node = level_graph().vertex(level_vertex_id);
        level_graph().begin(level_vertex_id, I, E);
        m_marks[level_vertex_id] = true;
        for (; I != E; ++I)
        {
            u32 next_level_vertex_id = node->link(I);
            if (!level_graph().valid_vertex_id(next_level_vertex_id))
                continue;

            if (!m_marks[next_level_vertex_id])
                m_mark_stack.push_back(next_level_vertex_id);
        }
    }
}

void CGameGraphBuilder::fill_marks()
{
    m_marks.assign(level_graph().header().vertex_count(), false);
    graph_type::const_vertex_iterator I = graph().vertices().begin();
    graph_type::const_vertex_iterator E = graph().vertices().end();
    for (; I != E; ++I)
        mark_vertices((*I).second->data().level_vertex_id());
    m_marks.flip();
}

void CGameGraphBuilder::fill_distances()
{
    // Only the nearest graph point's distance is queried by the editor.
    m_distances.assign(level_graph().header().vertex_count(), u32(-1));
}

void CGameGraphBuilder::recursive_update(const u32& game_vertex_id)
{
    u32             level_vertex_id                          = graph().vertex(game_vertex_id)->data().level_vertex_id();
    xr_vector<u32>& distances = m_distances;

    m_current_fringe.reserve(distances.size());
    m_next_fringe.reserve(distances.size());
    m_current_fringe.clear();
    m_next_fringe.clear();
    m_current_fringe.push_back(level_vertex_id);
    u32 curr_dist    = 0;
    u32 total_count  = 0;

    for (; !m_current_fringe.empty();)
    {
        xr_vector<u32>::iterator I = m_current_fringe.begin();
        xr_vector<u32>::iterator E = m_current_fringe.end();
        for (; I != E; ++I)
        {
            u32* result = &m_results[*I];
            VERIFY(curr_dist < distances[*I]);
            *result       = game_vertex_id;

            distances[*I] = curr_dist;
            ILevelGraph::const_iterator i, e;
            ILevelGraph::CVertex*       node = level_graph().vertex(*I);
            level_graph().begin(*I, i, e);
            for (; i != e; ++i)
            {
                u32 dwNexNodeID = node->link(i);
                if (!level_graph().valid_vertex_id(dwNexNodeID))
                    continue;

                if (m_marks[dwNexNodeID])
                    continue;

                if (distances[dwNexNodeID] <= curr_dist)
                    continue;

                if (distances[dwNexNodeID] <= (curr_dist + 1))
                    continue;

                m_next_fringe.push_back(dwNexNodeID);
                m_marks[dwNexNodeID] = true;
            }
        }

        I = m_current_fringe.begin();
        E = m_current_fringe.end();
        for (; I != E; ++I)
            m_marks[*I] = false;

        total_count += m_current_fringe.size();
        m_current_fringe = m_next_fringe;
        m_next_fringe.clear();
        ++curr_dist;
    }
}

void CGameGraphBuilder::iterate_distances()
{
    m_results.assign(level_graph().header().vertex_count(), 0);

    for (int i = 0, n = (int)graph().vertices().size(); i < n; ++i)
    {
        recursive_update(i);
    }
}

void CGameGraphBuilder::build_cross_table()
{
    Msg("# Building cross table");

    fill_marks();

    fill_distances();

    iterate_distances();

    IGameLevelCrossTable::CHeader tCrossTableHeader;
    tCrossTableHeader.dwVersion = m_SoC ? 8 : XRAI_CURRENT_VERSION;
    tCrossTableHeader.dwNodeCount       = level_graph().header().vertex_count();
    tCrossTableHeader.dwGraphPointCount = graph().header().vertex_count();
    tCrossTableHeader.m_level_guid      = level_graph().header().guid();
    tCrossTableHeader.m_game_guid       = m_graph_guid;
    xr_delete(m_cross_table);
    CGameLevelCrossTableEditor* cross_table = xr_new<CGameLevelCrossTableEditor>();
    cross_table->realloc(tCrossTableHeader);
    m_cross_table = cross_table;
    for (int i = 0, n = level_graph().header().vertex_count(); i < n; i++)
    {
        IGameLevelCrossTable::CCell& tCrossTableCell = cross_table->vertex(i);
        tCrossTableCell.tGraphIndex                  = (GameGraph::_GRAPH_ID)m_results[i];
        VERIFY(graph().header().vertex_count() > tCrossTableCell.tGraphIndex);
        tCrossTableCell.fDistance = float(m_distances[i]) * level_graph().header().cell_size();
    }
}

void CGameGraphBuilder::fill_neighbours(const u32& game_vertex_id)
{
    m_marks.assign(level_graph().header().vertex_count(), false);
    m_current_fringe.clear();

    u32                         level_vertex_id = graph().vertex(game_vertex_id)->data().level_vertex_id();

    ILevelGraph::const_iterator I, E;
    m_mark_stack.reserve(8192);
    m_mark_stack.push_back(level_vertex_id);

    for (; !m_mark_stack.empty();)
    {
        level_vertex_id = m_mark_stack.back();
        m_mark_stack.resize(m_mark_stack.size() - 1);
        ILevelGraph::CVertex* node = level_graph().vertex(level_vertex_id);
        level_graph().begin(level_vertex_id, I, E);
        m_marks[level_vertex_id] = true;
        for (; I != E; ++I)
        {
            u32 next_level_vertex_id = node->link(I);
            if (!level_graph().valid_vertex_id(next_level_vertex_id))
                continue;

            if (m_marks[next_level_vertex_id])
                continue;

            GameGraph::_GRAPH_ID next_game_vertex_id = cross().vertex(next_level_vertex_id).game_vertex_id();
            VERIFY(next_game_vertex_id < graph().vertices().size());
            if (next_game_vertex_id != (GameGraph::_GRAPH_ID)game_vertex_id)
            {
                if (std::find(m_current_fringe.begin(), m_current_fringe.end(), next_game_vertex_id) == m_current_fringe.end())
                    m_current_fringe.push_back(next_game_vertex_id);
                continue;
            }

            m_mark_stack.push_back(next_level_vertex_id);
        }
    }
}

float CGameGraphBuilder::path_distance(const u32& game_vertex_id0, const u32& game_vertex_id1)
{
    // return
    // (graph().vertex(game_vertex_id0)->data().level_point().distance_to(graph().vertex(game_vertex_id1)->data().level_point()));

    graph_type::CVertex&                          vertex0 = *graph().vertex(game_vertex_id0);
    graph_type::CVertex&                          vertex1 = *graph().vertex(game_vertex_id1);

    typedef GraphEngineSpace::CStraightLineParams CStraightLineParams;
    CStraightLineParams                           parameters(vertex0.data().level_point(), vertex1.data().level_point());

    float                                         pure_distance = vertex0.data().level_point().distance_to_xz(vertex1.data().level_point());
    // float pure_distance = vertex0.data().level_point().distance_to(vertex1.data().level_point());
    if (pure_distance >= parameters.max_range)
    {
        m_Failed = true;
        return flt_max;
    }

    u32 level_vertex_id = level_graph().check_position_in_direction(vertex0.data().level_vertex_id(), vertex0.data().level_point(), vertex1.data().level_point());
    if (level_graph().valid_vertex_id(level_vertex_id))
        return (pure_distance);

    bool successfull = m_graph_engine->search(level_graph(), vertex0.data().level_vertex_id(), vertex1.data().level_vertex_id(), &m_path, parameters);

    if (successfull)
        return (parameters.m_distance);

    Msg("& Cannot build path from [%d] to [%d]", game_vertex_id0, game_vertex_id1);
    Msg("& Cannot build path from [%f][%f][%f] to [%f][%f][%f]", VPUSH(vertex0.data().level_point()), VPUSH(vertex1.data().level_point()));
    m_Failed = true;
    return (flt_max);
}

void CGameGraphBuilder::generate_edges(const u32& game_vertex_id)
{
    graph_type::CVertex*           vertex = graph().vertex(game_vertex_id);

    xr_vector<u32>::const_iterator I      = m_current_fringe.begin();
    xr_vector<u32>::const_iterator E      = m_current_fringe.end();
    for (; I != E; ++I)
    {
        VERIFY(!vertex->edge(*I));
        float distance = path_distance(game_vertex_id, *I);
        if (!m_Failed)
            graph().add_edge(game_vertex_id, *I, distance);
    }
}

void CGameGraphBuilder::generate_edges()
{
    Msg("# Generating edges");

    graph_type::const_vertex_iterator I = graph().vertices().begin();
    graph_type::const_vertex_iterator E = graph().vertices().end();
    for (; I != E; ++I)
    {
        fill_neighbours((*I).second->vertex_id());
        generate_edges((*I).second->vertex_id());
    }

    Msg("+ %d edges built", graph().edge_count());
}

void CGameGraphBuilder::connectivity_check()
{
    Msg("# Checking graph connectivity");
}

void CGameGraphBuilder::create_tripples()
{
    m_tripples.erase(m_tripples.begin(), m_tripples.end());
    graph_type::const_vertex_iterator I = graph().vertices().begin();
    graph_type::const_vertex_iterator E = graph().vertices().end();
    for (; I != E; ++I)
    {
        graph_type::const_iterator i = (*I).second->edges().begin();
        graph_type::const_iterator e = (*I).second->edges().end();
        for (; i != e; ++i)
        {
            if (((*i).vertex_id() < (*I).first) && graph().edge((*i).vertex_id(), (*I).first))
                continue;

            const graph_type::CEdge* edge = graph().vertex((*i).vertex_id())->edge((*I).first);

            m_tripples.push_back(std::make_pair(_min((*i).weight(), edge ? edge->weight() : (*i).weight()), std::make_pair((*I).first, (*i).vertex_id())));
        }
    }

    std::sort(m_tripples.begin(), m_tripples.end(), sort_predicate_greater<TRIPPLE>);
}

void CGameGraphBuilder::process_tripple(const TRIPPLE& tripple)
{
    const graph_type::CVertex& vertex0 = *graph().vertex(tripple.second.first);
    const graph_type::CVertex& vertex1 = *graph().vertex(tripple.second.second);

    graph_type::const_iterator I       = vertex0.edges().begin();
    graph_type::const_iterator E       = vertex0.edges().end();
    for (; I != E; ++I)
    {
        if ((*I).vertex_id() == tripple.second.second)
            continue;

        const graph_type::CEdge* edge;

        edge = vertex1.edge((*I).vertex_id());
        if (edge)
        {
            VERIFY(_min((*I).weight(), graph().edge((*I).vertex_id(), tripple.second.first) ? graph().edge((*I).vertex_id(), tripple.second.first)->weight() : (*I).weight()) <= tripple.first);
            VERIFY(_min(edge->weight(), graph().edge(edge->vertex_id(), tripple.second.second) ? graph().edge(edge->vertex_id(), tripple.second.second)->weight() : (*I).weight()) <= tripple.first);
            if (vertex0.edge(tripple.second.second))
                graph().remove_edge(tripple.second.first, tripple.second.second);
            if (vertex1.edge(tripple.second.first))
                graph().remove_edge(tripple.second.second, tripple.second.first);
            return;
        }

        edge = graph().vertex((*I).vertex_id())->edge(tripple.second.second);
        if (edge)
        {
            VERIFY(_min((*I).weight(), graph().edge((*I).vertex_id(), tripple.second.first) ? graph().edge((*I).vertex_id(), tripple.second.first)->weight() : (*I).weight()) <= tripple.first);
            VERIFY(edge->weight() <= tripple.first);
            if (vertex0.edge(tripple.second.second))
                graph().remove_edge(tripple.second.first, tripple.second.second);
            if (vertex1.edge(tripple.second.first))
                graph().remove_edge(tripple.second.second, tripple.second.first);
            return;
        }
    }
    return;
}

void CGameGraphBuilder::optimize_graph()
{
    Msg("# Optimizing graph");

    Msg("~ edges before optimization: %d", graph().edge_count());

    create_tripples();

    TRIPPLES::const_iterator I = m_tripples.begin();
    TRIPPLES::const_iterator E = m_tripples.end();
    for (; I != E; ++I)
        process_tripple(*I);

    Msg("~ edges after optimization: %d", graph().edge_count());
}

void CGameGraphBuilder::build_game_graph()
{
    Msg("# Building graph");

    CTimer timer;
    timer.Start();

    m_graph_engine = xr_new<CGraphEngineEditor>(level_graph().header().vertex_count());

    generate_edges();

    xr_delete(m_graph_engine);

    connectivity_check();

    optimize_graph();

}

// Roman-n/HybridXRay e9e52c53, xrAI/xr_graph_merge.cpp,
// CLevelGameGraph::vfGenerateDeathPoints and vfSaveVertices.
// Bucket the level nodes once instead of scanning the AI map for every vertex.
static bool GenerateDeathPoints(const ILevelGraph& Level, const IGameLevelCrossTable& Cross,
    IGameGraph::CHeader& Header, xr_vector<u8>& Counts, IGameGraph::LEVEL_POINT_VECTOR& Points)
{
    xr_vector<xr_vector<u32>> Groups(Header.m_vertex_count);
    for (u32 Node = 0; Node < Cross.header().level_vertex_count(); ++Node)
    {
        const auto& Cell = Cross.vertex(Node);
        if (Cell.game_vertex_id() >= Groups.size())
            return false;
        Groups[Cell.game_vertex_id()].push_back(Node);
    }

    // Keep repeated exports stable without changing the runtime random stream.
    std::mt19937 Generator(Cross.header().level_vertex_count());
    for (auto& Group : Groups)
    {
        if (Group.empty())
        {
            Msg("! No AI node belongs to game vertex %u", u32(Counts.size()));
            return false;
        }
        const auto Count = Group.size() > 10 ? std::min<u32>(255, u32(Group.size() / 10)) : Group.size();
        std::shuffle(Group.begin(), Group.end(), Generator);
        Counts.push_back(u8(Count));
        for (size_t I = 0; I < Count; ++I)
        {
            const auto Node = Group[I];
            IGameGraph::CLevelPoint Point;
            Point.tNodeID = Node;
            Point.tPoint = Level.vertex_position(Node);
            Point.fDistance = Cross.vertex(Node).distance();
            Points.push_back(Point);
        }
    }
    Header.m_death_point_count = u32(Points.size());
    return true;
}

bool CGameGraphBuilder::build_graph(CLevelGraphEditor& Level, const xr_vector<SGraphPoint>& Points,
    const shared_str& Name, bool SoC, CGameGraphEditor& Output)
{
    if (Level.empty() || !Name.size() || Points.empty() || Points.size() >= 65536)
        return false;
    m_SoC = SoC;
    m_level_graph = &Level;
    Msg("Building level game graph");

    create_graph();

    if (m_Failed)
        return false;

    for (const auto& Point : Points)
        if (_valid(Point.Position))
            load_graph_point(Point);

    if (graph().vertices().size() == 0)
    {
        Msg("! GameGraph points not found on level!");
        return false;
    }

    build_cross_table();

    build_game_graph();
    if (m_Failed)
        return false;
    for (const auto& Entry : graph().vertices())
        if (Entry.second->edges().size() > 255)
            return false;

    IGameGraph::CHeader GameGraphHeader;
    GameGraphHeader.m_version = m_SoC ? 8 : XRAI_CURRENT_VERSION;
    VERIFY(graph().vertices().size() < (u32(1) << (8 * sizeof(GameGraph::_GRAPH_ID))));
    GameGraphHeader.m_vertex_count = (GameGraph::_GRAPH_ID)graph().vertices().size();

    GameGraphHeader.m_edge_count        = u32(graph().edge_count());
    GameGraphHeader.m_death_point_count = 0;
    GameGraphHeader.m_guid              = m_graph_guid;

    IGameGraph::SLevel level;
    level.m_offset.set(0, 0, 0);
    level.m_id      = 0;
    level.m_name    = Name;
    level.m_section = "";
    level.m_guid    = level_graph().header().guid();
    GameGraphHeader.m_levels.clear();
    GameGraphHeader.m_levels.insert(std::make_pair(level.m_id, level));

    xr_vector<u8> PointCounts;
    IGameGraph::LEVEL_POINT_VECTOR PointsByVertex;
    if (!GenerateDeathPoints(Level, *m_cross_table, GameGraphHeader, PointCounts, PointsByVertex))
        return false;
    CGameGraphEditor* game_graph = &Output;
    game_graph->realloc(GameGraphHeader);
    u32 PointOffset = u32(GameGraphHeader.m_vertex_count * sizeof(IGameGraph::CVertex) +
        GameGraphHeader.m_edge_count * sizeof(IGameGraph::CEdge));
    CopyMemory(game_graph->edge(GameGraphHeader.m_edge_count), PointsByVertex.data(),
        PointsByVertex.size() * sizeof(IGameGraph::CLevelPoint));
    game_graph->set_cross_table(m_cross_table);
    m_cross_table = nullptr;

    {
        u32                               edge_offset = 0;
        size_t                            index       = 0;
        graph_type::const_vertex_iterator I           = graph().vertices().begin();
        graph_type::const_vertex_iterator E           = graph().vertices().end();
        for (; I != E; ++I)
        {
            IGameGraph::CVertex& vertex = (*I).second->data();

            VERIFY((*I).second->edges().size() < 256);
            vertex.tNeighbourCount       = (u8)(*I).second->edges().size();
            vertex.dwEdgeOffset          = edge_offset;
            vertex.tDeathPointCount      = PointCounts[index];
            vertex.dwPointOffset         = PointOffset;
            PointOffset += vertex.tDeathPointCount * sizeof(IGameGraph::CLevelPoint);
            *game_graph->vertex(index++) = vertex;
            edge_offset += vertex.tNeighbourCount * sizeof(IGameGraph::CEdge);
        }
    }
    size_t count_edges = 0;
    {
        graph_type::const_vertex_iterator I = graph().vertices().begin();
        graph_type::const_vertex_iterator E = graph().vertices().end();
        for (; I != E; ++I)
        {
            count_edges += (*I).second->edges().size();
        }
    }

    {
        size_t                            index = 0;
        graph_type::const_vertex_iterator I     = graph().vertices().begin();
        graph_type::const_vertex_iterator E     = graph().vertices().end();
        for (; I != E; ++I)
        {
            graph_type::const_iterator i = (*I).second->edges().begin();
            graph_type::const_iterator e = (*I).second->edges().end();
            for (; i != e; ++i)
            {
                auto& edge = *game_graph->edge(index++);
                VERIFY((*i).vertex_id() < (u32(1) << (8 * sizeof(GameGraph::_GRAPH_ID))));
                edge.m_vertex_id     = (GameGraph::_GRAPH_ID)(*i).vertex_id();
                edge.m_path_distance = (*i).weight();
            }
        }
    }

    Msg("+ Level graph is generated successfully");
    return true;
}

