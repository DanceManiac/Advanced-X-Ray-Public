#include "stdafx.h"
#include "compiler.h"
#include "../LevelEditor/AI/level_graph_io.h"


IC BYTE compress(float c, int max_value)
{
    int cover = iFloor(c * float(max_value) + .5f);
    clamp(cover, 0, max_value);
    return BYTE(cover);
}

struct CNodeCompressed
{
    IC void compress_node(NodeCompressed& Dest, vertex& Src);
};

IC void CNodeCompressed::compress_node(NodeCompressed& Dest, vertex& Src)
{
    Dest.data[11] = 0xf0; // Upper four bits after the four 23-bit links.
    for (u8 L = 0; L < 4; ++L)
        Dest.link(L, Src.n[L]);
    //	for	(u32 L=0; L<4; ++L)
    //		if ((Src.n[L] < g_nodes.size()) && (Dest.link(L) != Src.n[L])) {
    //			Dest.link(L,Src.n[L]);
    //			Dest.link(L);
    //		}
}

void Compress(NodeCompressed& Dest, vertex& Src, hdrNODES& H)
{
    // Compress plane (normal)
    Dest.plane = pvCompress(Src.Plane.n);

    // Compress position
    CompressPosition(Dest.p, Src.Pos, H);
    //	CompressPos	(Dest.p1,Src.P1,H);

    // Sector
    // R_ASSERT(Src.sector<=255);
    // Dest.sector = BYTE(Src.sector);

    // Light & Cover
    CNodeCompressed().compress_node(Dest, Src);
    //	Dest.cover[0]	= CompressCover(Src.cover[0]);
    //	Dest.cover[1]	= CompressCover(Src.cover[1]);
    //	Dest.cover[2]	= CompressCover(Src.cover[2]);
    //	Dest.cover[3]	= CompressCover(Src.cover[3]);
    Dest.high.cover0 = compress(Src.high_cover[0], 15);
    Dest.high.cover1 = compress(Src.high_cover[1], 15);
    Dest.high.cover2 = compress(Src.high_cover[2], 15);
    Dest.high.cover3 = compress(Src.high_cover[3], 15);
    Dest.low.cover0  = compress(Src.low_cover[0], 15);
    Dest.low.cover1  = compress(Src.low_cover[1], 15);
    Dest.low.cover2  = compress(Src.low_cover[2], 15);
    Dest.low.cover3  = compress(Src.low_cover[3], 15);
    //	Msg				("[%.3f -> %d][%.3f -> %d][%.3f -> %d][%.3f -> %d]",
    //		Src.cover[0],Dest.cover0,
    //		Src.cover[1],Dest.cover1,
    //		Src.cover[2],Dest.cover2,
    //		Src.cover[3],Dest.cover3
    //		);

    // Compress links
    //	R_ASSERT	(Src.neighbours.size()<64);
    //	Dest.links	= BYTE(Src.neighbours.size());
}

float CalculateHeight(Fbox& BB)
{
    // All nodes
    BB.invalidate();

    for (u32 i = 0; i < g_nodes.size(); i++)
    {
        vertex& N = g_nodes[i];
        BB.modify(N.Pos);
    }
    return BB.max.y - BB.min.y + EPS_L;
}

xr_vector<NodeCompressed> compressed_nodes;

class CNodeRenumberer
{
    CNodeRenumberer& operator=(const CNodeRenumberer&) = delete;

    struct SSortNodesPredicate
    {
        IC bool operator()(const NodeCompressed& vertex0, const NodeCompressed& vertex1) const
        {
            return (vertex0.p.xz() < vertex1.p.xz());
        }

        IC bool operator()(u32 vertex_id0, u32 vertex_id1) const
        {
            return (compressed_nodes[vertex_id0].p.xz() < compressed_nodes[vertex_id1].p.xz());
        }
    };

    xr_vector<NodeCompressed>& m_nodes;
    xr_vector<u32>&            m_sorted;
    xr_vector<u32>&            m_renumbering;

public:
    CNodeRenumberer(xr_vector<NodeCompressed>& nodes, xr_vector<u32>& sorted, xr_vector<u32>& renumbering): m_nodes(nodes), m_sorted(sorted), m_renumbering(renumbering)
    {
        u32 N = (u32)m_nodes.size();
        m_sorted.resize(N);
        m_renumbering.resize(N);

        for (u32 i = 0; i < N; ++i)
            m_sorted[i] = i;

        std::stable_sort(m_sorted.begin(), m_sorted.end(), SSortNodesPredicate());

        for (u32 i = 0; i < N; ++i)
            m_renumbering[m_sorted[i]] = i;

        for (u32 i = 0; i < N; ++i)
        {
            for (u32 j = 0; j < 4; ++j)
            {
                u32 vertex_id = m_nodes[i].link(u8(j));
                if (vertex_id >= N)
                    continue;
                m_nodes[i].link(u8(j), m_renumbering[vertex_id]);
            }
        }

        std::stable_sort(m_nodes.begin(), m_nodes.end(), SSortNodesPredicate());
    }
};

void xrSaveNodes(LPCSTR N, LPCSTR out_name)
{
    Msg("NS: %d, CNS: %d, ratio: %f%%", sizeof(vertex), sizeof(CLevelGraph::CVertex), 100 * float(sizeof(CLevelGraph::CVertex)) / float(sizeof(vertex)));

    Msg("Renumbering nodes...");

    string_path fName;
    strconcat(sizeof(fName), fName, N, out_name);

    IWriter* fs = FS.w_open(fName);
    R_ASSERT2(fs, fName);

    // Header
    Status("Saving header...");
    hdrNODES H;
    const bool SoC = !!strstr(Core.Params, "-soc");
    H.version = SoC ? SoCLevelGraphVersion : XRAI_CURRENT_VERSION;
    H.count   = g_nodes.size();
    H.size    = g_AIParams.fPatchSize;
    H.size_y  = CalculateHeight(H.aabb);
    GUID Id;
    R_ASSERT(SUCCEEDED(CoCreateGuid(&Id)));
    static_assert(sizeof(H.guid) == sizeof(Id));
    CopyMemory(&H.guid, &Id, sizeof(Id));
    fs->w(&H, sizeof(H));

    //	fs->w_u32		(g_covers_palette.size());
    //	for (u32 j=0; j<g_covers_palette.size(); ++j)
    //		fs->w		(&g_covers_palette[j],sizeof(g_covers_palette[j]));

    // All nodes
    Status("Saving nodes...");
    for (u32 i = 0; i < g_nodes.size(); ++i)
    {
        vertex&        N = g_nodes[i];
        NodeCompressed NC = {};
        Compress(NC, N, H);
        compressed_nodes.push_back(NC);
    }

    xr_vector<u32>  sorted;
    xr_vector<u32>  renumbering;
    CNodeRenumberer A(compressed_nodes, sorted, renumbering);

    WriteLevelVertices(*fs, compressed_nodes.data(), H.count, SoC);
    Progress(1.f);
    // Stats
    u32 SizeTotal = fs->tell();
    Msg("%dK saved", SizeTotal / 1024);

    FS.w_close(fs);
}
