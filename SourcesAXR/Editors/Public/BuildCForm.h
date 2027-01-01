#pragma once
#include "../../xrCDB/xrCDB.h"
#include "../../xrEngine/xrLevel.h"

// HybridXRay build.cform stores packed triangle indices, not AXR's in-memory CDB::TRI.
inline hdrCFORM LoadBuildCForm(IReader& Reader, CDB::MODEL& Model)
{
    const auto Size = Reader.find_chunk(0);
    R_ASSERT(Size >= sizeof(hdrCFORM));
    hdrCFORM H;
    Reader.r(&H, sizeof(H));
    R_ASSERT(CFORM_CURRENT_VERSION == H.version);
    static_assert(sizeof(CDB::TRI_DEPRECATED) == 16);
    R_ASSERT(Size == sizeof(H) + size_t(H.vertcount) * sizeof(Fvector) +
        size_t(H.facecount) * sizeof(CDB::TRI_DEPRECATED));

    auto Vertices = reinterpret_cast<Fvector*>(Reader.pointer());
    auto Faces = reinterpret_cast<CDB::TRI_DEPRECATED*>(Vertices + H.vertcount);
    for (u32 i = 0; i < H.facecount; ++i)
        for (auto Vertex : Faces[i].verts)
            R_ASSERT(Vertex < H.vertcount);
    // build.cform stores 16-byte faces. AXR expands them once to its x64 layout.
    Model.build(Vertices, H.vertcount, reinterpret_cast<CDB::TRI*>(Faces),
        H.facecount, nullptr, nullptr, true);
    return H;
}
