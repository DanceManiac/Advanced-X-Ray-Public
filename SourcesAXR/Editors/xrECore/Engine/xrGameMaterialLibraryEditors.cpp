// Adapted from Roman-n/HybridXRay e9e52c53, editor-side data only.
#include "../../../xrCore/xrCore.h"
#include "xrGameMaterialLibraryEditors.h"
void                                    xrGameMaterialLibraryEditors::CopyMtlPairs(SDKMaterial* from, SDKMaterial* to)
{
    for (SDKMaterialIt m1_it = materials.begin(); m1_it != materials.end(); ++m1_it)
    {
        SDKMaterial*     M1     = *m1_it;
        SDKMaterialPair* p_from = GetMaterialPair(from->GetID(), M1->GetID());
        SDKMaterialPair* p_to   = GetMaterialPair(to->GetID(), M1->GetID());

        if (p_from && p_to)
            static_cast<SGameMtlPairEditor*>(p_to)->CopyFrom(static_cast<SGameMtlPairEditor*>(p_from));
    }
}

BOOL xrGameMaterialLibraryEditors::UpdateMtlPairs(SDKMaterial* src)
{
    BOOL      bRes = FALSE;
    SDKMaterial* M0   = src;
    for (SDKMaterialIt m1_it = materials.begin(); m1_it != materials.end(); ++m1_it)
    {
        SDKMaterial*     M1   = *m1_it;
        SDKMaterialPairIt p_it = GetMaterialPairIt(M0->GetID(), M1->GetID());
        if ((!M0->Flags.is(SGameMtlEditor::flDynamic)) && (!M1->Flags.is(SGameMtlEditor::flDynamic)))
        {
            R_ASSERT(p_it == material_pairs.end());
            continue;
        }
        else
        {
            if (p_it == material_pairs.end())
            {
                // create pair
                CreateMaterialPair(M0->GetID(), M1->GetID(), 0);
                bRes = TRUE;
            }
        }
    }
    return bRes;
}

BOOL xrGameMaterialLibraryEditors::UpdateMtlPairs()
{
    BOOL bRes = FALSE;
    for (SDKMaterialIt m0_it = materials.begin(); m0_it != materials.end(); m0_it++)
        if (UpdateMtlPairs(*m0_it))
            bRes = TRUE;
    return bRes;
}

xrGameMaterialLibraryEditors::xrGameMaterialLibraryEditors() {}

xrGameMaterialLibraryEditors::~xrGameMaterialLibraryEditors() { Unload(); }

SDKMaterial* xrGameMaterialLibraryEditors::AppendMaterial(SDKMaterial* parent)
{
    SDKMaterial* M = xr_new<SGameMtlEditor>();
    if (parent)
        *M = *parent;   // base params

    M->ID = material_index++;

    materials.push_back(M);
    UpdateMtlPairs(M);
    if (parent)
        CopyMtlPairs(parent, M);
    return M;
}
void xrGameMaterialLibraryEditors::RemoveMaterial(LPCSTR name)
{
    // find material
    SDKMaterialIt rem_it = GetMaterialIt(name);
    R_ASSERT(rem_it != materials.end());
    // remove dependent pairs
    RemoveMaterialPair((*rem_it)->GetID());
    // destroy material
    xr_delete(*rem_it);
    materials.erase(rem_it);
}
//------------------------------------------------------------------------------
// material library routines
//------------------------------------------------------------------------------
LPCSTR xrGameMaterialLibraryEditors::MtlPairToName(int mtl0, int mtl1)
{
    static string512 buf;
    SDKMaterial*        M0 = GetMaterialByID(mtl0);
    R_ASSERT(M0);
    SDKMaterial* M1 = GetMaterialByID(mtl1);
    R_ASSERT(M1);
    string256 buf0, buf1;
    strcpy(buf0, *M0->m_Name);
    _ChangeSymbol(buf0, '\\', '/');
    strcpy(buf1, *M1->m_Name);
    _ChangeSymbol(buf1, '\\', '/');
    sprintf(buf, "%s \\ %s", buf0, buf1);
    return buf;
}
void xrGameMaterialLibraryEditors::NameToMtlPair(LPCSTR name, int& mtl0, int& mtl1)
{
    string256 buf0, buf1;
    if (_GetItemCount(name, '\\') < 2)
    {
        mtl0 = GAMEMTL_NONE_ID;
        mtl1 = GAMEMTL_NONE_ID;
        return;
    }
    _GetItem(name, 0, buf0, '\\');
    _GetItem(name, 1, buf1, '\\');
    _ChangeSymbol(buf0, '/', '\\');
    _ChangeSymbol(buf1, '/', '\\');
    SDKMaterial* M0 = GetMaterial(buf0);
    mtl0         = M0 ? M0->GetID() : GAMEMTL_NONE_ID;
    SDKMaterial* M1 = GetMaterial(buf1);
    mtl1         = M1 ? M1->GetID() : GAMEMTL_NONE_ID;
}
void xrGameMaterialLibraryEditors::MtlNameToMtlPair(LPCSTR name, int& mtl0, int& mtl1)
{
    string256 buf;
    SDKMaterial* M0 = GetMaterial(_GetItem(name, 0, buf, ','));
    R_ASSERT(M0);
    mtl0         = M0->GetID();
    SDKMaterial* M1 = GetMaterial(_GetItem(name, 1, buf, ','));
    R_ASSERT(M1);
    mtl1 = M1->GetID();
}

