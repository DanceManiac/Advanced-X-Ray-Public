// Roman-n/HybridXRay e9e52c53, EditObjectIO.cpp and EditObject.h.
#include "EditObject.h"

static constexpr u32 EOBJ_CHUNK_OBJECT_BODY = 0x7777;
static constexpr u32 EOBJ_CHUNK_FLAGS = 0x0903;
static constexpr u32 EOBJ_CHUNK_VERSION = 0x0900;
static constexpr u32 EOBJ_CHUNK_BONES2 = 0x0921;
static constexpr u16 EOBJ_CURRENT_VERSION = 0x0010;

CEditableObject::~CEditableObject()
{
    ClearSMotions();
    for (auto Bone : m_Bones)
        xr_delete(Bone);
}

bool CEditableObject::ReadBones(IReader& Stream)
{
    CEditableObject Incoming(Materials);
    for (u32 Index = 0; IReader* Entry = Stream.open_chunk(Index); ++Index)
    {
        auto Bone = xr_new<CBone>();
        Incoming.m_Bones.push_back(Bone);
        Bone->EditorMaterials = &Materials;
        Bone->Load_1(*Entry);
        Entry->close();
    }
    if (!Incoming.PrepareBones())
        return false;
    m_Bones.swap(Incoming.m_Bones);
    return true;
}

void CEditableObject::WriteBones(IWriter& Stream)
{
    u32 Index = 0;
    for (auto Bone : m_Bones)
    {
        Stream.open_chunk(Index++);
        Bone->Save(Stream);
        Stream.close_chunk();
    }
}

static constexpr u32 EOBJ_CHUNK_EDITMESHES = 0x0910;
static constexpr u32 EOBJ_CHUNK_SURFACES = 0x0905;
static constexpr u32 EOBJ_CHUNK_SURFACES2 = 0x0906;
static constexpr u32 EOBJ_CHUNK_SURFACES3 = 0x0907;
static constexpr u32 EOBJ_CHUNK_SURFACES_XRLC = 0x0918;

bool CEditableObject::ReadSurfaces(IReader& Body)
{
    for (u32 Id : {EOBJ_CHUNK_SURFACES3, EOBJ_CHUNK_SURFACES2, EOBJ_CHUNK_SURFACES})
        if (Body.find_chunk(Id))
        {
            SurfaceVersion = Id;
            break;
        }
    if (!SurfaceVersion)
        return false;
    const u32 Size = Body.r_u32();
    if (!Size || Size > u32(Body.elapsed()) / 13)
        return false;
    m_Surfaces.resize(Size);
    for (auto& Surface : m_Surfaces)
    {
        Body.r_stringZ(Surface.Name);
        Body.r_stringZ(Surface.Shader);
        if (SurfaceVersion == EOBJ_CHUNK_SURFACES)
        {
            Surface.Flags.assign(Body.r_u8());
            Surface.FVF = Body.r_u32();
            Surface.Channels = Body.r_u32();
            Surface.ShaderXRLC = "default";
        }
        else
        {
            Body.r_stringZ(Surface.ShaderXRLC);
            if (SurfaceVersion == EOBJ_CHUNK_SURFACES3)
                Body.r_stringZ(Surface.GameMtl);
        }
        Body.r_stringZ(Surface.Texture);
        Body.r_stringZ(Surface.VMap);
        if (SurfaceVersion != EOBJ_CHUNK_SURFACES)
        {
            Surface.Flags.assign(Body.r_u32());
            Surface.FVF = Body.r_u32();
            Surface.Channels = Body.r_u32();
        }
    }
    LegacyXRLC = SurfaceVersion == EOBJ_CHUNK_SURFACES && Body.find_chunk(EOBJ_CHUNK_SURFACES_XRLC);
    if (LegacyXRLC)
        for (auto& Surface : m_Surfaces)
            Body.r_stringZ(Surface.ShaderXRLC);
    return true;
}

