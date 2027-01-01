#include "EditorBlender.h"

static_assert(sizeof(CBlender_DESC) == 176, "shaders.xr descriptor layout");

void CEditorBlender::Save(IWriter& Data)
{
    Data.w(&Description, sizeof(Description));
    if (!Properties.empty())
        Data.w(Properties.data(), u32(Properties.size()));
}

void CEditorBlender::Load(IReader& Data, u16)
{
    if (!Read(Data))
        Msg("! Invalid shader property stream for %s", Description.cName);
}

bool CEditorBlender::Read(IReader& Data)
{
    if (Data.elapsed() < sizeof(Description))
        return false;
    CBlender_DESC Header;
    Data.r(&Header, sizeof(Header));
    if (!Header.CLS || !memchr(Header.cName, 0, sizeof(Header.cName)) ||
        !memchr(Header.cComputer, 0, sizeof(Header.cComputer)))
        return false;
    const u8* Start = static_cast<const u8*>(Data.pointer());
    const u32 Bytes = Data.elapsed();
    string64 FirstTexture = {};
    // Validate the fields consumed by HybridXRay's ParseBlender and property grid.
    while (!Data.eof())
    {
        if (Data.elapsed() < sizeof(u32))
            return false;
        const u32 Type = Data.r_u32();
        const u8* Key = static_cast<const u8*>(Data.pointer());
        const u8* End = static_cast<const u8*>(memchr(Data.pointer(), 0, Data.elapsed()));
        if (!End || End - Key >= 256)
            return false;
        Data.advance(int(End - Key) + 1);
        u32 Size = 0;
        switch (Type)
        {
        case xrPID_MARKER: break;
        case xrPID_MATRIX:
        case xrPID_TEXTURE:
        case xrPID_CONSTANT:
            Size = sizeof(string64);
            if (Data.elapsed() < Size || !memchr(Data.pointer(), 0, Size))
                return false;
            if (Type == xrPID_TEXTURE && !*FirstTexture)
                xr_strcpy(FirstTexture, static_cast<LPCSTR>(Data.pointer()));
            break;
        case xrPID_TOKEN:
        {
            if (Data.elapsed() < sizeof(xrP_TOKEN))
                return false;
            xrP_TOKEN Token;
            Data.r(&Token, sizeof(Token));
            if (Token.Count > Data.elapsed() / sizeof(xrP_TOKEN::Item))
                return false;
            for (u32 i = 0; i < Token.Count; ++i)
            {
                xrP_TOKEN::Item Item;
                Data.r(&Item, sizeof(Item));
                if (!memchr(Item.str, 0, sizeof(Item.str)))
                    return false;
            }
            break;
        }
        case xrPID_INTEGER: Size = sizeof(xrP_Integer); break;
        case xrPID_FLOAT: Size = sizeof(xrP_Float); break;
        case xrPID_BOOL: Size = sizeof(xrP_BOOL); break;
        default: return false;
        }
        if (Data.elapsed() < Size)
            return false;
        Data.advance(Size);
    }
    if (!Bytes)
        return false;
    Description = Header;
    xr_strcpy(Texture, FirstTexture);
    Properties.assign(Start, Start + Bytes);
    for (u32 i = 0; i < 8; ++i)
        ClassName[i] = char(Description.CLS >> ((7 - i) * 8));
    ClassName[8] = 0;
    for (int i = 7; i >= 0 && ClassName[i] == ' '; --i)
        ClassName[i] = 0;
    return true;
}
