// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/AIMap/ESceneAIMapTools_Render.cpp

// file: EParticlesObject.cpp

#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../../xrEngine/xrLevel.h"
#include "../../../../../xrCore/xrPool.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../../xrEngine/Render.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Tools/AIMap/ESceneAIMapTools.h"
#include "../../Tools/AIMap/ESceneAIMapControls.h"
#include "../../../UI/Tools/UIAIMapTool.h"

typedef Fvector2   t_node_tc[4];
static const float dtc         = 0.25f;
static t_node_tc   node_tc[16] = {
    {{0.f + 0 * dtc, 0.25f + 0 * dtc}, {0.25f + 0 * dtc, 0.25f + 0 * dtc}, {0.25f + 0 * dtc, 0.f + 0 * dtc}, {0.f + 0 * dtc, 0.f + 0 * dtc}},
    {{0.f + 1 * dtc, 0.25f + 0 * dtc}, {0.25f + 1 * dtc, 0.25f + 0 * dtc}, {0.25f + 1 * dtc, 0.f + 0 * dtc}, {0.f + 1 * dtc, 0.f + 0 * dtc}},
    {{0.f + 2 * dtc, 0.25f + 0 * dtc}, {0.25f + 2 * dtc, 0.25f + 0 * dtc}, {0.25f + 2 * dtc, 0.f + 0 * dtc}, {0.f + 2 * dtc, 0.f + 0 * dtc}},
    {{0.f + 3 * dtc, 0.25f + 0 * dtc}, {0.25f + 3 * dtc, 0.25f + 0 * dtc}, {0.25f + 3 * dtc, 0.f + 0 * dtc}, {0.f + 3 * dtc, 0.f + 0 * dtc}},

    {{0.f + 0 * dtc, 0.25f + 1 * dtc}, {0.25f + 0 * dtc, 0.25f + 1 * dtc}, {0.25f + 0 * dtc, 0.f + 1 * dtc}, {0.f + 0 * dtc, 0.f + 1 * dtc}},
    {{0.f + 1 * dtc, 0.25f + 1 * dtc}, {0.25f + 1 * dtc, 0.25f + 1 * dtc}, {0.25f + 1 * dtc, 0.f + 1 * dtc}, {0.f + 1 * dtc, 0.f + 1 * dtc}},
    {{0.f + 2 * dtc, 0.25f + 1 * dtc}, {0.25f + 2 * dtc, 0.25f + 1 * dtc}, {0.25f + 2 * dtc, 0.f + 1 * dtc}, {0.f + 2 * dtc, 0.f + 1 * dtc}},
    {{0.f + 3 * dtc, 0.25f + 1 * dtc}, {0.25f + 3 * dtc, 0.25f + 1 * dtc}, {0.25f + 3 * dtc, 0.f + 1 * dtc}, {0.f + 3 * dtc, 0.f + 1 * dtc}},

    {{0.f + 0 * dtc, 0.25f + 2 * dtc}, {0.25f + 0 * dtc, 0.25f + 2 * dtc}, {0.25f + 0 * dtc, 0.f + 2 * dtc}, {0.f + 0 * dtc, 0.f + 2 * dtc}},
    {{0.f + 1 * dtc, 0.25f + 2 * dtc}, {0.25f + 1 * dtc, 0.25f + 2 * dtc}, {0.25f + 1 * dtc, 0.f + 2 * dtc}, {0.f + 1 * dtc, 0.f + 2 * dtc}},
    {{0.f + 2 * dtc, 0.25f + 2 * dtc}, {0.25f + 2 * dtc, 0.25f + 2 * dtc}, {0.25f + 2 * dtc, 0.f + 2 * dtc}, {0.f + 2 * dtc, 0.f + 2 * dtc}},
    {{0.f + 3 * dtc, 0.25f + 2 * dtc}, {0.25f + 3 * dtc, 0.25f + 2 * dtc}, {0.25f + 3 * dtc, 0.f + 2 * dtc}, {0.f + 3 * dtc, 0.f + 2 * dtc}},

    {{0.f + 0 * dtc, 0.25f + 3 * dtc}, {0.25f + 0 * dtc, 0.25f + 3 * dtc}, {0.25f + 0 * dtc, 0.f + 3 * dtc}, {0.f + 0 * dtc, 0.f + 3 * dtc}},
    {{0.f + 1 * dtc, 0.25f + 3 * dtc}, {0.25f + 1 * dtc, 0.25f + 3 * dtc}, {0.25f + 1 * dtc, 0.f + 3 * dtc}, {0.f + 1 * dtc, 0.f + 3 * dtc}},
    {{0.f + 2 * dtc, 0.25f + 3 * dtc}, {0.25f + 2 * dtc, 0.25f + 3 * dtc}, {0.25f + 2 * dtc, 0.f + 3 * dtc}, {0.f + 2 * dtc, 0.f + 3 * dtc}},
    {{0.f + 3 * dtc, 0.25f + 3 * dtc}, {0.25f + 3 * dtc, 0.25f + 3 * dtc}, {0.25f + 3 * dtc, 0.f + 3 * dtc}, {0.f + 3 * dtc, 0.f + 3 * dtc}},
};

void ESceneAIMapTool::OnDeviceCreate()
{
    if (m_Shader)
        return;
    m_Shader = RenderFactory->CreateUIShader();
    m_Shader->create("editor\\ai_node", "ed\\ed_ai_arrows_01", true);
}

