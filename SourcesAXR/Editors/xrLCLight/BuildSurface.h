// Roman-n/HybridXRay e9e52c53, b_texture from LevelEditor/Engine/communicate.h.
// The on-disk type remains b_texture_real. Compiler image data is BGRA8.
#pragma once

struct STextureParams;

class XRLC_LIGHT_API BuildSurface
{
    xr_vector<u32> Pixels;
    u32 Width = 0;
    u32 Height = 0;

public:
    u32 GetWidth() const { return Width; }
    u32 GetHeight() const { return Height; }
    bool Empty() const { return Pixels.empty(); }
    u32* operator*() { return Pixels.data(); }
    const u32* operator*() const { return Pixels.data(); }
    void Clear();
    void Create(u32 Width, u32 Height);
    bool LoadFromFile(LPCSTR File);
};

struct b_texture
{
    string128 name;
    u32 dwWidth;
    u32 dwHeight;
    BOOL bHasAlpha;
    BuildSurface pSurface;
};

XRLC_LIGHT_API void SaveLightTexture(LPCSTR Path, const u8* Data, u32 Width, u32 Height, u32 Pitch, const STextureParams& Params);
