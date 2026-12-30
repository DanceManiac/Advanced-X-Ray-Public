// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/GeometryPartExtractor
#include "../UI_LevelMain.h"
#include "../UI_LevelTools.h"
#include "GeometryPartExtractor.h"

IC void recurse_tri(SBPart* P, SBFaceVec& faces, SBAdjVec& adjs, SBFace* F)
{
    if (F->marked)
        return;

    P->append_face(F);
    F->marked = true;

    // recurse
    for (int k = 0; k < 3; k++)
    {
        SBFaceVec& PL = adjs[F->vert_id[k]];
        for (SBFaceVecIt pl_it = PL.begin(); pl_it != PL.end(); pl_it++)
            recurse_tri(P, faces, adjs, *pl_it);
    }
}

void CGeomPartExtractor::AppendFace(CSurface* surf, const Fvector* v, const Fvector* n, const Fvector2* uvs[3])
{
    SBFace* F = xr_new<SBFace>(surf, uvs);
    // insert verts
    for (int k = 0; k < 3; k++)
    {
        F->vert_id[k] = m_Verts->add_vert(v[k]);
        F->o[k].set(v[k]);
        F->n[k].set(n[k]);
    }
    m_Faces.push_back(F);
}
CGeomPartExtractor::CGeomPartExtractor()
{
    m_Verts = 0;
}
void CGeomPartExtractor::Initialize(const Fbox& bb, float eps, u32 per_bone_face_count_min)
{
    VERIFY(0 == m_Verts);
    m_Verts               = xr_new<VCPacked>(bb, eps);
    m_PerBoneFaceCountMin = per_bone_face_count_min;
    VERIFY(m_PerBoneFaceCountMin > 0);
}
void CGeomPartExtractor::Clear()
{
    xr_delete(m_Verts);
    for (SBFaceVecIt f_it = m_Faces.begin(); f_it != m_Faces.end(); f_it++)
        xr_delete(*f_it);
    m_Faces.clear();
    for (SBPartVecIt p_it = m_Parts.begin(); p_it != m_Parts.end(); p_it++)
        xr_delete(*p_it);
    m_Parts.clear();
    m_Adjs.clear();
}
BOOL CGeomPartExtractor::Process()
{
    // make adjacement
    {
        m_Adjs.resize(m_Verts->getVS());
        for (SBFaceVecIt f_it = m_Faces.begin(); f_it != m_Faces.end(); f_it++)
            for (int k = 0; k < 3; k++)
                m_Adjs[(*f_it)->vert_id[k]].push_back(*f_it);
    }
    // extract parts
    {
        SPBItem* pb = UI->ProgressStart(m_Faces.size(), "Extract Parts...");
        for (SBFaceVecIt f_it = m_Faces.begin(); f_it != m_Faces.end(); f_it++)
        {
            pb->Inc();
            SBFace* F = *f_it;
            if (!F->marked)
            {
                SBPart* P = xr_new<SBPart>();
                recurse_tri(P, m_Faces, m_Adjs, *f_it);
                m_Parts.push_back(P);
            }
        }
        UI->ProgressEnd(pb);
    }
    // simplify parts
    {
        SPBItem* pb = UI->ProgressStart(m_Parts.size(), "Simplify Parts...");
        for (SBPartVecIt p_it = m_Parts.begin(); p_it != m_Parts.end(); p_it++)
        {
            pb->Inc();
            if (UI->NeedAbort() || !(*p_it)->prepare(m_Adjs, m_PerBoneFaceCountMin))
            {
                for (auto Face : (*p_it)->m_Faces)
                    if (Face->adjs.empty())
                        Tools->m_DebugDraw.AppendWireFace(Face->o[0], Face->o[1], Face->o[2]);
                UI->ProgressEnd(pb);
                return false;
            }
        }
        UI->ProgressEnd(pb);
    }
    return TRUE;
}
