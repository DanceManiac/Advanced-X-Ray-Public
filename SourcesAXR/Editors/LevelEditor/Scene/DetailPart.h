// Roman-n/HybridXRay e9e52c53, ESceneDOTools.cpp and EDetailModel.cpp.
// Check packed counts and references before crossing into the live controller.
#pragma once
#include "BinaryScenePart.h"
#include "../../../Layers/xrRender/DetailFormat.h"

inline bool ValidateDetailPart(IReader& File)
{
    static_assert(sizeof(DetailHeader) == 24 && sizeof(DetailSlot) == 16);
    auto ReadName = [](IReader& Data)
    {
        const char* Begin = static_cast<const char*>(Data.pointer());
        const char* End = static_cast<const char*>(memchr(Begin, 0, Data.elapsed()));
        if (!End || End - Begin >= sizeof(string256))
            return false;
        Data.advance(u32(End - Begin + 1));
        return true;
    };

    u32 Offset, Bytes;
    if (!FindSceneChunk(File, 0x1000, Offset, Bytes) || Bytes != 4 || File.r_u32() != 3 ||
        !FindSceneChunk(File, 0, Offset, Bytes) || Bytes != sizeof(DetailHeader))
        return false;
    DetailHeader Header;
    File.r(&Header, sizeof(Header));
    if (!FindSceneChunk(File, 1, Offset, Bytes))
        return false;
    IReader Models(File.pointer(), Bytes);
    u32 Count = 0;
    while (!Models.eof())
    {
        if (Models.elapsed() < 8 || Count == DetailSlot::ID_Empty || Models.r_u32() != Count++)
            return false;
        const u32 Length = Models.r_u32();
        if (Length > u32(Models.elapsed()))
            return false;
        IReader Model(Models.pointer(), Length);
        if (!FindSceneChunk(Model, 0x1000, Offset, Bytes) || Bytes != 4 || Model.r_u32() != 1 ||
            !FindSceneChunk(Model, 0x0102, Offset, Bytes) || Bytes != 8 ||
            !FindSceneChunk(Model, 0x0101, Offset, Bytes))
            return false;
        IReader Reference(Model.pointer(), Bytes);
        if (!ReadName(Reference))
            return false;
        Models.advance(Length);
    }
    if (!FindSceneChunk(File, 2, Offset, Bytes) || Bytes < sizeof(u32))
        return false;
    const u32 Slots = File.r_u32();
    if (Slots != u64(Header.size_x) * Header.size_z || Bytes != sizeof(u32) + u64(Slots) * sizeof(DetailSlot))
        return false;
    for (u32 i = 0; i < Slots; ++i)
    {
        DetailSlot Slot;
        File.r(&Slot, sizeof(Slot));
        for (u32 j = 0; j < 4; ++j)
            if (Slot.r_id(j) != DetailSlot::ID_Empty && Slot.r_id(j) >= Count)
                return false;
    }
    if (!FindSceneChunk(File, 0x1001, Offset, Bytes) || Bytes != sizeof(Fbox) ||
        !FindSceneChunk(File, 0x1003, Offset, Bytes) || !Bytes)
        return false;
    IReader Colors(File.pointer(), Bytes);
    for (u32 i = Colors.r_u8(); i; --i)
    {
        if (Colors.elapsed() < 5)
            return false;
        Colors.advance(4);
        for (u32 j = Colors.r_u8(); j; --j)
            if (!ReadName(Colors))
                return false;
    }

    File.seek(0);
    while (!File.eof())
    {
        if (File.elapsed() < 8)
            return false;
        const u32 Type = File.r_u32(), Size = File.r_u32();
        if (Size > u32(File.elapsed()))
            return false;
        IReader Data(File.pointer(), Size);
        File.advance(Size);
        if ((Type == 0x1005 || Type == 0x1006) && Size != 4)
            return false;
        if (Type == 0x1005)
        {
            const float Density = Data.r_float();
            if (!_valid(Density) || Density < 0.05f || Density > 4.f)
                return false;
        }
        if (Type == 0x1002 && !ReadName(Data))
            return false;
        if (Type == 0x1004)
        {
            if (Size < 4)
                return false;
            for (u32 i = Data.r_u32(); i; --i)
                if (!ReadName(Data))
                    return false;
        }
    }
    File.seek(0);
    return true;
}
