// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/AIMap/
#pragma once
#include "../../../../xrECore/Editor/LibraryHistory.h"
#include "ESceneAIMapTools_Export.h"

struct SPackedAINode
{
    static constexpr u32 InvalidNode = (1u << 24) - 1;
    enum { flSelected = 1 << 0, flHLSelected = 1 << 1 };
    u32 n[4]{};
    u16 Plane;
    s16 x, z;
    u16 y;
    Flags8 flags;

    int Links() const;
    void LoadStream(IReader& F);
    void SaveStream(IWriter& F, bool Export) const;
};

class CAIMapPart
{
    xr_vector<u8> Source;
    xr_vector<SPackedAINode> m_Nodes;
    Fbox m_AIBBox{};
    SAIParams m_Params;
    CLibraryHistory History;
    u32 LayerOffset = 0, NodesOffset = 0, Tail = 0;

    bool LoadStream(IReader& F, CInifile* Map);
    void SaveStream(CMemoryWriter& F) const;

public:
    bool Load(LPCSTR Path, CInifile* Map = nullptr, const u64* ProjectGuid = nullptr);
    bool Save(LPCSTR Path);
    bool Export(LPCSTR Path) const;
    u32 PartCount() const { return Available() ? 1u : 0u; }
    void WriteRevisions(IWriter& Data) const
    {
        Data.w_u32(PartCount());
        if (Available())
            Data.w_u64(History.Revision());
    }
    bool ReadRevisions(IReader& Data)
    {
        return Data.r_u32() == PartCount() && (!Available() ||
            History.Seek(Data.r_u64(), [this](IReader& F) { return LoadStream(F, nullptr); }));
    }
    template<class Reader> bool Restore(Reader Read) const
    {
        if (!Available())
            return false;
        u32 Size;
        CopyMemory(&Size, Source.data() + LayerOffset - 4, sizeof(Size));
        IReader Body(const_cast<u8*>(Source.data()) + LayerOffset, int(Size));
        return Read(Body);
    }
    bool Initialize(CMemoryWriter& Body, const u64 (&Project)[2]);
    bool Commit(CMemoryWriter& Body);
    bool Available() const { return !Source.empty(); }
    void MarkSaved() { History.MarkSaved(); }
    bool IsModified() const { return History.Dirty(); }
    bool StepHistory(bool Forward);
    void Modified();
    float PatchSize() const { return m_Params.fPatchSize; }
    const auto& Items() const { return m_Nodes; }
    Fvector UnpackPosition(u32 Index) const;
    void SelectObjects(bool Flag);
    void InvertSelection();
    void SelectNodesByLink(int Link);
    void SelectNode(u32 Index, bool Selected);
    void RemoveSelection();
    int SelectionCount() const;
    bool SetLink(u32 Index, u32 Direction, u32 Target);
};
