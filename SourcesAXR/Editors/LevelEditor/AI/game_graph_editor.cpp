// Roman-n/HybridXRay e9e52c53, LevelEditor/AI/game_graph_editor.cpp
#include "../../../xrCore/xrCore.h"
#include "game_graph_editor.h"

CGameGraphEditor::CGameGraphEditor()
{
    m_current_level_cross_table = nullptr;
    m_nodes                     = nullptr;
    m_edges                     = nullptr;
}

CGameGraphEditor::~CGameGraphEditor()
{
    xr_free(m_nodes);
    xr_delete(m_current_level_cross_table);
}

void CGameGraphEditor::set_current_level(u32 level_id)
{
    R_ASSERT(level_id == 0);
}

void CGameGraphEditor::realloc(const CHeader& new_header)
{
    m_header = new_header;
    // IGameGraph::begin_spawn resolves death_point_offset relative to m_nodes.
    const size_t VertexBytes = sizeof(CVertex) * new_header.m_vertex_count;
    const size_t Total = VertexBytes + sizeof(CEdge) * new_header.m_edge_count +
        sizeof(CLevelPoint) * new_header.m_death_point_count;
    m_nodes = static_cast<CVertex*>(xr_realloc(m_nodes, Total));
    m_edges = reinterpret_cast<BYTE*>(m_nodes) + VertexBytes;
    m_current_level_some_vertex_id = _GRAPH_ID(-1);
    m_enabled.assign(header().vertex_count(), true);
}

void CGameGraphEditor::clear()
{
    xr_free(m_nodes);
    xr_delete(m_current_level_cross_table);
    m_current_level_cross_table = nullptr;
    m_nodes                     = nullptr;
    m_edges                     = nullptr;
}

bool CGameGraphEditor::empty() const
{
    return m_nodes == nullptr;
}

void CGameGraphEditor::set_cross_table(IGameLevelCrossTable* cross_table)
{
    xr_delete(m_current_level_cross_table);
    m_current_level_some_vertex_id = 0;
    m_current_level_cross_table    = cross_table;
}

void CGameGraphEditor::save(IWriter& stream)
{
    m_header.save(&stream);
    const u32 EdgeOffset = u32(header().vertex_count() * sizeof(CVertex));
    for (u32 Index = 0; Index < header().vertex_count(); ++Index)
    {
        CVertex Vertex = m_nodes[Index];
        Vertex.dwEdgeOffset += EdgeOffset;
        stream.w(&Vertex, sizeof(Vertex));
    }
    stream.w(m_edges, header().edge_count() * sizeof(CEdge) + header().death_point_count() * sizeof(CLevelPoint));

    GameGraph::LEVEL_MAP::const_iterator I = header().levels().begin();
    GameGraph::LEVEL_MAP::const_iterator E = header().levels().end();
    for (; I != E; ++I)
    {
        u32 size = m_current_level_cross_table->header().level_vertex_count();
        stream.w_u32(size * sizeof(IGameLevelCrossTable::CCell) + sizeof(IGameLevelCrossTable::CHeader) + sizeof(u32));
        stream.w(&m_current_level_cross_table->header(), sizeof(IGameLevelCrossTable::CHeader));
        for (size_t i = 0; i < size; i++)
        {
            stream.w(&m_current_level_cross_table->vertex(i), sizeof(IGameLevelCrossTable::CCell));
        }
    }
}
