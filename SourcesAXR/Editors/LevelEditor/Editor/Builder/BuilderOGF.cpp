// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../Tools/Base/ESceneCustomOTools.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "Builder.h"
#include "../../../xrECore/Engine/xrGameMaterialLibraryInterface.h"

static const CSurface* FindPlacementSurface(CSceneObject* Placement, const xr_string& Name)
{
    const auto& Base = Placement->GetReference()->Surfaces();
    auto Match = std::find_if(Base.begin(), Base.end(),
        [&](const CSurface& Surface) { return !stricmp(*Surface.Name, Name.c_str()); });
    if (Match == Base.end() || size_t(Match - Base.begin()) >= Placement->Surfaces().size())
        return nullptr;
    return &Placement->Surfaces()[Match - Base.begin()];
}

// some types
bool SceneBuilder::BuildHOMModel()
{
    CMemoryWriter F;

    F.open_chunk(0);
    F.w_u32(0);
    F.close_chunk();

    F.open_chunk(1);
    ObjectList& lst = LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT);
    for (ObjectIt it = lst.begin(); it != lst.end(); it++)
    {
        CSceneObject*    S = (CSceneObject*)(*it);
        CEditableObject* E = S->GetReference();
        if (!E) return false;
        if (E->HasFlag(CEditableObject::eoHOM))
        {
            Fvector        v;
            const Fmatrix& parent = S->_Transform();
            for (const auto& Mesh : E->Meshes())
            {
                for (const auto& Entry : Mesh.SurfaceFaces())
                {
                    const CSurface* surf = FindPlacementSurface(S, Entry.first);
                    if (!surf) return false;
                    BOOL    b2Sided = surf->Flags.is(CSurface::sf2Sided);
                    const auto& i_lst = Entry.second;
                    for (auto i_it = i_lst.begin(); i_it != i_lst.end(); ++i_it)
                    {
                        const auto& face = Mesh.Faces()[*i_it];
                        for (int k = 0; k < 3; ++k)
                        {
                            parent.transform_tiny(v, Mesh.Vertices()[face.pv[k].pindex]);
                            F.w_fvector3(v);
                        }
                        F.w_u32(b2Sided);
                    }
                }
            }
        }
        else
        {
            Fvector        v;
            const Fmatrix& parent = S->_Transform();
            for (const auto& Mesh : E->Meshes())
            {
                for (const auto& Entry : Mesh.SurfaceFaces())
                {
                    const CSurface* surf = FindPlacementSurface(S, Entry.first);
                    if (!surf) return false;
                    if (surf->GameMtl == "materials\\occ")
                    {
                        BOOL    b2Sided = surf->Flags.is(CSurface::sf2Sided);
                        const auto& i_lst = Entry.second;
                        for (auto i_it = i_lst.begin(); i_it != i_lst.end(); ++i_it)
                        {
                            const auto& face = Mesh.Faces()[*i_it];
                            for (int k = 0; k < 3; ++k)
                            {
                                parent.transform_tiny(v, Mesh.Vertices()[face.pv[k].pindex]);
                                F.w_fvector3(v);
                            }
                            F.w_u32(b2Sided);
                        }
                    }
                }
            }
        }
    }

    BOOL bValid = !!F.chunk_size();
    F.close_chunk();
    if (bValid)
    {
        xr_string hom_name = MakeLevelPath("level.hom");
        bValid             = F.save_to(hom_name.c_str());
    }
    return bValid;
}

bool SceneBuilder::BuildSOMModel()
{
    BOOL          bResult = TRUE;
    CMemoryWriter F;

    F.open_chunk(0);
    F.w_u32(0);
    F.close_chunk();

    F.open_chunk(1);
    ObjectList& lst = LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT);
    for (ObjectIt it = lst.begin(); it != lst.end(); it++)
    {
        CSceneObject*    S = (CSceneObject*)(*it);
        CEditableObject* E = S->GetReference();
        if (!E) return false;
        if (E->HasFlag(CEditableObject::eoSoundOccluder))
        {
            Fvector        v;
            const Fmatrix& parent = S->_Transform();
            for (const auto& Mesh : E->Meshes())
            {
                for (const auto& Entry : Mesh.SurfaceFaces())
                {
                    const CSurface* surf = FindPlacementSurface(S, Entry.first);
                    if (!surf) return false;
                    int       gm_id = LUI->Scene.GetMaterials().GetMaterialID(*surf->GameMtl);
                    if (gm_id == GAMEMTL_NONE_ID)
                    {
                        ELog.DlgMsg(mtError, "Object '%s', surface '%s' contain invalid game material.", S->RefName(), *surf->Name);
                        bResult = FALSE;
                        break;
                    }
                    SDKMaterial* mtl = LUI->Scene.GetMaterials().GetMaterialByID(gm_id);
                    if (0 == mtl)
                    {
                        ELog.DlgMsg(mtError, "Object '%s', surface '%s' contain undefined game material.", S->RefName(), *surf->Name);
                        bResult = FALSE;
                        break;
                    }
                    BOOL    b2Sided = surf->Flags.is(CSurface::sf2Sided);
                    const auto& i_lst = Entry.second;
                    for (auto i_it = i_lst.begin(); i_it != i_lst.end(); i_it++)
                    {
                        const auto& face = Mesh.Faces()[*i_it];
                        for (int k = 0; k < 3; k++)
                        {
                            parent.transform_tiny(v, Mesh.Vertices()[face.pv[k].pindex]);
                            F.w_fvector3(v);
                        }
                        F.w_u32(b2Sided);
                        F.w_float(mtl->fSndOcclusionFactor);
                    }
                }
            }
        }
    }
    BOOL bValid = !!F.chunk_size() && bResult;
    F.close_chunk();
    if (bValid)
    {
        xr_string som_name = MakeLevelPath("level.som");
        bValid             = F.save_to(som_name.c_str());
    }
    return bValid;
}

bool SceneBuilder::BuildAIMap()
{
    // build sky ogf
    if (LUI->Scene.GetTool(OBJCLASS_AIMAP)->Valid())
    {
        return LUI->Scene.GetTool(OBJCLASS_AIMAP)->Export(m_LevelPath);
    }
    return false;
}

bool SceneBuilder::BuildWallmarks()
{
    // build sky ogf
    if (LUI->Scene.GetTool(OBJCLASS_WM)->Valid())
    {
        return LUI->Scene.GetTool(OBJCLASS_WM)->Export(m_LevelPath);
    }
    return false;
}
