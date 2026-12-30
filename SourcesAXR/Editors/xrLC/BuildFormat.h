// Roman-n/HybridXRay e9e52c53, xrLCLight/_d3d_extensions.h.
// The level.geom disk declaration is also consumed by AXR R4. No graphics API calls.
#pragma once
#include <d3d9types.h>
#include "../../xrCDB/xrCDB.h"

struct VDeclarator : public svector<D3DVERTEXELEMENT9, MAXD3DDECLLENGTH + 1>
{
    template<size_t Count>
    void set(const D3DVERTEXELEMENT9 (&Elements)[Count])
    {
        static_assert(Count <= MAXD3DDECLLENGTH + 1);
        R_ASSERT(Elements[Count - 1].Stream == 0xff);
        resize(Count);
        CopyMemory(begin(), Elements, sizeof(Elements));
    }

    void set(const VDeclarator& Other) { *this = Other; }

    u32 vertex() const
    {
        const auto& Last = (*this)[size() - 2];
        R_ASSERT(Last.Type == D3DDECLTYPE_FLOAT3 || Last.Type == D3DDECLTYPE_SHORT4 ||
            Last.Type == D3DDECLTYPE_SHORT2 || Last.Type == D3DDECLTYPE_D3DCOLOR);
        return Last.Offset + (Last.Type == D3DDECLTYPE_FLOAT3 ? 12 : Last.Type == D3DDECLTYPE_SHORT4 ? 8 : 4);
    }

    BOOL equal(VDeclarator& Other)
    {
        return size() == Other.size() && !memcmp(begin(), Other.begin(), size() * sizeof(D3DVERTEXELEMENT9));
    }
};

inline void WriteBuildFace(IWriter& Writer, const CDB::TRI& Face, bool HasMaterial = true)
{
    // On x64 the last field of the in-memory triangle can also hold a face pointer.
    Writer.w(Face.verts, sizeof(Face.verts));
    Writer.w_u32(HasMaterial ? u32(Face.dummy) : 0);
}