SDKMaterialPair* xrGameMaterialLibraryEditors::CreateMaterialPair(int m0, int m1, SDKMaterialPair* parent)
{
    SGameMtlPairEditor* M = xr_new<SGameMtlPairEditor>(this);
    if (parent)
    {
        M->ID_parent = parent->ID;
        M->OwnProps.zero();
    }
    M->ID = material_pair_index++;
    M->SetPair(m0, m1);
    material_pairs.push_back(M);
    return M;
}
SDKMaterialPair* xrGameMaterialLibraryEditors::AppendMaterialPair(int m0, int m1, SDKMaterialPair* parent)
{
    SDKMaterialPair* S = GetMaterialPair(m0, m1);
    if (!S)
    {
        return CreateMaterialPair(m0, m1, parent);
    }
    else
    {
        return S;
    }
}
void xrGameMaterialLibraryEditors::RemoveMaterialPair(LPCSTR name)
{
    int mtl0, mtl1;
    NameToMtlPair(name, mtl0, mtl1);
    RemoveMaterialPair(mtl0, mtl1);
}
void xrGameMaterialLibraryEditors::RemoveMaterialPair(SDKMaterialPairIt rem_it)
{
    if (rem_it == material_pairs.end())
        return;
    // delete parent dependent
    for (SDKMaterialPairIt it = material_pairs.begin(); it != material_pairs.end(); it++)
        if ((*it)->ID_parent == (*rem_it)->ID)
        {
            // transfer parented props to child
            static_cast<SGameMtlPairEditor*>(*it)->TransferFromParent(static_cast<SGameMtlPairEditor*>(*rem_it));
            // reset parenting
            (*it)->ID_parent = -1;
        }
    // erase from list and remove physically
    xr_delete(*rem_it);
    material_pairs.erase(rem_it);
}
void xrGameMaterialLibraryEditors::RemoveMaterialPair(int mtl)
{
    for (int i = 0; i < (int)material_pairs.size(); i++)
    {
        SDKMaterialPairIt it = material_pairs.begin() + i;
        if (((*it)->mtl0 == mtl) || ((*it)->mtl1 == mtl))
        {
            RemoveMaterialPair(it);
            i--;
        }
    }
}
void xrGameMaterialLibraryEditors::RemoveMaterialPair(int mtl0, int mtl1)
{
    SDKMaterialPairIt rem_it = GetMaterialPairIt(mtl0, mtl1);
    if (rem_it == material_pairs.end())
        return;
    RemoveMaterialPair(rem_it);
}
SDKMaterialPairIt xrGameMaterialLibraryEditors::GetMaterialPairIt(int id)
{
    for (SDKMaterialPairIt it = material_pairs.begin(); it != material_pairs.end(); it++)
        if ((*it)->ID == id)
            return it;
    return material_pairs.end();
}
SGameMtlPairEditor* xrGameMaterialLibraryEditors::GetMaterialPair(int id)
{
    SDKMaterialPairIt it = GetMaterialPairIt(id);
    return static_cast<SGameMtlPairEditor*>(it != material_pairs.end() ? *it : 0);
}
SDKMaterialPairIt xrGameMaterialLibraryEditors::GetMaterialPairIt(u16 mtl0, u16 mtl1)
{
    for (SDKMaterialPairIt it = material_pairs.begin(); it != material_pairs.end(); it++)
        if ((*it)->IsPair(mtl0, mtl1))
            return it;
    return material_pairs.end();
}
SDKMaterialPair* xrGameMaterialLibraryEditors::GetMaterialPair(u16 mtl0, u16 mtl1)
{
    SDKMaterialPairIt it = GetMaterialPairIt(mtl0, mtl1);
    return it != material_pairs.end() ? *it : 0;
}
SGameMtlPairEditor* xrGameMaterialLibraryEditors::GetMaterialPair(LPCSTR name)
{
    if (name && name[0])
    {
        int mtl0, mtl1;
        NameToMtlPair(name, mtl0, mtl1);
        SDKMaterialPairIt it = GetMaterialPairIt(mtl0, mtl1);
        return static_cast<SGameMtlPairEditor*>(it != material_pairs.end() ? *it : 0);
    }
    return 0;
}

