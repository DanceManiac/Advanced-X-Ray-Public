// Roman-n/HybridXRay e9e52c53, LevelEditor/AI/level_graph_editor.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Scene/Scene.h"
#include "../Editor/Tools/AIMap/ESceneAIMapTools.h"
#include "level_graph_editor.h"
#include "level_graph_io.h"

static constexpr u32 InvalidLink = (1u << MAX_NODE_BIT_COUNT) - 1;
static constexpr float high_cover_height = 1.5f;
static constexpr float low_cover_height = 0.6f;

struct CEditorPositionCompressor
{
    static bool Pack(NodePosition& Pdest, const Fvector& Psrc, const hdrNODES& H, u32 RowLength)
    {
        const float sp = 1.f / H.size;
        const float x = (Psrc.x - H.aabb.min.x) * sp;
        const float z = (Psrc.z - H.aabb.min.z) * sp;
        if (!_valid(x) || !_valid(z) || x >= InvalidLink || z >= InvalidLink)
            return false;
        const u64 pxz = u64(iFloor(x + EPS_L + .5f)) * RowLength + iFloor(z + EPS_L + .5f);
        if (pxz >= InvalidLink)
            return false;
        int py = iFloor(65535.f * ((Psrc.y - H.aabb.min.y) / H.size_y) + EPS_L);
        clamp(py, 0, 65535);
        CNodePositionCompressor::Set(Pdest, u32(pxz), u16(py));
        return true;
    }
};

IC BYTE compress(float c, int max_value)
{
    int cover = iFloor(c * float(max_value) + .5f);
    clamp(cover, 0, max_value);
    return BYTE(cover);
}

struct CNodeCompressed
{
    static bool Compress(NodeCompressed& Dest, const SAINode* Src, const hdrNODES& H, u32 RowLength)
    {
        Dest.plane = pvCompress(Src->Plane.n);
        if (!CEditorPositionCompressor::Pack(Dest.p, Src->Pos, H, RowLength))
            return false;
        for (u8 L = 0; L < 4; ++L)
            Dest.link(L, Src->n[L] ? Src->n[L]->idx : InvalidLink);
        // 4 x 23-bit links leave the high nibble of byte 11 for the SoC light value.
        Dest.data[11] |= 0xf0;
        Dest.high.cover0 = Dest.high.cover1 = Dest.high.cover2 = Dest.high.cover3 = compress(high_cover_height, 15);
        Dest.low.cover0 = Dest.low.cover1 = Dest.low.cover2 = Dest.low.cover3 = compress(low_cover_height, 15);
        return true;
    }
};

class CNodeRenumberer
{
public:
    CNodeRenumberer(xr_vector<CLevelGraphEditor::CVertex>& nodes, xr_vector<u32>& sorted, xr_vector<u32>& renumbering)
    {
        u32 N = (u32)nodes.size();
        sorted.resize(N);
        renumbering.resize(N);

        for (u32 i = 0; i < N; ++i)
            sorted[i] = i;

        std::stable_sort(sorted.begin(), sorted.end(),
            [&nodes](u32 vertex_id0, u32 vertex_id1)
            {
                return (nodes[vertex_id0].p.xz() < nodes[vertex_id1].p.xz());
            });

        for (u32 i = 0; i < N; ++i)
            renumbering[sorted[i]] = i;

        for (u32 i = 0; i < N; ++i)
        {
            for (u32 j = 0; j < 4; ++j)
            {
                u32 vertex_id = nodes[i].link(u8(j));
                if (vertex_id >= N)
                    continue;
                nodes[i].NodeCompressed::link(u8(j), renumbering[vertex_id]);
            }
        }

        xr_vector<CLevelGraphEditor::CVertex> Ordered;
        Ordered.reserve(N);
        for (u32 Index : sorted)
            Ordered.push_back(nodes[Index]);
        nodes.swap(Ordered);
    }
};


