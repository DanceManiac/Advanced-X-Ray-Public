// Binary .part envelope used by HybridXRay SceneIO.cpp and ESceneAIMapTools.cpp.
// Keep tool payloads in their native format, without a second serializer.
#pragma once
#include "../../xrECore/Editor/LibraryHistory.h"

inline bool FindSceneChunk(IReader& F, u32 ID, u32& Offset, u32& Size)
{
    F.seek(0);
    while (F.elapsed() >= 8)
    {
        const u32 Type = F.r_u32();
        const u32 Bytes = F.r_u32();
        if (Bytes > u32(F.elapsed()))
            return false;
        if (Type == ID)
        {
            Size = Bytes;
            Offset = F.tell();
            return true;
        }
        F.advance(Bytes);
    }
    return false;
}

class CBinaryScenePart
{
    u64 Guid[2] = {};
    u32 Chunk = 0;
    CLibraryHistory History;

public:
    bool Load(LPCSTR Path, CInifile* Map, u32 ClassID, bool (*Validate)(IReader&))
    {
        if (!Map || !Map->line_exist("guid", "guid_g0") || !Map->line_exist("guid", "guid_g1"))
            return false;
        const u64 Project[2] = { Map->r_u64("guid", "guid_g0"), Map->r_u64("guid", "guid_g1") };
        return Load(Path, Project, ClassID, Validate);
    }

    bool Load(LPCSTR Path, IReader& Map, u32 ClassID, bool (*Validate)(IReader&))
    {
        u32 Offset, Size;
        if (!FindSceneChunk(Map, 0x7000, Offset, Size) || Size != sizeof(Guid))
            return false;
        u64 Project[2];
        Map.r(Project, sizeof(Project));
        return Load(Path, Project, ClassID, Validate);
    }

    bool Load(LPCSTR Path, const u64 (&Project)[2], u32 ClassID, bool (*Validate)(IReader&))
    {
        auto File = FS.r_open(Path);
        if (!File)
            return false;
        u32 Offset, Size;
        const bool Valid = [&]()
        {
            if (!FindSceneChunk(*File, 0x7000, Offset, Size) || Size != sizeof(Guid))
                return false;
            u64 Header[2];
            File->r(Header, sizeof(Header));
            if (Header[0] != Project[0] || Header[1] != Project[1])
                return false;
            const u32 ID = 0x8000 + ClassID;
            if (!FindSceneChunk(*File, ID, Offset, Size) || !Size)
                return false;
            CMemoryWriter Body;
            Body.w(File->pointer(), Size);
            return Initialize(Body, Header, ClassID, Validate);
        }();
        FS.r_close(File);
        return Valid;
    }

    bool Initialize(CMemoryWriter& Body, const u64 (&Project)[2], u32 ClassID, bool (*Validate)(IReader&))
    {
        IReader Data(Body.pointer(), int(Body.size()));
        if (!Validate(Data))
            return false;
        Chunk = 0x8000 + ClassID;
        std::copy_n(Project, 2, Guid);
        History.Clear();
        History.Push(Body, 64);
        History.MarkSaved();
        return true;
    }

    bool Available() const { return Chunk != 0; }
    u32 PartCount() const { return Available() ? 1 : 0; }
    bool IsModified() const { return History.Dirty(); }
    void Modified(CMemoryWriter& Data) { History.Push(Data, 64); }
    void MarkSaved() { History.MarkSaved(); }
    void WriteRevisions(IWriter& Data)
    {
        Data.w_u32(PartCount());
        if (Available())
            Data.w_u64(History.Revision());
    }

    bool ReadRevisions(IReader& Data)
    {
        return Data.r_u32() == PartCount() && (!Available() ||
            History.Seek(Data.r_u64(), [](IReader&) { return true; }));
    }

    template<typename Read>
    bool Restore(Read Apply) const
    {
        const auto& Bytes = History.CurrentBytes();
        IReader Body(const_cast<u8*>(Bytes.data()), int(Bytes.size()));
        return Apply(Body);
    }

    void Write(IWriter& File) const
    {
        File.open_chunk(0x7000);
        File.w(Guid, sizeof(Guid));
        File.close_chunk();
        const auto& Bytes = History.CurrentBytes();
        File.open_chunk(Chunk);
        File.w(Bytes.data(), u32(Bytes.size()));
        File.close_chunk();
    }
};