void xrGameMaterialLibraryEditors::Load()
{
    TryReload();
}

bool xrGameMaterialLibraryEditors::TryReload()
{
    string_path name;
    if (!FS.exist(name, "$sdk_library$", GAMEMTL_FILENAME))
    {
        Log("! Can't find game material file: ", name);
        return false;
    }

    IReader* F = FS.r_open(name);
    if (!F)
        return false;
    const bool Loaded = ReadLibrary(*F);
    FS.r_close(F);
    if (!Loaded)
        Log("! Invalid game material library: ", name);
    return Loaded;
}

bool xrGameMaterialLibraryEditors::ReadLibrary(IReader& fs, bool AllowEmpty)
{
    if (fs.find_chunk(GAMEMTLS_CHUNK_VERSION) != sizeof(u16) || fs.r_u16() != GAMEMTL_CURRENT_VERSION ||
        fs.find_chunk(GAMEMTLS_CHUNK_AUTOINC) != 2 * sizeof(u32))
    {
        return false;
    }

    const int NextMaterial = fs.r_u32();
    const int NextPair = fs.r_u32();
    SDKMaterialVec Materials;
    SDKMaterialPairVec Pairs;

    IReader* OBJ = fs.open_chunk(GAMEMTLS_CHUNK_MTLS);
    if (OBJ)
    {
        u32 count;
        for (IReader* O = OBJ->open_chunk_iterator(count); O; O = OBJ->open_chunk_iterator(count, O))
        {
            SDKMaterial* M = xr_new<SGameMtlEditor>();
            M->Load(*O);
            Materials.push_back(M);
        }
        OBJ->close();
    }

    OBJ = fs.open_chunk(GAMEMTLS_CHUNK_MTLS_PAIR);
    if (OBJ)
    {
        u32 count;
        for (IReader* O = OBJ->open_chunk_iterator(count); O; O = OBJ->open_chunk_iterator(count, O))
        {
            SDKMaterialPair* M = xr_new<SGameMtlPairEditor>(this);
            M->Load(*O);
            Pairs.push_back(M);
        }
        OBJ->close();
    }
    // Validate the staged parent graph before it can be used by Save or SetParent.
    xr_map<int, int> Parents;
    bool Valid = !Materials.empty() || (AllowEmpty && Pairs.empty());
    for (auto Pair : Pairs)
        if (!Parents.insert(std::make_pair(Pair->GetID(), Pair->GetParent())).second)
            Valid = false;
    for (auto Pair : Pairs)
    {
        int Id = Pair->GetParent();
        for (size_t Depth = 0; Valid && Id != -1; ++Depth)
        {
            auto Parent = Parents.find(Id);
            if (Depth >= Pairs.size() || Parent == Parents.end())
                Valid = false;
            else
                Id = Parent->second;
        }
    }
    if (!Valid)
    {
        for (auto Material : Materials)
            xr_delete(Material);
        for (auto Pair : Pairs)
            xr_delete(Pair);
        return false;
    }

    Unload();
    materials.swap(Materials);
    material_pairs.swap(Pairs);
    material_index = NextMaterial;
    material_pair_index = NextPair;
    return true;
}

bool xrGameMaterialLibraryEditors::Save()
{
    R_ASSERT(FALSE == UpdateMtlPairs());
    // save
    CMemoryWriter fs;
    WriteLibrary(fs);
    string_path fn;
    FS.update_path(fn, "$sdk_library$", GAMEMTL_FILENAME);
    return fs.save_to(fn);
}