void CEditableObject::WriteSurfaces(IWriter& Stream)
{
    Stream.open_chunk(SurfaceVersion);
    Stream.w_u32(u32(m_Surfaces.size()));
    for (const auto& Surface : m_Surfaces)
    {
        Stream.w_stringZ(Surface.Name);
        Stream.w_stringZ(Surface.Shader);
        if (SurfaceVersion == EOBJ_CHUNK_SURFACES)
        {
            Stream.w_u8(u8(Surface.Flags.get()));
            Stream.w_u32(Surface.FVF);
            Stream.w_u32(Surface.Channels);
        }
        else
        {
            Stream.w_stringZ(Surface.ShaderXRLC);
            if (SurfaceVersion == EOBJ_CHUNK_SURFACES3)
                Stream.w_stringZ(Surface.GameMtl);
        }
        Stream.w_stringZ(Surface.Texture);
        Stream.w_stringZ(Surface.VMap);
        if (SurfaceVersion != EOBJ_CHUNK_SURFACES)
        {
            Stream.w_u32(Surface.Flags.get());
            Stream.w_u32(Surface.FVF);
            Stream.w_u32(Surface.Channels);
        }
    }
    Stream.close_chunk();
    if (LegacyXRLC)
    {
        Stream.open_chunk(EOBJ_CHUNK_SURFACES_XRLC);
        for (const auto& Surface : m_Surfaces)
            Stream.w_stringZ(Surface.ShaderXRLC);
        Stream.close_chunk();
    }
}

// HybridXRay EditObjectIO.cpp, animation and actor properties.
static constexpr u32 EOBJ_CHUNK_SMOTIONS = 0x0916;
static constexpr u32 EOBJ_CHUNK_SMOTIONS2 = 0x0924;
static constexpr u32 EOBJ_CHUNK_SMOTIONS3 = 0x0926;
static constexpr u32 EOBJ_CHUNK_BONEPARTS = 0x0919;
static constexpr u32 EOBJ_CHUNK_BONEPARTS2 = 0x0923;
static constexpr u32 EOBJ_CHUNK_CLASSSCRIPT = 0x0912;
static constexpr u32 EOBJ_CHUNK_ACTORTRANSFORM = 0x0920;
static constexpr u32 EOBJ_CHUNK_SCALE = 0x0927;
static constexpr u32 EOBJ_CHUNK_LODS = 0x0925;

static bool ActorChunk(u32 ID)
{
    switch (ID)
    {
    case EOBJ_CHUNK_FLAGS:
    case EOBJ_CHUNK_SMOTIONS:
    case EOBJ_CHUNK_SMOTIONS2:
    case EOBJ_CHUNK_SMOTIONS3:
    case EOBJ_CHUNK_BONEPARTS:
    case EOBJ_CHUNK_BONEPARTS2:
    case EOBJ_CHUNK_CLASSSCRIPT:
    case EOBJ_CHUNK_ACTORTRANSFORM:
    case EOBJ_CHUNK_SCALE:
    case EOBJ_CHUNK_LODS:
        return true;
    default:
        return false;
    }
}

bool CEditableObject::LoadBoneData(IReader& F)
{
    CEditableObject Incoming(Materials);
    for (u32 Index = 0; IReader* Entry = F.open_chunk(Index); ++Index)
    {
        auto Bone = xr_new<CBone>();
        Bone->EditorMaterials = &Materials;
        Bone->LoadData(*Entry);
        Entry->close();
        Incoming.m_Bones.push_back(Bone);
        if (Incoming.m_Bones.size() > m_Bones.size() || !Bone->Name().size())
            return false;
    }
    if (Incoming.m_Bones.empty() || Incoming.m_Bones.size() != m_Bones.size())
        return false;
    for (auto Bone : m_Bones)
        if (!Incoming.FindBoneByName(*Bone->Name()))
            return false;
    if (F.find_chunk(EOBJ_CHUNK_BONEPARTS2))
    {
        const auto Count = F.r_u32();
        if (Count > 4)
            return false;
        Incoming.m_BoneParts.resize(Count);
        for (auto& Part : Incoming.m_BoneParts)
        {
            F.r_stringZ(Part.alias);
            const auto Bones = F.r_u32();
            if (Bones > m_Bones.size())
                return false;
            Part.bones.resize(Bones);
            for (auto& Name : Part.bones)
                F.r_stringZ(Name);
        }
        if (Count && !Incoming.VerifyBoneParts())
            return false;
        m_BoneParts.swap(Incoming.m_BoneParts);
    }
    for (auto Bone : m_Bones)
        Bone->CopyData(Incoming.FindBoneByName(*Bone->Name()));
    return true;
}

