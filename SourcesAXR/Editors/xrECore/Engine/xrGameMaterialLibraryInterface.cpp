// Adapted from Roman-n/HybridXRay e9e52c53, editor-side data only.
#include "../../../xrCore/xrCore.h"
#include "xrGameMaterialLibraryInterface.h"
SDKMaterial::SDKMaterial()
{
    ID     = -1;
    m_Name = "unknown";
    Flags.zero();
    // factors
    fFlotationFactor       = 1.f;
    fShootFactor           = 0.f;
    fShootFactorMP         = 0.f;
    fBounceDamageFactor    = 1.f;
    fInjuriousSpeed        = 0.f;
    fVisTransparencyFactor = 0.f;
    fSndOcclusionFactor    = 0.f;
    // physics
    fPHFriction            = 1.f;
    fPHDamping             = 1.f;
    fPHSpring              = 1.f;
    fPHBounceStartVelocity = 0.f;
    fPHBouncing            = 0.1f;
    fDensityFactor         = 0.0f;
}

SDKMaterial::~SDKMaterial() {}
void SDKMaterial::Load(IReader& fs)
{
    R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_MAIN));
    ID = fs.r_u32();
    fs.r_stringZ(m_Name);

    if (fs.find_chunk(GAMEMTL_CHUNK_DESC))
    {
        fs.r_stringZ(m_Desc);
    }

    R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_FLAGS));
    Flags.assign(fs.r_u32());

    R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_PHYSICS));
    fPHFriction            = fs.r_float();
    fPHDamping             = fs.r_float();
    fPHSpring              = fs.r_float();
    fPHBounceStartVelocity = fs.r_float();
    fPHBouncing            = fs.r_float();

    R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_FACTORS));
    fShootFactor           = fs.r_float();
    fBounceDamageFactor    = fs.r_float();
    fVisTransparencyFactor = fs.r_float();
    fSndOcclusionFactor    = fs.r_float();

    if (fs.find_chunk(GAMEMTL_CHUNK_FACTORS_MP))
        fShootFactorMP = fs.r_float();
    else
        fShootFactorMP = fShootFactor;

    if (fs.find_chunk(GAMEMTL_CHUNK_FLOTATION))
        fFlotationFactor = fs.r_float();

    if (fs.find_chunk(GAMEMTL_CHUNK_INJURIOUS))
        fInjuriousSpeed = fs.r_float();

    if (fs.find_chunk(GAMEMTL_CHUNK_DENSITY))
        fDensityFactor = fs.r_float();
}
xrGameMaterialLibraryInterface::xrGameMaterialLibraryInterface() {}

xrGameMaterialLibraryInterface::~xrGameMaterialLibraryInterface() {}
SDKMaterialPair::SDKMaterialPair(xrGameMaterialLibraryInterface* owner)
{
    mtl0      = -1;
    mtl1      = -1;
    ID        = -1;
    ID_parent = -1;
    m_Owner   = owner;
    OwnProps.one();
}