void xrGameMaterialLibraryEditors::WriteLibrary(IWriter& fs)
{
    fs.open_chunk(GAMEMTLS_CHUNK_VERSION);
    fs.w_u16(GAMEMTL_CURRENT_VERSION);
    fs.close_chunk();

    fs.open_chunk(GAMEMTLS_CHUNK_AUTOINC);
    fs.w_u32(material_index);
    fs.w_u32(material_pair_index);
    fs.close_chunk();

    fs.open_chunk(GAMEMTLS_CHUNK_MTLS);
    int count = 0;
    for (SDKMaterialIt m_it = materials.begin(); m_it != materials.end(); m_it++)
    {
        fs.open_chunk(count++);
        (*m_it)->Save(fs);
        fs.close_chunk();
    }
    fs.close_chunk();

    fs.open_chunk(GAMEMTLS_CHUNK_MTLS_PAIR);
    count = 0;
    for (SDKMaterialPairIt p_it = material_pairs.begin(); p_it != material_pairs.end(); p_it++)
    {
        fs.open_chunk(count++);
        (*p_it)->Save(fs);
        fs.close_chunk();
    }
    fs.close_chunk();
}
//------------------------------------------------------------------------------
// material routines
//------------------------------------------------------------------------------
SGameMtlPairEditor* SGameMtlPairEditor::GetLastParentValue(u32 Flag)
{
    auto Library = static_cast<xrGameMaterialLibraryEditors*>(m_Owner);
    auto Current = this;
    while (Current && Current->GetParent() != -1 && !Current->OwnProps.is(Flag))
        Current = Library->GetMaterialPair(Current->GetParent());
    return Current;
}

BOOL SGameMtlPairEditor::SetParent(int parent)
{
    auto Library = static_cast<xrGameMaterialLibraryEditors*>(m_Owner);
    for (int Id = parent; Id != -1; )
    {
        auto Pair = Library->GetMaterialPair(Id);
        if (!Pair || Pair == this)
            return FALSE;
        Id = Pair->GetParent();
    }
    ID_parent = parent;
    if (GAMEMTL_NONE_ID == ID_parent)
    {
        OwnProps.one();
    }
    else
    {
        OwnProps.zero();
        OwnProps.set(flBreakingSounds, BreakingSounds.size());
        OwnProps.set(flStepSounds, StepSounds.size());
        OwnProps.set(flCollideSounds, CollideSounds.size());
        OwnProps.set(flCollideParticles, CollideParticles.size());
        OwnProps.set(flCollideMarks, CollideMarks.size());
    }
    return TRUE;
}
void SGameMtlPairEditor::TransferFromParent(SGameMtlPairEditor* parent)
{
    R_ASSERT(parent);
    if (!OwnProps.is(flBreakingSounds))
        BreakingSounds = parent->BreakingSounds;
    if (!OwnProps.is(flStepSounds))
        StepSounds = parent->StepSounds;
    if (!OwnProps.is(flCollideSounds))
        CollideSounds = parent->CollideSounds;
    if (!OwnProps.is(flCollideParticles))
        CollideParticles = parent->CollideParticles;
    if (!OwnProps.is(flCollideMarks))
        CollideMarks = parent->CollideMarks;
}

void SGameMtlPairEditor::CopyFrom(SGameMtlPairEditor* parent)
{
    R_ASSERT(parent);
    OwnProps         = parent->OwnProps;
    ID_parent        = parent->ID_parent;

    BreakingSounds   = parent->BreakingSounds;

    StepSounds       = parent->StepSounds;

    CollideSounds    = parent->CollideSounds;

    CollideParticles = parent->CollideParticles;

    CollideMarks     = parent->CollideMarks;
}

SGameMtlPairEditor::SGameMtlPairEditor(xrGameMaterialLibraryInterface* owner): SDKMaterialPair(owner)
{
}
SGameMtlEditor::SGameMtlEditor() {}

SGameMtlEditor::~SGameMtlEditor() {}

