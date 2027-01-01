#pragma once
#include "Etextureparams.h"
struct b_BuildTexture: public b_texture
{
    STextureParams THM;

    void LoadDescription(const b_texture_real& Source)
    {
        R_ASSERT(memchr(Source.name, 0, sizeof(Source.name)));
        xr_strcpy(name, Source.name);
        dwWidth = Source.dwWidth;
        dwHeight = Source.dwHeight;
        bHasAlpha = Source.bHasAlpha;
    }

    u32&           Texel(u32 x, u32 y)
    {
        u32* raw_data = static_cast<u32*>(*pSurface);
        return raw_data[y * dwWidth + x];
    }
    void Vflip()
    {
        R_ASSERT(!pSurface.Empty());
        for (u32 y = 0; y < dwHeight / 2; y++)
        {
            u32 y2 = dwHeight - y - 1;
            for (u32 x = 0; x < dwWidth; x++)
            {
                u32 t        = Texel(x, y);
                Texel(x, y)  = Texel(x, y2);
                Texel(x, y2) = t;
            }
        }
    }
    void read(IReader& r);
    void write(IWriter& w) const;
};

void clear(b_BuildTexture& texture);
