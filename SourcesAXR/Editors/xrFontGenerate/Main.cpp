// Roman-n/HybridXRay e9e52c53, Editors/xrFontGenerate/Main.cpp.
// Keep the donor atlas layout, code page, output names and symbol table.
// Use AXR's bundled stb_truetype and the texture writer used by R4.
#include <windows.h>
#include <d3d11.h>
#include <D3DX11.h>
#include <wrl/client.h>
#include <cmath>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../3rd party/imgui/imstb_truetype.h"

using Microsoft::WRL::ComPtr;

struct GlyphCoords { float x, y, z; };
struct Glyph
{
    int Width = 0, Height = 0;
    std::vector<unsigned char> Pixels;
};

static bool shoc_format = false;

static bool GenerateFont(const char* File, int size, int& real_size, int& Extent,
    std::vector<unsigned>& Image, std::vector<GlyphCoords>& OutVector)
{
    const int chars_size = 256;
    Glyph ImageList[chars_size];
    GlyphCoords SizeList[chars_size] = {};
    std::ifstream Input(File, std::ios::binary | std::ios::ate);
    const std::streamoff Length = Input.tellg();
    if (Length < 12 || Length > 128 * 1024 * 1024)
        return false;
    std::vector<unsigned char> Bytes(static_cast<size_t>(Length));
    if (!Input.seekg(0).read(reinterpret_cast<char*>(Bytes.data()), Length))
        return false;
    stbtt_fontinfo Face{};
    if (!stbtt_InitFont(&Face, Bytes.data(), 0))
        return false;
    const float Scale = stbtt_ScaleForMappingEmToPixels(&Face, float(size));
    int Ascent, Descent, Gap;
    stbtt_GetFontVMetrics(&Face, &Ascent, &Descent, &Gap);
    real_size = int(std::round((Ascent - Descent + Gap) * Scale));
    if (real_size <= 0 || real_size > 1024)
        return false;
    OutVector.resize(chars_size);
    for (int i = 32; i < chars_size; ++i)
    {
        wchar_t Id;
        const char Byte = static_cast<char>(i);
        if (!MultiByteToWideChar(1251, 0, &Byte, 1, &Id, 1))
            continue;
        const int Index = stbtt_FindGlyphIndex(&Face, Id);
        if (!Index)
            continue;
        int X0, Y0, X1, Y1, Advance, Bearing;
        stbtt_GetGlyphBitmapBox(&Face, Index, Scale, Scale, &X0, &Y0, &X1, &Y1);
        auto& Cell = ImageList[i];
        Cell.Width = X1 - X0;
        Cell.Height = Y1 - Y0;
        if (Cell.Width <= 0 || Cell.Height <= 0)
            continue;
        if (Cell.Width > 1024 || Cell.Height > 1024)
            return false;
        Cell.Pixels.resize(Cell.Width * Cell.Height);
        stbtt_MakeGlyphBitmap(&Face, Cell.Pixels.data(), Cell.Width, Cell.Height, Cell.Width, Scale, Scale, Index);
        stbtt_GetGlyphHMetrics(&Face, Index, &Advance, &Bearing);
        SizeList[i] = { std::round(Advance * Scale), float(-Y0), 0.f };
    }
    {
        int ShiftY = real_size - size;
        for (int i = 0; i < chars_size; ++i)
            SizeList[i].y = size - (SizeList[i].y + ShiftY);
    }

    // Keep HybridXRay's row layout. Measure first to avoid clipping wide glyphs.
    Extent = 128;
    for (;;)
    {
        int x = 0, y = 0;
        for (int i = 32; i < chars_size; ++i)
        {
            if (ImageList[i].Pixels.empty()) continue;
            const int Cell = max(ImageList[i].Width, int(SizeList[i].x)) + 4;
            if (x + Cell > Extent)
            {
                x = 0;
                y += real_size;
            }
            OutVector[i] = { float(x), float(y), x + SizeList[i].x };
            x += Cell;
        }
        if (y + real_size <= Extent) break;
        if (Extent >= 8192) return false;
        Extent *= 2;
    }
    Image.assign(Extent * Extent, shoc_format ? 0u : 0xff000000u);
    for (int i = 32; i < chars_size; ++i)
    {
        const auto& Cell = ImageList[i];
        if (Cell.Pixels.empty()) continue;
        const int X = int(OutVector[i].x);
        int Y = int(OutVector[i].y) + max(0, int(SizeList[i].y));
        Y = min(Y, Extent - Cell.Height);
        if (Y < 0 || X + Cell.Width > Extent) return false;
        for (int Row = 0; Row < Cell.Height; ++Row)
            for (int Column = 0; Column < Cell.Width; ++Column)
            {
                unsigned Value = Cell.Pixels[Row * Cell.Width + Column];
                Image[(Y + Row) * Extent + X + Column] = shoc_format ?
                    (Value << 24) | 0x00ffffffu : 0xff000000u | (Value * 0x010101u);
            }
    }
    return true;
}