//------------------------------------------------------------------------------
// IO - routines
//------------------------------------------------------------------------------
void SGameMtlEditor::Save(IWriter& fs)
{
    Flags.set(flSlowDown, !fis_zero(1.f - fFlotationFactor, EPS_L));
    Flags.set(flShootable, fis_zero(fShootFactor, EPS_L));
    Flags.set(flTransparent, fis_zero(fVisTransparencyFactor, EPS_L));
    Flags.set(flInjurious, !fis_zero(fInjuriousSpeed, EPS_L));

    fs.open_chunk(GAMEMTL_CHUNK_MAIN);
    fs.w_u32(ID);
    fs.w_stringZ(m_Name);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_DESC);
    fs.w_stringZ(m_Desc);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_FLAGS);
    fs.w_u32(Flags.get());
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_PHYSICS);
    fs.w_float(fPHFriction);
    fs.w_float(fPHDamping);
    fs.w_float(fPHSpring);
    fs.w_float(fPHBounceStartVelocity);
    fs.w_float(fPHBouncing);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_FACTORS);
    fs.w_float(fShootFactor);
    fs.w_float(fBounceDamageFactor);
    fs.w_float(fVisTransparencyFactor);
    fs.w_float(fSndOcclusionFactor);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_FACTORS_MP);
    fs.w_float(fShootFactorMP);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_FLOTATION);
    fs.w_float(fFlotationFactor);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_INJURIOUS);
    fs.w_float(fInjuriousSpeed);
    fs.close_chunk();

    fs.open_chunk(GAMEMTL_CHUNK_DENSITY);
    fs.w_float(fDensityFactor);
    fs.close_chunk();
}

void SGameMtlPairEditor::Load(IReader& fs)
{
    shared_str buf;

    R_ASSERT(fs.find_chunk(GAMEMTLPAIR_CHUNK_PAIR));
    mtl0      = fs.r_u32();
    mtl1      = fs.r_u32();
    ID        = fs.r_u32();
    ID_parent = fs.r_u32();
    OwnProps.assign(fs.r_u32());

    R_ASSERT(fs.find_chunk(GAMEMTLPAIR_CHUNK_BREAKING));
    fs.r_stringZ(buf);
    BreakingSounds = *buf;

    R_ASSERT(fs.find_chunk(GAMEMTLPAIR_CHUNK_STEP));
    fs.r_stringZ(buf);
    StepSounds = *buf;

    R_ASSERT(fs.find_chunk(GAMEMTLPAIR_CHUNK_COLLIDE));
    fs.r_stringZ(buf);
    CollideSounds = *buf;
    fs.r_stringZ(buf);
    CollideParticles = *buf;
    fs.r_stringZ(buf);
    CollideMarks = *buf;
}

void SGameMtlPairEditor::Save(IWriter& fs)
{
    fs.open_chunk(GAMEMTLPAIR_CHUNK_PAIR);
    fs.w_u32(mtl0);
    fs.w_u32(mtl1);
    fs.w_u32(ID);
    fs.w_u32(ID_parent);
    fs.w_u32(OwnProps.get());
    fs.close_chunk();

    // copy from parent
    if (ID_parent != GAMEMTL_NONE_ID)
    {
        SGameMtlPairEditor* P;
        if ((0 != (P = GetLastParentValue(flBreakingSounds))) && (P != this))
            BreakingSounds = P->BreakingSounds;
        if ((0 != (P = GetLastParentValue(flStepSounds))) && (P != this))
            StepSounds = P->StepSounds;
        if ((0 != (P = GetLastParentValue(flCollideSounds))) && (P != this))
            CollideSounds = P->CollideSounds;
        if ((0 != (P = GetLastParentValue(flCollideParticles))) && (P != this))
            CollideParticles = P->CollideParticles;
        if ((0 != (P = GetLastParentValue(flCollideMarks))) && (P != this))
            CollideMarks = P->CollideMarks;
    }
    /*
        else{
            OwnProps.zero();
            if (!BreakingSounds.IsEmpty())	OwnProps.set(flBreakingSounds,TRUE);
            if (!StepSounds.IsEmpty())		OwnProps.set(flStepSounds,TRUE);
            if (!CollideSounds.IsEmpty())	OwnProps.set(flCollideSounds,TRUE);
            if (!CollideParticles.IsEmpty())OwnProps.set(flCollideParticles,TRUE);
            if (!CollideMarks.IsEmpty())	OwnProps.set(flCollideMarks,TRUE);
        }
    */
    // save
    fs.open_chunk(GAMEMTLPAIR_CHUNK_BREAKING);
    fs.w_stringZ(BreakingSounds);
    fs.close_chunk();

    fs.open_chunk(GAMEMTLPAIR_CHUNK_STEP);
    fs.w_stringZ(StepSounds);
    fs.close_chunk();

    fs.open_chunk(GAMEMTLPAIR_CHUNK_COLLIDE);
    fs.w_stringZ(CollideSounds);
    fs.w_stringZ(CollideParticles);
    fs.w_stringZ(CollideMarks);
    fs.close_chunk();
}

SGameMtlPairEditor::~SGameMtlPairEditor() {}
