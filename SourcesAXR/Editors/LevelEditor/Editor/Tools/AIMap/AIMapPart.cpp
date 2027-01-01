// Roman-n/HybridXRay e9e52c53, ESceneAIMapTools.cpp and ESceneAIMapTools_Export.cpp.
#include "../../../../../xrCore/xrCore.h"
#include "../../../../../xrEngine/xrLevel.h"
#include "AIMapPart.h"

#define AIMAP_VERSION              0x0002

#define AIMAP_CHUNK_VERSION        0x0001
#define AIMAP_CHUNK_FLAGS          0x0002
#define AIMAP_CHUNK_BOX            0x0003
#define AIMAP_CHUNK_PARAMS         0x0004
#define AIMAP_CHUNK_NODES          0x0006
#define AIMAP_CHUNK_SNAP_OBJECTS   0x0007
#define AIMAP_CHUNK_INTERNAL_DATA  0x0008
#define AIMAP_CHUNK_INTERNAL_DATA2 0x0009

static_assert(sizeof(SNodePositionOld) == 6 && sizeof(SAIParams) == 16);
static constexpr u32 NodeBytes = 4 * 3 + sizeof(u16) + sizeof(SNodePositionOld) + sizeof(u8);

int SPackedAINode::Links() const
{
    int Count = 0;
    for (u32 Link : n)
        if (Link != InvalidNode)
            ++Count;
    return Count;
}

void SPackedAINode::LoadStream(IReader& F)
{
    for (auto& Link : n)
    {
        Link = 0;
        F.r(&Link, 3);
    }
    Plane = F.r_u16();
    SNodePositionOld Pos;
    F.r(&Pos, sizeof(Pos));
    x = Pos.x;
    y = Pos.y;
    z = Pos.z;
    flags.assign(F.r_u8());
}

void SPackedAINode::SaveStream(IWriter& F, bool Export) const
{
    for (auto Link : n)
        F.w(&Link, 3);
    F.w_u16(Plane);
    const SNodePositionOld Pos{ x, y, z };
    F.w(&Pos, sizeof(Pos));
    if (!Export)
        F.w_u8(flags.get());
}

Fvector CAIMapPart::UnpackPosition(u32 Index) const
{
    const auto& Src = m_Nodes[Index];
    Fvector Pos;
    Pos.x = float(Src.x) * m_Params.fPatchSize;
    Pos.y = (float(Src.y) / 65535) * (m_AIBBox.max.y - m_AIBBox.min.y) + m_AIBBox.min.y;
    Pos.z = float(Src.z) * m_Params.fPatchSize;
    return Pos;
}

// Only uncompressed scene chunks. Check lengths before handing the payload to
// IReader. Preserve editor-only settings, snap lists and other untouched chunks.
#include "../../../Scene/BinaryScenePart.h"

bool CAIMapPart::LoadStream(IReader& F, CInifile* Map)
{
    u32 Offset, Size;
    if (!FindSceneChunk(F, 0x7000, Offset, Size) || Size != 2 * sizeof(u64))
        return false;
    if (Map)
    {
        for (auto Key : { "guid_g0", "guid_g1" })
            if (!Map->line_exist("guid", Key) || F.r_u64() != Map->r_u64("guid", Key))
                return false;
    }
    u32 Layer;
    if (!FindSceneChunk(F, 0x800d, Layer, Size))
        return false;
    IReader Data(F.pointer(), Size);
    if (!FindSceneChunk(Data, AIMAP_CHUNK_VERSION, Offset, Size) || Size != 2 || Data.r_u16() != AIMAP_VERSION ||
        !FindSceneChunk(Data, AIMAP_CHUNK_FLAGS, Offset, Size) || Size != 4 ||
        !FindSceneChunk(Data, AIMAP_CHUNK_BOX, Offset, Size) || Size != sizeof(Fbox))
        return false;
    Fbox Box;
    Data.r(&Box, sizeof(Box));
    if (!_valid(Box.min) || !_valid(Box.max) ||
        !FindSceneChunk(Data, AIMAP_CHUNK_PARAMS, Offset, Size) || Size != sizeof(SAIParams))
        return false;
    SAIParams Params;
    Data.r(&Params, sizeof(Params));
    if (!_valid(Params.fPatchSize) || Params.fPatchSize <= 0 ||
        !FindSceneChunk(Data, AIMAP_CHUNK_NODES, Offset, Size) || Size < 4)
        return false;
    const u32 Count = Data.r_u32();
    if (Count >= SPackedAINode::InvalidNode || 4 + Count * NodeBytes != Size)
        return false;
    xr_vector<SPackedAINode> Nodes(Count);
    for (auto& Node : Nodes)
    {
        Node.LoadStream(Data);
        for (auto Link : Node.n)
            if (Link != SPackedAINode::InvalidNode && Link >= Count)
                return false;
    }
    auto Start = static_cast<const u8*>(F.pointer()) - Layer;
    Source.assign(Start, Start + F.length());
    LayerOffset = Layer;
    NodesOffset = Layer + Offset;
    Tail = NodesOffset + Size;
    m_AIBBox = Box;
    m_Params = Params;
    m_Nodes.swap(Nodes);
    return true;
}

