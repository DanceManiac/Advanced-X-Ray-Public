// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Builder/
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "../../Scene/Scene.h"
#include "../Tools/Base/ESceneCustomOTools.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "Builder.h"
#include "../Entry/Particles/EParticlesObject.h"
#include "../Utils/portalutils.h"
#include "../../../xrECore/Editor/ShaderNames.h"
#include "../../../xrECore/Editor/EditorChooseEvents.h"
#include <filesystem>

bool EScene::FindDuplicateName()
{
    // find duplicate name
    auto _I = m_SceneTools.begin();
    auto _E = m_SceneTools.end();
    for (; _I != _E; _I++)
    {
        ESceneCustomOTool* mt = dynamic_cast<ESceneCustomOTool*>(_I->second);
        if (mt)
        {
            ObjectList& lst = mt->GetObjects();
            for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
                if (FindObjectByName((*_F)->GetName(), *_F))
                {
                    ELog.DlgMsg(mtError, "Duplicate object name already exists: '%s'", (*_F)->GetName());
                    return true;
                }
        }
    }
    return false;
}

bool EScene::Validate(bool bNeedOkMsg, bool bTestPortal, bool bTestHOM, bool bTestGlow, bool bTestShaderCompatible, bool bFullTest)
{
    bool                bRes  = true;
    auto t_it  = m_SceneTools.begin();
    auto t_end = m_SceneTools.end();
    for (; t_it != t_end; t_it++)
    {
        if (t_it->second)
        {
            if (!t_it->second->Validate(bFullTest))
            {
                ELog.Msg(mtError, "! ERROR: Validate '%s' failed!", t_it->second->ClassDesc());
                bRes = false;
            }
        }
    }

    if (bTestPortal)
    {
        if (ListObj(OBJCLASS_SECTOR).size() || ListObj(OBJCLASS_PORTAL).size())
            if (!PortalUtils.Validate(true))
                bRes = false;
    }
    if (bTestHOM)
    {
        bool        bHasHOM = false;
        ObjectList& lst     = ListObj(OBJCLASS_SCENEOBJECT);
        for (ObjectIt it = lst.begin(); it != lst.end(); it++)
        {
            CEditableObject* O = ((CSceneObject*)(*it))->GetReference();
            if (!O) return false;
            if (O->HasFlag(CEditableObject::eoHOM))
            {
                bHasHOM = true;
                break;
            }
        }
        if (!bHasHOM)
            Msg("~ Level doesn't contain HOM objects!");
        // if (mrNo==ELog.DlgMsg(mtConfirmation,mbYes |mbNo,"Level doesn't contain HOM.\nContinue anyway?"))
        //     return false;
    }
    if (ListObj(OBJCLASS_SPAWNPOINT).size() == 0)
    {
        ELog.Msg(mtError, "& ERROR: Can't find any Spawn Object.");
        bRes = false;
    }
    if (ListObj(OBJCLASS_LIGHT).size() == 0)
    {
        ELog.Msg(mtError, "& ERROR: Can't find any Light Object.");
        bRes = false;
    }
    if (ListObj(OBJCLASS_SCENEOBJECT).size() == 0)
    {
        ELog.Msg(mtError, "& ERROR: Can't find any Scene Object.");
        bRes = false;
    }
    if (bTestGlow)
    {
        if (ListObj(OBJCLASS_GLOW).size() == 0)
        {
            ELog.Msg(mtError, "& ERROR: Can't find any Glow Object.");
            bRes = false;
        }
    }
    if (FindDuplicateName())
    {
        ELog.Msg(mtError, "! ERROR: Found duplicate object name.");
        bRes = false;
    }

    if (bTestShaderCompatible)
    {
        bool        res = true;
        ObjectList& lst = ListObj(OBJCLASS_SCENEOBJECT);
        xr_map<shared_str, CLASS_ID> Classes;
        if (!ReadEditorShaderClasses(Classes))
            return false;
        xr_set<CEditableObject*> objects;
        int   static_obj = 0;
        for (ObjectIt it = lst.begin(); it != lst.end(); it++)
        {
            CSceneObject* S = (CSceneObject*)(*it);
            if (S->IsStatic() || S->IsMUStatic())
            {
                static_obj++;
                CEditableObject* O = ((CSceneObject*)(*it))->GetReference();
                if (!O)
                    return false;
                if (S->UsesSurfaceOverrides() || objects.insert(O).second)
                {
                    for (const auto& Surface : S->Surfaces())
                    {
                        const auto Shader = Classes.find(Surface.Shader);
                        const auto Compiler = Builder.CompilerShader(*Surface.ShaderXRLC);
                        if (Shader == Classes.end() || !Compiler ||
                            IsLightmappedShader(Shader->second) == bool(Compiler->flags.bLIGHT_Vertex))
                        {
                            ELog.Msg(mtError, "! Object '%s': invalid shader on '%s'", S->RefName(), *Surface.Name);
                            res = false;
                        }
                    }
                }
            }
        }
        if (!res)
        {
            ELog.Msg(mtError, "! ERROR: Scene has non compatible shaders. See log.");
            bRes = false;
        }
        if (0 == static_obj)
        {
            ELog.Msg(mtError, "& ERROR: Can't find static geometry.");
            bRes = false;
        }
    }

    if (!LTools->SoundManager.Validate())
        bRes = false;

    {
        ObjectList& lst = ListObj(OBJCLASS_PS);
        for (ObjectIt it = lst.begin(); it != lst.end(); it++)
        {
            EParticlesObject* S = (EParticlesObject*)(*it);
            // The R4 preview visual is allocated on Play. Export uses the library reference.
            if (!*S->GetReferenceName() || !HasEditorParticles(S->GetReferenceName()))
            {
                ELog.Msg(mtError, "& ERROR: Particle system '%s' has no definition for '%s'.", S->GetName(), S->GetReferenceName());
                bRes = false;
            }
        }
    }

    if (bRes)
    {
        if (bNeedOkMsg)
            ELog.DlgMsg(mtInformation, "+ Validation OK!");
    }
    else
    {
        ELog.DlgMsg(mtInformation, "! Validation FAILED!");
    }
    return bRes;
}

