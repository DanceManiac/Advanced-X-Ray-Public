// Shared by HybridXRay's Level Editor and xrAI. AXR xrLevel.h and xrLevelSoC.h
// declare different layouts under the same name. Use the wide vertex in memory.
#pragma once

static_assert(sizeof(NodeCompressed) == 23);
constexpr u32 SoCLevelGraphVersion = 8;
constexpr u32 SoCLevelVertexSize = sizeof(NodeCompressed) - sizeof(NodeCompressed::SCover);
static_assert(SoCLevelVertexSize == 21);

inline void WriteLevelVertices(IWriter& Stream, const NodeCompressed* Vertices, u32 Count, bool SoC)
{
    if (!SoC)
    {
        Stream.w(Vertices, Count * sizeof(NodeCompressed));
        return;
    }
    for (u32 Index = 0; Index < Count; ++Index)
    {
        const auto& Vertex = Vertices[Index];
        Stream.w(Vertex.data, sizeof(Vertex.data));
        Stream.w(&Vertex.high, sizeof(Vertex.high));
        Stream.w_u16(Vertex.plane);
        Stream.w(&Vertex.p, sizeof(Vertex.p));
    }
}

inline void ReadSoCLevelVertex(IReader& Stream, NodeCompressed& Vertex)
{
    Stream.r(Vertex.data, sizeof(Vertex.data));
    Stream.r(&Vertex.high, sizeof(Vertex.high));
    Vertex.low = Vertex.high;
    Vertex.plane = Stream.r_u16();
    Stream.r(&Vertex.p, sizeof(Vertex.p));
}
