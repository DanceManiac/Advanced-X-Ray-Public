#pragma once
#include "../LevelEditor/AI/level_graph.h"

class CLevelGraph : public ILevelGraph
{
    IReader* m_reader;
    xr_vector<CVertex> m_SoCVertices;

public:
    explicit CLevelGraph(LPCSTR filename);
    ~CLevelGraph() override;
};
