// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/SceneIO.cpp
#include "SceneCompilerErrors.h"
#include <istream>
#include <string>

bool LoadXrAICompilerError(std::istream& File, CToolCustom::SDebugDraw& Draw)
{
    CToolCustom::SDebugDraw Next;
    std::string Line;
    bool NextLine = false;
    while (std::getline(File, Line))
    {
        const bool Vertex = Line.find("Vertex") != Line.npos;
        const bool Node = NextLine;
        NextLine = Line.find("Node ") != Line.npos;
        if (!Vertex && !Node)
            continue;
        Fvector Point;
        LPCSTR Cursor = Line.c_str();
        bool Valid = true;
        for (int Axis = 0; Axis < 3; ++Axis)
        {
            LPCSTR Start = strchr(Cursor, '[');
            char* End = nullptr;
            if (!Start)
            {
                Valid = false;
                break;
            }
            Point[Axis] = strtof(Start + 1, &End);
            if (End == Start + 1)
            {
                Valid = false;
                break;
            }
            while (*End == ' ' || *End == '\t')
                ++End;
            if (*End != ']')
            {
                Valid = false;
                break;
            }
            Cursor = End + 1;
        }
        if (!Valid || !_valid(Point))
            continue;
        if (Vertex)
            Next.AppendPoint(Point, 0xff00ff00, true, true, "single linked node");
        if (Node)
            Next.AppendPoint(Point, 0xffff0000, true, true, "cannot be reached to the node");
    }
    if (File.bad() || Next.m_Points.empty())
        return false;
    Draw = std::move(Next);
    return true;
}

bool LoadCompilerError(IReader& File, CToolCustom::SDebugDraw& Draw)
{
    CToolCustom::SDebugDraw Next;
    // xrLC writes bare vertices in 0..2. HybridXRay adds colour and flags
    // in 10..12. Its chunk 10 also contains a process-local xr_string.
    u32 Offsets[3] = {}, Sizes[3] = {};
    u32 Versions[3] = {};
    while (File.elapsed())
    {
        if (File.elapsed() < 8)
            return false;
        const u32 Id = File.r_u32();
        const u32 Size = File.r_u32();
        if (Size > File.elapsed())
            return false;
        if (Id <= 2 || (Id >= 10 && Id <= 13))
        {
            const u32 Part = Id == 13 ? 0 : Id % 10;
            if (Size < 4)
                return false;
            if (!Sizes[Part] || Id > Versions[Part])
            {
                Versions[Part] = Id;
                Offsets[Part] = File.tell();
                Sizes[Part] = Size;
            }
        }
        File.advance(Size);
    }
    if (!Sizes[0] && !Sizes[1] && !Sizes[2])
        return false;
    for (u32 Part = 0; Part < 3; ++Part)
    {
        if (!Sizes[Part])
            continue;
        File.seek(Offsets[Part]);
        IReader Reader(File.pointer(), Sizes[Part]);
        const u32 Count = Reader.r_u32();
        const u32 Id = Versions[Part];
        const u32 Bytes = (Part + 1) * sizeof(Fvector);
        const u32 Stride = Id == 10 && Count ? Reader.elapsed() / Count : Bytes + (Id < 10 ? 0 : 8);
        if (Id == 10 && Count && (Stride < 18 || Stride > 128))
            return false;
        if (Id != 13 && u64(Count) * Stride != Reader.elapsed())
            return false;
        for (u32 Index = 0; Index < Count; ++Index)
        {
            Fvector Points[3];
            if (Reader.elapsed() < Bytes)
                return false;
            Reader.r(Points, Bytes);
            for (u32 I = 0; I <= Part; ++I)
                if (!_valid(Points[I]))
                    return false;
            u32 Color = Part == 0 ? 0xff00ff00 : (Part == 1 ? 0xff0000ff : 0xffff0000);
            bool I = Part != 1, M = Part != 1;
            xr_string Description;
            if (Id >= 10)
            {
                if (Reader.elapsed() < 6)
                    return false;
                Color = Reader.r_u32();
                I = Reader.r_u8() != 0;
                M = Reader.r_u8() != 0;
                if (Id == 13)
                {
                    if (Reader.elapsed() < 4)
                        return false;
                    const u32 Length = Reader.r_u32();
                    if (Length > Reader.elapsed())
                        return false;
                    Description.assign(reinterpret_cast<LPCSTR>(Reader.pointer()), Length);
                    Reader.advance(Length);
                }
                else
                    Reader.advance(Stride - Bytes - 6);
            }
            if (Part == 0)
                Next.AppendPoint(Points[0], Color, I, M, Id == 0 ? "TJ" : Description.c_str());
            else if (Part == 1)
                Next.AppendLine(Points[0], Points[1], Color, I, M);
            else
                Next.AppendWireFace(Points[0], Points[1], Points[2], Color, I, M);
        }
        if (Reader.elapsed())
            return false;
    }
    Draw = std::move(Next);
    return true;
}

void SaveCompilerError(IWriter& File, const CToolCustom::SDebugDraw& Draw)
{
    // Chunk 0 stays readable by the original SDK. Chunk 13 stores text by value.
    File.open_chunk(0);
    File.w_u32(u32(Draw.m_Points.size()));
    for (const auto& Point : Draw.m_Points)
        File.w_fvector3(Point.p[0]);
    File.close_chunk();
    const auto Save = [&File](u32 Chunk, const auto& Items)
    {
        File.open_chunk(Chunk);
        File.w_u32(u32(Items.size()));
        for (const auto& Item : Items)
        {
            File.w(Item.p, sizeof(Item.p));
            File.w_u32(Item.c);
            File.w_u8(Item.i);
            File.w_u8(Item.m);
            if constexpr (std::is_same_v<std::decay_t<decltype(Item)>, CToolCustom::SDebugDraw::Point>)
            {
                File.w_u32(u32(Item.descr.size()));
                if (!Item.descr.empty())
                    File.w(Item.descr.c_str(), u32(Item.descr.size()));
            }
            else
                File.w_u16(0);
        }
        File.close_chunk();
    };
    Save(13, Draw.m_Points);
    Save(11, Draw.m_Lines);
    Save(12, Draw.m_WireFaces);
}
