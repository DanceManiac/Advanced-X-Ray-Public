// HybridXRay e9e52c53, ESceneWallmarkTools.cpp: bounds for both binary slot layouts.
#pragma once
#include "BinaryScenePart.h"

inline bool ValidateWallmarkPart(IReader& File)
{
    const auto ReadName = [](IReader& Data)
    {
        const char* Start = static_cast<const char*>(Data.pointer());
        const char* End = static_cast<const char*>(memchr(Start, 0, Data.elapsed()));
        if (!End || End - Start >= sizeof(string_path))
            return false;
        Data.advance(u32(End - Start) + 1);
        return true;
    };
    bool Version = false, Params = false, Flags = false, Slots = false;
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
        switch (Type)
        {
        case 1:
        {
            if (Version || Size != 2)
                return false;
            const auto ID = Data.r_u16();
            if (ID != 3 && ID != 4)
                return false;
            Version = true;
            break;
        }
        case 2:
            if (Flags || Size != sizeof(Flags32))
                return false;
            Flags = true;
            break;
        case 3:
            if (Params || Size < 14)
                return false;
            for (int i = 0; i < 3; ++i)
                if (!_valid(Data.r_float()))
                    return false;
            if (!ReadName(Data) || !ReadName(Data))
                return false;
            Params = true;
            break;
        case 4:
        case 5:
        {
            if (Slots)
                return false;
            Slots = true;
            u32 Index = 0;
            while (!Data.eof())
            {
                if (Data.elapsed() < 8 || Data.r_u32() != Index++)
                    return false;
                const u32 Bytes = Data.r_u32();
                if (Bytes < 4 || Bytes > u32(Data.elapsed()))
                    return false;
                IReader Slot(Data.pointer(), Bytes);
                Data.advance(Bytes);
                const u32 Count = Slot.r_u32();
                if (Count && (!ReadName(Slot) || !ReadName(Slot)))
                    return false;
                for (u32 i = 0; i < Count; ++i)
                {
                    const u32 Header = sizeof(Flags8) + sizeof(Fbox) + sizeof(Fsphere) + (Type == 5 ? 12 : 0);
                    if (u32(Slot.elapsed()) < Header + 4)
                        return false;
                    Slot.advance(Header);
                    const u32 V = Slot.r_u32();
                    if (!V || V > 8192 || V % 3 || V > u32(Slot.elapsed()) / 24)
                        return false;
                    Slot.advance(V * 24);
                }
                if (!Slot.eof())
                    return false;
            }
            break;
        }
        case 0x7777:
            if (!ReadName(Data) || (Data.elapsed() != sizeof(u32) && Data.elapsed() != sizeof(u64)))
                return false;
            break;
        }
    }
    File.seek(0);
    return Version && Params && Flags;
}
