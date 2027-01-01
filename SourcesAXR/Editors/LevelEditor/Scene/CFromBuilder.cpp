// Roman-n/HybridXRay e9e52c53, CFromBuilder.cpp and LEPhysics.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/Tools/Base/ESceneCustomOTools.h"
#include "../Editor/Entry/StaticObject/SceneObject.h"
#include "../Editor/Builder/Builder.h"
#include "Scene.h"
#include "../../../xrEngine/xrLevel.h"
#include "../../../xrCDB/xr_area.h"

BOOL GetStaticCformData(ObjectList& lst, mesh_build_data& data, bool b_selected_only)
{
    BOOL bResult = TRUE;
    for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
    {
        if (b_selected_only && !(*_F)->Selected())
            continue;
        switch ((*_F)->FClassID)
        {
            case OBJCLASS_SCENEOBJECT:
            {
                CSceneObject* obj = (CSceneObject*)(*_F);
                if ((obj->IsStatic() || obj->IsMUStatic()) &&
                    !GetStaticCformData(obj->_Transform(), *obj->GetReference(), obj->Surfaces(),
                        LUI->Scene.GetMaterials(), Builder.CollisionShaders(), data))
                    return FALSE;
            }
            break;
        }
    }
    return bResult;
}

bool CFromBuilder::build(EScene& Scene)
{
    clear();
    auto GetBox = [](Fbox& box, const Fvector* verts, u32 cnt)
    {
        box.invalidate();
        for (u32 i = 0; i < cnt; ++i)
            box.modify(verts[i]);
    };

    mesh_build_data build_data = {};
    auto            t_it       = Scene.FirstTool();
    auto            t_end      = Scene.LastTool();
    for (; t_it != t_end; ++t_it)
    {
        ESceneToolBase* mt = t_it->second;
        if (mt)
            mt->GetStaticDesc(build_data.l_vert_cnt, build_data.l_face_cnt, false, true);
    }
    if (build_data.l_face_cnt <= 0 || build_data.l_vert_cnt <= 0 || build_data.l_face_cnt > INT_MAX / 2)
        return false;
    // AXR GetFaceCount counts source triangles, not the reversed side.
    build_data.l_face_cnt *= 2;
    m_Faces.resize(build_data.l_face_cnt);
    m_Vertex.resize(build_data.l_vert_cnt);

    build_data.l_faces = m_Faces.data();
    build_data.l_verts = m_Vertex.data();

    bool bResult       = true;
    t_it               = Scene.FirstTool();
    t_end              = Scene.LastTool();
    for (; t_it != t_end; ++t_it)
    {
        ESceneToolBase* mt = t_it->second;
        if (mt)
        {
            if (!mt->GetStaticCformData(build_data, false))
            {
                bResult = false;
                break;
            }
        }
    }
    if (!bResult || build_data.l_face_it == 0)
    {
        build_data.l_faces = 0;
        build_data.l_verts = 0;
        clear();
        return false;
    }
    m_Faces.resize(build_data.l_face_it);
    m_Vertex.resize(build_data.l_vert_it);
    m_Box.invalidate();
    GetBox(m_Box, build_data.l_verts, build_data.l_vert_it);
    build_data.l_faces = 0;
    build_data.l_verts = 0;
    return true;
}

bool EScene::BuildCForm()
{
    if (!m_RTFlags.is(flIsBuildedCForm))
    {
        if (!m_cfrom_builder.build(*this))
        {
            Msg("! CForm is empty!");
            return false;
        }
        m_RTFlags.set(flIsBuildedCForm, TRUE);
        UI->RedrawScene();
    }

    return true;
}

void CFromBuilder::Load(CObjectSpace* To, CDB::build_callback cb)
{
    hdrCFORM H  = {};
    H.vertcount = m_Vertex.size();
    H.facecount = m_Faces.size();
    H.version   = CFORM_CURRENT_VERSION;
    H.aabb      = m_Box;
    To->Create(m_Vertex.data(), m_Faces.data(), H, cb, nullptr, nullptr);
}