void CAIMapPart::SaveStream(CMemoryWriter& F) const
{
    u32 LayerSize;
    CopyMemory(&LayerSize, Source.data() + LayerOffset - 4, sizeof(LayerSize));
    const u32 Size = 4 + u32(m_Nodes.size()) * NodeBytes;
    F.w(Source.data(), LayerOffset - 4);
    F.w_u32(LayerSize - (Tail - NodesOffset) + Size);
    F.w(Source.data() + LayerOffset, NodesOffset - 4 - LayerOffset);
    F.w_u32(Size);
    F.w_u32(u32(m_Nodes.size()));
    for (const auto& Node : m_Nodes)
        Node.SaveStream(F, false);
    if (Tail < Source.size())
        F.w(Source.data() + Tail, u32(Source.size()) - Tail);
}

bool CAIMapPart::Load(LPCSTR Path, CInifile* Map, const u64* ProjectGuid)
{
    auto File = FS.r_open(Path);
    if (!File)
        return false;
    u32 Offset, Size;
    const bool Valid = (!ProjectGuid || (FindSceneChunk(*File, 0x7000, Offset, Size) &&
        Size == sizeof(u64) * 2 && !memcmp(ProjectGuid, File->pointer(), Size))) && LoadStream(*File, Map);
    FS.r_close(File);
    if (!Valid)
        return false;
    History.Clear();
    Modified();
    History.MarkSaved();
    return true;
}

bool CAIMapPart::Save(LPCSTR Path)
{
    if (!Available() || !Path || !*Path)
        return false;
    CMemoryWriter Data;
    SaveStream(Data);
    if (!Data.save_to(Path))
        return false;
    History.Push(Data, 64);
    History.MarkSaved();
    return true;
}

bool CAIMapPart::Export(LPCSTR Path) const
{
    if (!Path || !*Path || m_Nodes.empty() || m_Nodes.size() > (1u << MAX_NODE_BIT_COUNT) - 2)
        return false;
    CMemoryWriter F;
    F.open_chunk(E_AIMAP_CHUNK_VERSION);
    F.w_u16(E_AIMAP_VERSION);
    F.close_chunk();
    // Keep the original quantization box, including the zero-height case.
    F.open_chunk(E_AIMAP_CHUNK_BOX);
    F.w(&m_AIBBox, sizeof(m_AIBBox));
    F.close_chunk();
    F.open_chunk(E_AIMAP_CHUNK_PARAMS);
    F.w(&m_Params, sizeof(m_Params));
    F.close_chunk();
    F.open_chunk(E_AIMAP_CHUNK_NODES);
    F.w_u32(u32(m_Nodes.size()));
    for (const auto& Node : m_Nodes)
        Node.SaveStream(F, true);
    F.close_chunk();
    return F.save_to(Path);
}