void CEditableObject::SaveBoneData(IWriter& F)
{
    for (BoneIt b_it = m_Bones.begin(); b_it != m_Bones.end(); b_it++)
    {
        F.open_chunk(b_it - m_Bones.begin());
        (*b_it)->SaveData(F);
        F.close_chunk();
    }
    // save bone part
    F.open_chunk(EOBJ_CHUNK_BONEPARTS2);
    F.w_u32(m_BoneParts.size());
    for (BPIt bp_it = m_BoneParts.begin(); bp_it != m_BoneParts.end(); bp_it++)
    {
        F.w_stringZ(bp_it->alias.c_str());
        F.w_u32(bp_it->bones.size());
        for (RStringVec::iterator s_it = bp_it->bones.begin(); s_it != bp_it->bones.end(); s_it++)
            F.w_stringZ(*s_it);
    }
    F.close_chunk();
}

bool CEditableObject::ReadActorData(IReader& F)
{
    if (F.find_chunk(EOBJ_CHUNK_CLASSSCRIPT))
        F.r_stringZ(m_ClassScript);
    if (F.find_chunk(EOBJ_CHUNK_LODS))
        F.r_stringZ(m_LODs);
    if (const auto Size = F.find_chunk(EOBJ_CHUNK_ACTORTRANSFORM))
    {
        if (Size != 24 && Size != 32)
            return false;
        F.r_fvector3(a_vPosition);
        F.r_fvector3(a_vRotate);
        if (Size == 32)
        {
            a_vScale = F.r_float();
            a_vAdjustMass = !!F.r_u32();
        }
    }
    if (const auto Size = F.find_chunk(EOBJ_CHUNK_SCALE))
    {
        if (Size != 5)
            return false;
        a_vScale = F.r_float();
        a_vAdjustMass = !!F.r_u8();
    }
    if (const auto Size = F.find_chunk(EOBJ_CHUNK_SMOTIONS))
    {
        if (Size < 4)
            return false;
        const u32 Count = F.r_u32();
        if (Count > Size / 4)
            return false;
        for (u32 Index = 0; Index < Count; ++Index)
        {
            auto Motion = xr_new<CSMotion>();
            m_SMotions.push_back(Motion);
            if (!Motion->Load(F) || !CheckBoneCompliance(Motion))
                return false;
            Motion->SortBonesBySkeleton(m_Bones);
        }
    }
    if (F.find_chunk(EOBJ_CHUNK_SMOTIONS2))
    {
        m_objectFlags.set(eoSoCRefs, TRUE);
        shared_str Refs;
        F.r_stringZ(Refs);
        if (Refs.size())
            _SequenceToList(m_SMotionRefs, *Refs);
    }
    else if (const auto Size = F.find_chunk(EOBJ_CHUNK_SMOTIONS3))
    {
        m_objectFlags.set(eoSoCRefs, FALSE);
        if (Size < 4)
            return false;
        const u32 Count = F.r_u32();
        if (Count > Size - 4)
            return false;
        m_SMotionRefs.resize(Count);
        for (auto& Reference : m_SMotionRefs)
            F.r_stringZ(Reference);
    }

    OldParts = !!F.find_chunk(EOBJ_CHUNK_BONEPARTS);
    if (OldParts || F.find_chunk(EOBJ_CHUNK_BONEPARTS2))
    {
        const u32 Count = F.r_u32();
        if (Count > 4)
            return false;
        m_BoneParts.resize(Count);
        for (auto& Part : m_BoneParts)
        {
            F.r_stringZ(Part.alias);
            const u32 BoneCount = F.r_u32();
            if (BoneCount > m_Bones.size())
                return false;
            Part.bones.resize(BoneCount);
            for (auto& Bone : Part.bones)
            {
                if (OldParts)
                {
                    const u32 Index = F.r_u32();
                    if (Index >= m_Bones.size())
                        return false;
                    Bone = m_Bones[Index]->Name();
                }
                else
                    F.r_stringZ(Bone);
            }
        }
    }
    return true;
}

