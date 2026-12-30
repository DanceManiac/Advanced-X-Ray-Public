#pragma once

// The same packed tangent basis and texture tiling used by xrLC level geometry.
inline u32 PackLevelDirection(Fvector N, u8 A = 0)
{
    N.add(1.f);
    N.mul(.5f * 255.f);
    s32 nx = iFloor(N.x);
    clamp(nx, 0, 255);
    s32 ny = iFloor(N.y);
    clamp(ny, 0, 255);
    s32 nz = iFloor(N.z);
    clamp(nz, 0, 255);
    return color_rgba(nx, ny, nz, A);
}
inline std::pair<s16, u8> PackLevelTexcoord(float uv)   // [-32 .. +32]
{
    const u32 max_tile = 32;
    const s32 quant    = 32768 / max_tile;

    float     rebased  = uv * float(quant);
    s32       _primary = iFloor(rebased);
    clamp(_primary, -32768, 32767);
    s32 _secondary = iFloor(255.5f * (rebased - float(_primary)));
    clamp(_secondary, 0, 255);
    return std::make_pair(s16(_primary), u8(_secondary));
}

// Editor-to-R4 memory stream. Published OGF files retain their original FVF.
constexpr u32 SDKLevelVertexFormat = 0x53444B56;