bool CAIMapPart::Initialize(CMemoryWriter& Body, const u64 (&Project)[2])
{
    CMemoryWriter File;
    File.open_chunk(0x7000);
    File.w(Project, sizeof(Project));
    File.close_chunk();
    File.w_chunk(0x800d, Body.pointer(), Body.size());
    IReader Input(File.pointer(), int(File.size()));
    if (!LoadStream(Input, nullptr))
        return false;
    History.Clear();
    History.Push(File, 64);
    History.MarkSaved();
    return true;
}

bool CAIMapPart::Commit(CMemoryWriter& Body)
{
    if (!Available())
        return false;
    u32 OldSize;
    CopyMemory(&OldSize, Source.data() + LayerOffset - 4, sizeof(OldSize));
    CMemoryWriter File;
    File.w(Source.data(), LayerOffset - 4);
    File.w_u32(Body.size());
    File.w(Body.pointer(), Body.size());
    const auto End = LayerOffset + OldSize;
    if (End < Source.size())
        File.w(Source.data() + End, u32(Source.size() - End));
    IReader Data(File.pointer(), int(File.size()));
    if (!LoadStream(Data, nullptr))
        return false;
    History.Push(File, 64);
    return true;
}

void CAIMapPart::Modified()
{
    CMemoryWriter Data;
    SaveStream(Data);
    IReader Serialized(Data.pointer(), int(Data.size()));
    if (LoadStream(Serialized, nullptr))
        History.Push(Data, 64);
}

bool CAIMapPart::StepHistory(bool Forward)
{
    return History.Step(Forward, [this](IReader& Data) { return LoadStream(Data, nullptr); });
}

void CAIMapPart::SelectObjects(bool Flag)
{
    for (auto& Node : m_Nodes)
        Node.flags.set(SPackedAINode::flSelected, Flag);
}

void CAIMapPart::SelectNode(u32 Index, bool Selected)
{
    if (Index < m_Nodes.size())
        m_Nodes[Index].flags.set(SPackedAINode::flSelected, Selected);
}

void CAIMapPart::SelectNodesByLink(int Link)
{
    for (auto& Node : m_Nodes)
        Node.flags.set(SPackedAINode::flSelected, Node.Links() == Link);
}

void CAIMapPart::InvertSelection()
{
    for (auto& Node : m_Nodes)
        Node.flags.invert(SPackedAINode::flSelected);
}

int CAIMapPart::SelectionCount() const
{
    int Count = 0;
    for (const auto& Node : m_Nodes)
        if (Node.flags.is(SPackedAINode::flSelected))
            ++Count;
    return Count;
}

void CAIMapPart::RemoveSelection()
{
    // Resolve every reference before removing a node, including backward links.
    xr_vector<u32> Remap(m_Nodes.size());
    u32 Count = 0;
    for (u32 i = 0; i < m_Nodes.size(); ++i)
        Remap[i] = m_Nodes[i].flags.is(SPackedAINode::flSelected) ? SPackedAINode::InvalidNode : Count++;
    for (auto& Node : m_Nodes)
        for (auto& Link : Node.n)
            if (Link != SPackedAINode::InvalidNode)
                Link = Remap[Link];
    m_Nodes.erase(std::remove_if(m_Nodes.begin(), m_Nodes.end(),
        [](const SPackedAINode& Node) { return Node.flags.is(SPackedAINode::flSelected); }), m_Nodes.end());
}

bool CAIMapPart::SetLink(u32 Index, u32 Direction, u32 Target)
{
    if (Index >= m_Nodes.size() || Direction >= 4 || Target == Index ||
        (Target != SPackedAINode::InvalidNode && Target >= m_Nodes.size()))
        return false;
    if (Target != SPackedAINode::InvalidNode)
    {
        const int DX[] = { -1, 0, 1, 0 };
        const int DZ[] = { 0, 1, 0, -1 };
        if (m_Nodes[Index].x + DX[Direction] != m_Nodes[Target].x ||
            m_Nodes[Index].z + DZ[Direction] != m_Nodes[Target].z)
            return false;
    }
    m_Nodes[Index].n[Direction] = Target;
    return true;
}