static bool SaveAtlas(const std::string& Name, int Extent, const std::vector<unsigned>& Image)
{
    ComPtr<ID3D11Device> Device;
    ComPtr<ID3D11DeviceContext> Context;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
        &Device, nullptr, &Context)))
        return false;
    D3D11_TEXTURE2D_DESC Desc{};
    Desc.Width = Desc.Height = Extent;
    Desc.ArraySize = Desc.SampleDesc.Count = 1;
    Desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    Desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ComPtr<ID3D11Texture2D> Atlas;
    ComPtr<ID3D11ShaderResourceView> View;
    if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Atlas)) ||
        FAILED(Device->CreateShaderResourceView(Atlas.Get(), nullptr, &View)))
        return false;
    Context->UpdateSubresource(Atlas.Get(), 0, nullptr, Image.data(), Extent * 4, 0);
    Context->GenerateMips(View.Get());
    if (shoc_format)
    {
        Desc.Format = DXGI_FORMAT_BC3_UNORM;
        Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        Desc.MiscFlags = 0;
        ComPtr<ID3D11Texture2D> Compressed;
        if (FAILED(Device->CreateTexture2D(&Desc, nullptr, &Compressed)) ||
            FAILED(D3DX11LoadTextureFromTexture(Context.Get(), Atlas.Get(), nullptr, Compressed.Get())))
            return false;
        Atlas = Compressed;
    }
    return SUCCEEDED(D3DX11SaveTextureToFileA(Context.Get(), Atlas.Get(), D3DX11_IFF_DDS, Name.c_str()));
}

int main(int argc, char* argv[])
{
    if (argc < 2) return 1;
    int Height = 24;
    std::string Destination;
    for (int i = 1; i < argc - 1; ++i)
    {
        if (!_stricmp(argv[i], "-embedded"))
            continue;
        if (!_stricmp(argv[i], "-height") && i + 1 < argc - 1)
            Height = atoi(argv[++i]);
        else if (!_stricmp(argv[i], "-output") && i + 1 < argc - 1)
            Destination = argv[++i];
        else if (!_stricmp(argv[i], "-shoc"))
            shoc_format = true;
        else return 1;
    }
    if (Height < 8 || Height > 128) return 1;
    const std::string File = argv[argc - 1];
    const std::string Base = Destination.empty() ? File.substr(0, File.find_last_of('.')) : Destination;
    const int Sizes[][2] = {{800,600}, {1024,768}, {1600,900}};
    int RealSize = 0, Extent = 0;
    std::vector<unsigned> Image;
    std::vector<GlyphCoords> Coords;
    if (!GenerateFont(File.c_str(), Height, RealSize, Extent, Image, Coords))
        return 2;
    for (auto& Size : Sizes)
    {
        const auto Name = Base + "_" + std::to_string(Size[0]);
        if (!SaveAtlas(Name + ".dds", Extent, Image)) return 3;
        std::ofstream Ini(Name + ".ini");
        Ini << "[symbol_coords]\nheight=" << RealSize << "\n";
        for (int i = 0; i < 256; ++i)
        {
            char Row[128];
            sprintf_s(Row, "%03d = %f,%f,%f\n", i, Coords[i].x, Coords[i].y - 1, Coords[i].z);
            Ini << Row;
        }
        Ini.close();
        if (!Ini) return 4;
        std::cout << Name << ".dds / .ini" << std::endl;
    }
    return 0;
}
