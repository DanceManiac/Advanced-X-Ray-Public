// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/StaticObject/SceneObjectIO.cpp
#include "SceneObject.h"
#include "../../UI_LevelMain.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"

#define SCENEOBJ_CURRENT_VERSION 0x0012

#define SCENEOBJ_CHUNK_VERSION   0x0900
#define SCENEOBJ_CHUNK_REFERENCE 0x0902
#define SCENEOBJ_CHUNK_PLACEMENT 0x0904
#define SCENEOBJ_CHUNK_FLAGS     0x0905
#define SCENEOBJ_CHUNK_SURFACE   0x0906


bool CSceneObject::LoadLTX(CInifile& Ini, LPCSTR Section)
{
    CSceneObjectData Data;
    if (!Ini.line_exist(Section, "reference_name") || !Ini.line_exist(Section, "co_flags") ||
        !Data.LoadLTX(Ini, Section) || !Data.LoadSurfaces(Ini, Section))
        return false;
    Data.Reference = Ini.r_string(Section, "reference_name");
    if (!Data.Reference.size() || !LUI->Scene.ResolveModel(Data) || !inherited::LoadLTX(Ini, Section))
        return false;
    Bind(Data);
    return true;
}

void CSceneObject::SaveLTX(CInifile& Ini, LPCSTR Section)
{
    inherited::SaveLTX(Ini, Section);
    Ini.w_u32(Section, "version", SCENEOBJ_CURRENT_VERSION);
    Ini.w_string(Section, "reference_name", *m_ReferenceName);
    Capture().SaveSurfaces(Ini, Section);
}

bool CSceneObject::LoadStream(IReader& F)
{
    u16 Version;
    string1024 Name;
    CSceneObjectData Data;
    if (!CSceneObjectData::ReadReference(F, Version, Name))
        return false;
    if (Version == 0x0010)
    {
        if (F.find_chunk(SCENEOBJ_CHUNK_PLACEMENT) != sizeof(Fvector) * 3)
            return false;
        F.r_fvector3(FPosition);
        F.r_fvector3(FRotation);
        F.r_fvector3(FScale);
    }
    Data.Reference = Name;
    if (!Data.LoadSurfaces(F) || !LUI->Scene.ResolveModel(Data) || !inherited::LoadStream(F))
        return false;
    Data.Name = FName;
    Data.CommonFlags = m_CO_Flags.get();
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = FScale;
    Bind(Data);
    return true;
}

void CSceneObject::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);

    F.open_chunk(SCENEOBJ_CHUNK_VERSION);
    if (xrGameManager::GetGame() == EGame::SHOC)
        F.w_u16(SCENEOBJ_CURRENT_VERSION - 1);
    else
        F.w_u16(SCENEOBJ_CURRENT_VERSION);
    F.close_chunk();

    // reference object version
    F.open_chunk(SCENEOBJ_CHUNK_REFERENCE);
    R_ASSERT2(m_pReference, "Empty SceneObject REFS");

    if (xrGameManager::GetGame() == EGame::SHOC)
    {
        F.w_s32(m_pReference->Version());
        F.w_s32(0);   // reserved
    }

    F.w_stringZ(m_ReferenceName);
    F.close_chunk();

    F.open_chunk(SCENEOBJ_CHUNK_FLAGS);
    F.w_u32(m_Flags.flags);
    F.close_chunk();

    if (m_Flags.test(flUseSurface))
    {
        F.open_chunk(SCENEOBJ_CHUNK_SURFACE);
        Capture().WriteSurfaceList(F);
        F.close_chunk();
    }
}