void ESceneAIMapTool::OnDeviceDestroy()
{
    if (m_Shader)
        RenderFactory->DestroyUIShader(m_Shader);
    m_Shader = nullptr;
}

BOOL             ai_map_shown = TRUE;

static const u32 block_size   = 0x2000;
void             ESceneAIMapTool::OnRender(int priority, bool strictB2F)
{
    if (m_Flags.is(flHideNodes) || !ai_map_shown)
        return;
    if (1 == priority)
    {
        if (false == strictB2F)
        {
            DRender->CacheSetXformWorld(Fidentity);
            if (OBJCLASS_AIMAP == LTools->CurrentClassID())
            {
                u32 clr = 0xffffc000;
                DU->DrawSelectionBoxB(m_AIBBox, &clr);
            }
            if (Valid())
            {
                // render nodes
                if (!m_Shader)
                    OnDeviceCreate();
                if (!m_Shader || !m_Shader->inited())
                    return;
                UIRender->CacheSetXformWorld(Fidentity);
                UIRender->SetShader(*m_Shader);
                UIRender->CacheSetCullMode(IUIRender::cmNONE);
                Irect rect;
                HashRect(Device.vCameraPosition, m_VisRadius, rect);

                struct SNodeVertex { Fvector p; Fvector2 t; u32 color; };
                u32 cnt = 0;
                CFrustum Frustum;
                Frustum.CreateFromMatrix(Device.mFullTransform, FRUSTUM_P_ALL);
                for (int x = rect.x1; x <= rect.x2; x++)
                {
                    for (int z = rect.y1; z <= rect.y2; z++)
                    {
                        AINodeVec* nodes = HashMap(x, z);
                        if (nodes)
                        {
                            const Fvector DUP = {0, 1, 0};
                            const float   st  = (m_Params.fPatchSize * 0.9f) * 0.5f;
                            for (AINodeIt it = nodes->begin(); it != nodes->end(); it++)
                            {
                                SAINode& N = **it;

                                Fvector  v;
                                v.set(N.Pos.x - st, N.Pos.y, N.Pos.z - st);
                                float p_denom = N.Plane.n.dotproduct(DUP);
                                float b       = (_abs(p_denom) < EPS_S) ? m_Params.fPatchSize : _abs(N.Plane.classify(v) / p_denom);

                                if (Frustum.testSphere_dirty(N.Pos, _max(b, st)))
                                {
                                    u32 clr;
                                    if (N.flags.is(SAINode::flSelected))
                                        clr = 0xffffffff;
                                    else
                                        clr = N.flags.is(SAINode::flHLSelected) ? 0xff909090 : 0xff606060;
                                    int k = 0;
                                    if (N.n1)
                                        k |= 1 << 0;
                                    if (N.n2)
                                        k |= 1 << 1;
                                    if (N.n3)
                                        k |= 1 << 2;
                                    if (N.n4)
                                        k |= 1 << 3;
                                    Fvector  v;
                                    SNodeVertex v1, v2, v3, v4;
                                    float    tt = 0.01f;
                                    v.set(N.Pos.x - st, N.Pos.y, N.Pos.z - st);
                                    N.Plane.intersectRayPoint(v, DUP, v1.p);
                                    v1.p.mad(v1.p, N.Plane.n, tt);
                                    v1.t.set(node_tc[k][0]);
                                    v1.color = clr;   // minX,minZ
                                    v.set(N.Pos.x + st, N.Pos.y, N.Pos.z - st);
                                    N.Plane.intersectRayPoint(v, DUP, v2.p);
                                    v2.p.mad(v2.p, N.Plane.n, tt);
                                    v2.t.set(node_tc[k][1]);
                                    v2.color = clr;   // maxX,minZ
                                    v.set(N.Pos.x + st, N.Pos.y, N.Pos.z + st);
                                    N.Plane.intersectRayPoint(v, DUP, v3.p);
                                    v3.p.mad(v3.p, N.Plane.n, tt);
                                    v3.t.set(node_tc[k][2]);
                                    v3.color = clr;   // maxX,maxZ
                                    v.set(N.Pos.x - st, N.Pos.y, N.Pos.z + st);
                                    N.Plane.intersectRayPoint(v, DUP, v4.p);
                                    v4.p.mad(v4.p, N.Plane.n, tt);
                                    v4.t.set(node_tc[k][3]);
                                    v4.color = clr;   // minX,maxZ
                                    if (!cnt)
                                        UIRender->StartPrimitive(block_size, IUIRender::ptTriList, IUIRender::pttLIT);
                                    for (const auto Vertex : {&v3, &v2, &v1, &v1, &v4, &v3})
                                        UIRender->PushPoint(Vertex->p.x, Vertex->p.y, Vertex->p.z, clr, Vertex->t.x, Vertex->t.y);
                                    cnt += 6;
                                    if (cnt >= block_size - 6)
                                    {
                                        UIRender->FlushPrimitive();
                                        cnt = 0;
                                    }
                                }
                            }
                        }
                    }
                }
                if (cnt)
                    UIRender->FlushPrimitive();
                UIRender->CacheSetCullMode(IUIRender::cmCCW);
            }
        }
        else
        {
/*            // render snap
            if (m_Flags.is(flDrawSnapObjects))
                for(ObjectIt _F=m_SnapObjects.begin();_F!=m_SnapObjects.end();_F++)
                    if((*_F)->Visible()) ((CSceneObject*)(*_F))->RenderSelection(0x4046B646);
*/        }
    }
}
