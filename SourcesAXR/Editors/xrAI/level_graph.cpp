////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph.cpp
//	Created 	: 02.10.2001
//  Modified 	: 11.11.2003
//	Author		: Oles Shihkovtsov, Dmitriy Iassenev
//	Description : Level graph
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "level_graph.h"
#include "../LevelEditor/AI/level_graph_io.h"
CLevelGraph::CLevelGraph(LPCSTR filename)
{
    string_path file_name;
    strconcat(sizeof(file_name), file_name, filename, "level.ai");

    m_reader = FS.r_open(file_name);
    R_ASSERT2(m_reader && m_reader->length() >= sizeof(CHeader), file_name);

    // m_header & data
    m_header = (CHeader*)m_reader->pointer();
    const bool SoC = !!strstr(Core.Params, "-soc");
    R_ASSERT(header().version() == (SoC ? SoCLevelGraphVersion : XRAI_CURRENT_VERSION));
    R_ASSERT(header().cell_size() > 0 && header().vertex_count() > 0);
    R_ASSERT(m_reader->length() == sizeof(CHeader) + size_t(header().vertex_count()) * (SoC ? SoCLevelVertexSize : sizeof(CVertex)));
    m_reader->advance(sizeof(CHeader));
    if (SoC)
    {
        m_SoCVertices.resize(header().vertex_count());
        for (auto& Vertex : m_SoCVertices)
            ReadSoCLevelVertex(*m_reader, Vertex);
        m_nodes = m_SoCVertices.data();
    }
    else
        m_nodes = (CVertex*)m_reader->pointer();
    m_row_length    = iFloor((header().box().max.z - header().box().min.z) / header().cell_size() + EPS_L + 1.5f);
    m_column_length = iFloor((header().box().max.x - header().box().min.x) / header().cell_size() + EPS_L + 1.5f);
    m_access_mask.assign(header().vertex_count(), true);
    unpack_xz(vertex_position(header().box().max), m_max_x, m_max_z);

}

CLevelGraph::~CLevelGraph()
{
    FS.r_close(m_reader);
}