void CEditableObject::WriteActorData(IWriter& F)
{
    if (ShortFlags && m_objectFlags.flags <= 255)
    {
        u8 Flags = u8(m_objectFlags.flags);
        F.w_chunk(EOBJ_CHUNK_FLAGS, &Flags, sizeof(Flags));
    }
    else
        F.w_chunk(EOBJ_CHUNK_FLAGS, &m_objectFlags.flags, sizeof(m_objectFlags.flags));

    F.open_chunk(EOBJ_CHUNK_CLASSSCRIPT);
    F.w_stringZ(m_ClassScript);
    F.close_chunk();
    F.open_chunk(EOBJ_CHUNK_LODS);
    F.w_stringZ(m_LODs);
    F.close_chunk();

    if (!m_SMotions.empty())
    {
        F.open_chunk(EOBJ_CHUNK_SMOTIONS);
        F.w_u32(m_SMotions.size());

        for (SMotionIt s_it = m_SMotions.begin(); s_it != m_SMotions.end(); ++s_it)
            (*s_it)->Save(F);

        F.close_chunk();
    }
    // skeleton motions refs
    if (m_SMotionRefs.size())
    {
        if (!m_objectFlags.is(eoSoCRefs))
        {
            F.open_chunk(EOBJ_CHUNK_SMOTIONS3);
            F.w_u32(m_SMotionRefs.size());

            for (u32 i = 0; i < m_SMotionRefs.size(); ++i)
                F.w_stringZ(m_SMotionRefs[i].c_str());

            F.close_chunk();
        }
        else
        {
            F.open_chunk(EOBJ_CHUNK_SMOTIONS2);

            xr_string refs = m_SMotionRefs[0].c_str();
            for (u32 i = 1; i < m_SMotionRefs.size(); ++i)
            {
                refs += ",";
                refs += m_SMotionRefs[i].c_str();
            }
            F.w_stringZ(refs);

            F.close_chunk();
        }
    }

    // bone parts
    if (!m_BoneParts.empty())
    {
        F.open_chunk(OldParts ? EOBJ_CHUNK_BONEPARTS : EOBJ_CHUNK_BONEPARTS2);
        F.w_u32(m_BoneParts.size());
        for (BPIt bp_it = m_BoneParts.begin(); bp_it != m_BoneParts.end(); ++bp_it)
        {
            F.w_stringZ(bp_it->alias);
            F.w_u32(bp_it->bones.size());

            for (RStringVecIt s_it = bp_it->bones.begin(); s_it != bp_it->bones.end(); ++s_it)
                if (OldParts)
                    F.w_u32(FindBoneByNameIdx(**s_it));
                else
                    F.w_stringZ(s_it->c_str());
        }
        F.close_chunk();
    }

    if (IsDynamic())
    {
        F.open_chunk(EOBJ_CHUNK_ACTORTRANSFORM);
        F.w_fvector3(a_vPosition);
        F.w_fvector3(a_vRotate);
        F.close_chunk();
    }

    F.open_chunk(EOBJ_CHUNK_SCALE);
    F.w_float(a_vScale);
    F.w_u8(a_vAdjustMass);
    F.close_chunk();
}

bool CEditableObject::ReadBody(IReader& Body)
{
    ++GeometryRevision;
    CEditableObject Next(Materials);
    Body.seek(0);
    while (Body.elapsed() >= 8)
    {
        const auto Start = static_cast<const u8*>(Body.pointer());
        const u32 Id = Body.r_u32();
        const u32 Size = Body.r_u32();
        if (Size > u32(Body.elapsed()))
            return false;
        if (Id == EOBJ_CHUNK_FLAGS)
        {
            // Older editor objects (shadertest_sphere) use a single flags byte.
            Next.ShortFlags = Size == sizeof(u8);
            if (Size != sizeof(u32) && Size != sizeof(u8))
                return false;
            CopyMemory(&Next.m_objectFlags.flags, Body.pointer(), Size);
        }
        if (!ActorChunk(Id) && Id != EOBJ_CHUNK_BONES2 && Id != EOBJ_CHUNK_EDITMESHES &&
            Id != EOBJ_CHUNK_SURFACES && Id != EOBJ_CHUNK_SURFACES2 &&
            Id != EOBJ_CHUNK_SURFACES3 && Id != EOBJ_CHUNK_SURFACES_XRLC)
            Next.Extra.insert(Next.Extra.end(), Start, Start + 8 + Size);
        Body.advance(Size);
    }
    if (Body.elapsed() || Body.find_chunk(EOBJ_CHUNK_VERSION) < 2 ||
        Body.r_u16() != EOBJ_CURRENT_VERSION || !Next.ReadSurfaces(Body))
        return false;
    IReader* Meshes = Body.open_chunk(EOBJ_CHUNK_EDITMESHES);
    if (!Meshes)
        return false;
    bool Valid = true;
    for (u32 Index = 0; IReader* Entry = Meshes->open_chunk(Index); ++Index)
    {
        Next.m_Meshes.emplace_back();
        auto& Mesh = Next.m_Meshes.back();
        Valid = Mesh.LoadMesh(*Entry);
        Entry->close();
        for (auto& Surface : Mesh.SurfaceFaces())
        {
            const auto& List = Next.m_Surfaces;
            if (std::none_of(List.begin(), List.end(), [&](const CSurface& Item)
                { return !stricmp(*Item.Name, Surface.first.c_str()); }))
                Valid = false;
        }
        if (!Valid)
            break;
    }
    Meshes->close();
    if (!Valid || Next.m_Meshes.empty())
        return false;
    if (IReader* Bones = Body.open_chunk(EOBJ_CHUNK_BONES2))
    {
        Valid = Next.ReadBones(*Bones);
        Bones->close();
        if (!Valid)
            return false;
    }

    if (!Next.ReadActorData(Body))
        return false;
    m_ActiveSMotion = nullptr;
    m_SMParam = SAnimParams();
    m_SMotions.swap(Next.m_SMotions);
    m_BoneParts.swap(Next.m_BoneParts);
    m_SMotionRefs.swap(Next.m_SMotionRefs);
    OldParts = Next.OldParts;
    ShortFlags = Next.ShortFlags;
    m_ClassScript.swap(Next.m_ClassScript);
    m_LODs = Next.m_LODs;
    a_vPosition = Next.a_vPosition;
    a_vRotate = Next.a_vRotate;
    a_vScale = Next.a_vScale;
    a_vAdjustMass = Next.a_vAdjustMass;
    m_Bones.swap(Next.m_Bones);
    m_Meshes.swap(Next.m_Meshes);
    m_Surfaces.swap(Next.m_Surfaces);
    Extra.swap(Next.Extra);
    m_objectFlags = Next.m_objectFlags;
    SurfaceVersion = Next.SurfaceVersion;
    LegacyXRLC = Next.LegacyXRLC;
    return true;
}

