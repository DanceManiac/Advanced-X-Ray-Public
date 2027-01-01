// Roman-n/HybridXRay e9e52c53, GroupObject.cpp, GroupObjectUtils.cpp and ESceneFogVolumeTools.cpp.
#include "../../../xrCore/xrCore.h"
#include "GroupObject.h"

bool EFogVolumeData::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    if (!ReadSection(Ini, Section, 15))
        return false;
    const u32 Version = Ini.r_u32(Section, "version");
    if (Version > 2)
        return false;
    if (Version > 0)
    {
        // The original SDK uses this spelling on disk.
        if (!Ini.line_exist(Section, "folume_type") || !Ini.line_exist(Section, "group_id"))
            return false;
        m_volumeType = Ini.r_u8(Section, "folume_type");
        m_group_id = Ini.r_u32(Section, "group_id");
    }
    if (Version > 1 && m_volumeType == fvEmitter)
    {
        if (!Ini.line_exist(Section, "profile"))
            return false;
        m_volume_profile = Ini.r_string(Section, "profile");
    }
    return m_volumeType == fvOcclusion || (m_volumeType == fvEmitter &&
        m_volume_profile.size() && m_volume_profile.size() < 256);
}

void EFogVolumeData::SaveLTX(CInifile& Ini, LPCSTR Section) const
{
    WriteSection(Ini, Section, 15, 2);
    Ini.w_u8(Section, "folume_type", m_volumeType);
    Ini.w_u32(Section, "group_id", m_group_id);
    if (m_volumeType == fvEmitter)
        Ini.w_string(Section, "profile", *m_volume_profile);
    else if (Ini.line_exist(Section, "profile"))
        Ini.remove_line(Section, "profile");
}

bool CGroupObjectData::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    if (!CCustomObjectData::LoadLTX(Ini, Section) || Ini.r_u32(Section, "clsid") != 0 ||
        Ini.r_u32(Section, "version") != 0x12 || !Ini.line_exist(Section, "ingroup_count") ||
        !Ini.line_exist(Section, "ref_name"))
        return false;
    ReadSections(Ini, Section);
    Members.clear();
    Reference = Ini.r_string(Section, "ref_name");
    const u32 Count = Ini.r_u32(Section, "ingroup_count");
    if (Count > Ini.section_count())
        return false;
    Members.reserve(Count);
    for (u32 i = 0; i < Count; ++i)
    {
        string128 Key;
        xr_sprintf(Key, "%s_ingroup_%u", Section, i);
        if (!Ini.line_exist(Key, "clsid"))
            return false;
        auto& Item = Members.emplace_back();
        switch (Ini.r_u32(Key, "clsid"))
        {
        case 1: Item.emplace<CGlowData>(); break;
        case 2: Item.emplace<CCustomObjectData>(); break;
        case 3: Item.emplace<CLightData>(); break;
        case 4: Item.emplace<CEditShapeData>(); break;
        case 5: Item.emplace<ESoundSourceData>(); break;
        case 6: Item.emplace<CSpawnPointData>(); break;
        case 10: Item.emplace<ESoundEnvironmentData>(); break;
        case 11: Item.emplace<EParticlesObjectData>(); break;
        case 15: Item.emplace<EFogVolumeData>(); break;
        default: return false;
        }
        if (!std::visit([&](auto& Value) { return Value.LoadLTX(Ini, Key); }, Item))
            return false;
    }
    return true;
}

void CGroupObjectData::SaveLTX(CInifile& Ini, LPCSTR Section) const
{
    WriteSections(Ini, Section);
    Ini.w_string(Section, "name", *Name);
    Ini.w_string(Section, "ref_name", Reference.size() ? *Reference : "");
    Ini.w_u32(Section, "ingroup_count", u32(Members.size()));
    CCustomObjectData::SaveLTX(Ini, Section);
    for (u32 i = 0; i < Members.size(); ++i)
    {
        string128 Key;
        xr_sprintf(Key, "%s_ingroup_%u", Section, i);
        std::visit([&](const auto& Value)
        {
            Value.SaveLTX(Ini, Key);
        }, Members[i]);
    }
}

CCustomObjectData& CGroupObjectData::Child(size_t Index)
{
    return std::visit([](auto& Value) -> CCustomObjectData& { return Value; }, Members[Index]);
}

static Fmatrix GroupTransform(const Fvector& P, const Fvector& R, const Fvector& S)
{
    Fmatrix Rotation, Scaling, Translation, RP, Result;
    Rotation.setXYZ(R);
    Scaling.scale(S);
    Translation.translate(P);
    RP.mul(Translation, Rotation);
    Result.mul(RP, Scaling);
    return Result;
}

bool CGroupObjectData::SetTransform(const Fvector& P, const Fvector& R, const Fvector& S)
{
    if (!_valid(P) || !_valid(R) || !_valid(S) || S.x <= 0 || S.y <= 0 || S.z <= 0 ||
        _abs(Scale.x * Scale.y * Scale.z) < EPS_S)
        return false;
    Fmatrix Previous;
    Previous.invert(GroupTransform(Position, Rotation, Scale));
    const auto Transform = GroupTransform(P, R, S);
    Fvector DR, DS;
    DR.sub(R, Rotation);
    DS.sub(S, Scale);
    for (u32 i = 0; i < Members.size(); ++i)
    {
        auto& Object = Child(i);
        Previous.transform_tiny(Object.Position);
        Transform.transform_tiny(Object.Position);
        Object.Rotation.add(DR);
        Object.Scale.add(DS);
    }
    Position = P;
    Rotation = R;
    Scale = S;
    return true;
}