bool SceneBuilder::PreparePath()
{
    const auto& Name = LUI->Scene.m_LevelOp.m_FNLevelPath;
    if (!Name.size() || !FS.path_exist("$sdk_levels$"))
        return false;
    // Export under the current SDK profile only. Never clean installed game data.
    const std::filesystem::path Level(Name.c_str());
    if (Level.has_root_path() || Level.has_parent_path() || Level == "." || Level == ".." ||
        strpbrk(Name.c_str(), "\\/:*?\"<>|") || Name.c_str()[Name.size()-1] == '.' || Name.c_str()[Name.size()-1] == ' ')
        return false;
    string_path Root;
    FS.update_path(Root, "$sdk_levels$", "");
    const auto Path = (std::filesystem::path(Root) / Level).string();
    if (Path.size() + 32 >= sizeof(m_LevelPath))
        return false;
    xr_sprintf(m_LevelPath, "%s\\", Path.c_str());
    return PrepareFolders();
}

bool SceneBuilder::PrepareFolders()
{
    std::error_code Error;
    const std::filesystem::path Path(m_LevelPath);
    std::filesystem::create_directories(Path, Error);
    return !Error && std::filesystem::is_directory(Path, Error);
}

bool SceneBuilder::EvictResource()
{
    LTools->EvictTextures();

    int objcount = int(LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT).size());
    if (objcount <= 0)
        return true;

    SPBItem* pb = UI->ProgressStart(objcount, "Evict objects...");
    // unload cform, point normals
    ObjectIt _F = LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT).begin();
    ObjectIt _E = LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT).end();
    for (; _F != _E; _F++)
    {
        CSceneObject* O = (CSceneObject*)(*_F);
        if (UI->NeedAbort())
            break;   // break building
        if (auto Model = O->GetReference())
            for (auto& Mesh : Model->Meshes())
                Mesh.UnloadCForm();
        pb->Inc();
    }
    UI->ProgressEnd(pb);
    return !UI->NeedAbort();
}

bool SceneBuilder::GetBounding()
{
    Fbox b0;
    bool r0 = LUI->Scene.GetBox(m_LevelBox, OBJCLASS_SCENEOBJECT);
    bool r1 = LUI->Scene.GetBox(b0, OBJCLASS_GROUP);
    if (!r0 && r1)
        m_LevelBox = b0;
    else if (r1)
        m_LevelBox.merge(b0);
    return (r0 || r1);
}