void CEditableObject::WriteBody(IWriter& Stream)
{
    Stream.w(Extra.data(), u32(Extra.size()));
    WriteActorData(Stream);
    Stream.open_chunk(EOBJ_CHUNK_EDITMESHES);
    u32 Index = 0;
    for (auto& Mesh : m_Meshes)
    {
        Stream.open_chunk(Index++);
        Mesh.SaveMesh(Stream);
        Stream.close_chunk();
    }
    Stream.close_chunk();
    WriteSurfaces(Stream);
    if (!m_Bones.empty())
    {
        Stream.open_chunk(EOBJ_CHUNK_BONES2);
        WriteBones(Stream);
        Stream.close_chunk();
    }
}

bool CEditableObject::Load(LPCSTR Filename)
{
    IReader* File = Filename && *Filename ? FS.r_open(Filename) : nullptr;
    if (!File)
        return false;
    bool Loaded = false;
    if (File->length() >= 8 && File->r_u32() == EOBJ_CHUNK_OBJECT_BODY &&
        File->r_u32() == File->length() - 8)
    {
        IReader Body(File->pointer(), File->elapsed());
        Loaded = ReadBody(Body);
    }
    FS.r_close(File);
    if (Loaded)
    {
        m_Name = Filename;
        m_ObjectVersion = int(FS.get_file_age(Filename));
        History.Clear();
        Modified();
        History.MarkSaved();
    }
    return Loaded;
}

bool CEditableObject::Save(LPCSTR Filename)
{
    if (!Filename || !*Filename || m_Meshes.empty())
        return false;
    CMemoryWriter Stream;
    Stream.open_chunk(EOBJ_CHUNK_OBJECT_BODY);
    WriteBody(Stream);
    Stream.close_chunk();
    if (!Stream.save_to(Filename))
        return false;
    Modified();
    History.MarkSaved();
    return true;
}

bool CEditableObject::TranslateMesh(size_t Index, const Fvector& Delta)
{
    if (Index >= m_Meshes.size() || !_valid(Delta))
        return false;
    m_Meshes[Index].Translate(Delta);
    Modified();
    return true;
}

bool CEditableObject::SetTexture(size_t Index, LPCSTR Name)
{
    if (Index >= m_Surfaces.size() || !Name || !*Name)
        return false;
    m_Surfaces[Index].Texture = Name;
    Modified();
    return true;
}

void CEditableObject::Modified()
{
    ++GeometryRevision;
    CMemoryWriter State;
    WriteBody(State);
    History.Push(State, 64);
}

bool CEditableObject::StepHistory(bool Forward)
{
    return History.Step(Forward, [this](IReader& State) { return ReadBody(State); });
}
