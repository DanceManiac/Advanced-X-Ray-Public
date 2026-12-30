////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph.h
//	Created 	: 02.10.2001
//  Modified 	: 11.11.2003
//	Author		: Oles Shihkovtsov, Dmitriy Iassenev
//	Description : Level graph
////////////////////////////////////////////////////////////////////////////

#pragma once
#include "level_graph.h"

struct SAINode;

class CLevelGraphEditor : public ILevelGraph
{
public:
    CLevelGraphEditor() { clear(); }
    CLevelGraphEditor(const CLevelGraphEditor&) = delete;
    CLevelGraphEditor& operator=(const CLevelGraphEditor&) = delete;
    bool build(const xr_vector<SAINode*>& Nodes, float PatchSize);
    bool load(IReader& Stream, bool ShadowOfChernobyl);
    bool empty() const { return m_RealNodes.empty(); }
    void clear();
    bool save(IWriter& Stream, bool ShadowOfChernobyl) const;
    const auto& vertices() const { return m_RealNodes; }
    const auto& renumbering() const { return m_Renumbering; }

protected:
    void BindVertices(const hdrNODES& Header);
    CHeader m_RealHeader = {};
    xr_vector<CVertex> m_RealNodes;
    xr_vector<u32> m_Renumbering;
};