bool CLevelGraphEditor::build(const xr_vector<SAINode*>& Nodes, float PatchSize)
{
    clear();
    if (Nodes.empty() || Nodes.size() >= InvalidLink || !_valid(PatchSize) || PatchSize <= EPS)
        return false;

    hdrNODES Header = {};
    Header.aabb.invalidate();
    for (u32 I = 0; I < Nodes.size(); ++I)
    {
        const SAINode* Node = Nodes[I];
        if (!Node || Node->idx != I || !_valid(Node->Pos) || !_valid(Node->Plane.n) ||
            Node->Plane.n.square_magnitude() < EPS_S)
            return false;
        Header.aabb.modify(Node->Pos);
    }
    Header.version = XRAI_CURRENT_VERSION;
    Header.count = u32(Nodes.size());
    Header.size = PatchSize;
    Header.size_y = Header.aabb.max.y - Header.aabb.min.y + EPS_L;
    const float Rows = (Header.aabb.max.z - Header.aabb.min.z) / PatchSize + EPS_L + 1.5f;
    if (!_valid(Rows) || Rows > InvalidLink || !_valid(Header.size_y))
        return false;
    GUID Id;
    if (FAILED(CoCreateGuid(&Id)))
        return false;
    static_assert(sizeof(Header.guid) == sizeof(Id));
    CopyMemory(&Header.guid, &Id, sizeof(Id));

    xr_vector<CVertex> Vertices;
    Vertices.reserve(Header.count);
    for (auto Node : Nodes)
    {
        for (auto Next : Node->n)
            if (Next && (Next->idx >= Header.count || Nodes[Next->idx] != Next))
                return false;
        CVertex NC = {};
        if (!CNodeCompressed::Compress(NC, Node, Header, iFloor(Rows)))
            return false;
        Vertices.push_back(NC);
    }
    xr_vector<u32> sorted;
    CNodeRenumberer A(Vertices, sorted, m_Renumbering);
    m_RealNodes.swap(Vertices);
    BindVertices(Header);
    return true;
}

bool CLevelGraphEditor::load(IReader& Stream, bool SoC)
{
    clear();
    hdrNODES Header;
    if (Stream.elapsed() < int(sizeof(Header)))
        return false;
    Stream.r(&Header, sizeof(Header));
    const u32 Stride = SoC ? SoCLevelVertexSize : sizeof(NodeCompressed);
    if (Header.version != (SoC ? SoCLevelGraphVersion : XRAI_CURRENT_VERSION) ||
        !Header.count || Header.count >= InvalidLink || u64(Header.count) * Stride != u32(Stream.elapsed()) ||
        !_valid(Header.size) || Header.size <= EPS || !_valid(Header.size_y) || Header.size_y <= 0 ||
        !_valid(Header.aabb.min) || !_valid(Header.aabb.max))
        return false;
    Fvector Extent;
    Extent.sub(Header.aabb.max, Header.aabb.min);
    if (Extent.x < 0 || Extent.y < 0 || Extent.z < 0 ||
        Extent.x / Header.size + 2.f >= InvalidLink || Extent.z / Header.size + 2.f >= InvalidLink)
        return false;
    xr_vector<CVertex> Vertices;
    Vertices.resize(Header.count);
    if (SoC)
        for (auto& Node : Vertices)
            ReadSoCLevelVertex(Stream, Node);
    else
        Stream.r(Vertices.data(), Header.count * Stride);
    u32 Previous = 0;
    for (const auto& Node : Vertices)
    {
        if (Node.p.xz() < Previous)
            return false;
        Previous = Node.p.xz();
        for (u8 Side = 0; Side < 4; ++Side)
            if (Node.link(Side) >= Header.count && Node.link(Side) != InvalidLink)
                return false;
    }
    m_RealNodes.swap(Vertices);
    BindVertices(Header);
    return true;
}

void CLevelGraphEditor::BindVertices(const hdrNODES& Header)
{
    static_cast<hdrNODES&>(m_RealHeader) = Header;
    m_nodes = m_RealNodes.data();
    m_row_length = iFloor((Header.aabb.max.z - Header.aabb.min.z) / Header.size + EPS_L + 1.5f);
    m_column_length = iFloor((Header.aabb.max.x - Header.aabb.min.x) / Header.size + EPS_L + 1.5f);
    m_access_mask.assign(Header.count, true);
    unpack_xz(vertex_position(header().box().max), m_max_x, m_max_z);
    m_level_id = u8(-1);
}

void CLevelGraphEditor::clear()
{
    m_RealNodes.clear();
    m_Renumbering.clear();
    m_RealHeader = {};
    m_header = &m_RealHeader;
    m_nodes = nullptr;
    m_access_mask.clear();
    m_row_length = m_column_length = m_max_x = m_max_z = 0;
}

bool CLevelGraphEditor::save(IWriter& Stream, bool ShadowOfChernobyl) const
{
    static_assert(sizeof(NodeCompressed) == 23);
    if (empty())
        return false;
    hdrNODES Header = m_RealHeader;
    if (ShadowOfChernobyl)
        Header.version = SoCLevelGraphVersion; // xrLevelSoC.h, AXR xrGameSoC without PRIQUEL
    Stream.w(&Header, sizeof(Header));
    static_assert(sizeof(CVertex) == sizeof(NodeCompressed));
    WriteLevelVertices(Stream, m_RealNodes.data(), Header.count, ShadowOfChernobyl);
    return true;
}
