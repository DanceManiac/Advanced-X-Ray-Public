// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/StaticObject
#include "SceneObject.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../UI_LevelMain.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../xrEngine/Render.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../../../xrECore/Editor/pick_defs.h"

#define BLINK_TIME 300.f

CSceneObject::CSceneObject(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}
void CSceneObject::Construct(LPVOID data)
{
    FClassID        = OBJCLASS_SCENEOBJECT;

    m_ReferenceName = "";
    m_pReference    = 0;

    m_TBBox.invalidate();
    m_iBlinkTime = 0;
    m_BlinkSurf  = 0;

    m_Flags.zero();
}

// EScene owns the shared .object library, the instance owns the editable surfaces.
CSceneObject::~CSceneObject()
{
    InvalidatePreview();
}

void CSceneObject::InvalidatePreview()
{
    if (PreviewVisual)
        ::Render->model_Delete(PreviewVisual, TRUE);
    PreviewSource = nullptr;
    PreviewRevision = 0;
}

IRenderVisual* CSceneObject::GameVisual()
{
    if (!m_pReference)
        return nullptr;
    if (PreviewSource == m_pReference && PreviewRevision == m_pReference->GetGeometryRevision())
        return PreviewVisual;

    InvalidatePreview();
    PreviewSource = m_pReference;
    PreviewRevision = m_pReference->GetGeometryRevision();
    CMemoryWriter Bytes;
    const bool Saved = m_pReference->IsSkeleton() ? m_pReference->PrepareOGF(Bytes, 4, true, nullptr) :
        m_pReference->PrepareRigidOGF(Bytes, true, nullptr, m_Flags.test(flUseSurface) ? &m_Surfaces : nullptr, true);
    if (!Saved || !Bytes.size())
    {
        Msg("! SDK R4: cannot export preview visual for %s", GetName());
        return nullptr;
    }
    // Identical instances share the native model pool's mesh and material resources.
    string128 Key;
    xr_sprintf(Key, "$sdk_level_%p_%llu_%08x", m_pReference, PreviewRevision, crc32(Bytes.pointer(), Bytes.size()));
    IReader Stream(Bytes.pointer(), Bytes.size());
    PreviewVisual = ::Render->model_Create(Key, &Stream);
    return PreviewVisual;
}

void CSceneObject::Bind(const CSceneObjectData& Data)
{
    InvalidatePreview();
    Placement = Data;
    m_ReferenceName = Data.Reference;
    m_pReference = Data.Model;
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    m_Flags.assign(Data.Flags);
    m_CO_Flags.assign(Data.CommonFlags);
    if (!m_Motion)
        m_CO_Flags.set(flMotion, FALSE);
    m_Surfaces = Data.Overrides.empty() ? m_pReference->Surfaces() : Data.Overrides;
    UpdateTransform(true);
}

const CSceneObjectData& CSceneObject::Capture()
{
    Placement.Name = FName;
    Placement.Position = FPosition;
    Placement.Scale = FScale;
    Placement.Rotation = FRotation;
    Placement.Model = m_pReference;
    Placement.Reference = m_ReferenceName;
    Placement.Flags = m_Flags.get();
    Placement.CommonFlags = m_CO_Flags.get();
    if (m_Flags.test(flUseSurface))
        Placement.Overrides = m_Surfaces;
    else
        Placement.Overrides.clear();
    return Placement;
}

void CSceneObject::Select(BOOL flag)
{
    inherited::Select(flag);
    if (flag)
        Blink();
}

int CSceneObject::GetFaceCount()
{
    return m_pReference ? m_pReference->GetFaceCount() : 0;
}

int CSceneObject::GetSurfFaceCount(const char* surf_name)
{
    return m_pReference ? m_pReference->GetSurfFaceCount(surf_name) : 0;
}

int CSceneObject::GetVertexCount()
{
    return m_pReference ? m_pReference->GetVertexCount() : 0;
}

void CSceneObject::OnUpdateTransform()
{
    inherited::OnUpdateTransform();
    // update bounding volume
    if (m_pReference)
    {
        m_TBBox.set(m_pReference->GetBox());
        m_TBBox.xform(_Transform());
    }
}

bool CSceneObject::GetBox(Fbox& box)
{
    if (!m_pReference)
        return false;
    box.set(m_TBBox);
    return true;
}

bool CSceneObject::GetUTBox(Fbox& box)
{
    if (!m_pReference)
        return false;
    box.set(m_pReference->GetBox());
    return true;
}

bool CSceneObject::IsRender()
{
    if (!m_pReference)
        return false;
    return inherited::IsRender();
}

bool CSceneObject::RenderMesh(CEditorRenderDevice& Renderer)
{
    if (!Visible() || IsDeleted() || !IsRender())
        return true;
    return m_pReference->Render(Renderer, _Transform(), m_Flags.test(flUseSurface) ? &m_Surfaces : nullptr, true);
}

void CSceneObject::Render(int priority, bool strictB2F)
{
    inherited::Render(priority, strictB2F);
    if (!m_pReference || !Selected() || priority != 1 || strictB2F)
        return;
    u32 Color = m_iBlinkTime > int(Device.dwTimeGlobal) ? 0xffffff00 : 0xffffffff;
    DU->DrawSelectionBoxB(m_TBBox, &Color);
}

void CSceneObject::Blink(CSurface* surf)
{
    m_BlinkSurf  = surf;
    m_iBlinkTime = Device.dwTimeGlobal + BLINK_TIME + Device.dwTimeDelta;
}

bool CSceneObject::RayPick(float& dist, const Fvector& S, const Fvector& D, SRayPickInfo* pinf)
{
    if (!m_pReference || !m_pReference->RayPick(dist, S, D, _ITransform(), pinf))
        return false;
    if (pinf)
    {
        Placement.Position = FPosition;
        Placement.Rotation = FRotation;
        Placement.Scale = FScale;
        Placement.Model = m_pReference;
        pinf->SceneObject = this;
        pinf->s_obj = &Placement;
    }
    return true;
}

bool CSceneObject::SpherePick(const Fvector& center, float radius)
{
    if (!m_pReference)
        return false;
    float   fR;
    Fvector vC;
    m_TBBox.getsphere(vC, fR);
    float R        = radius + fR;
    float dist_sqr = center.distance_to_sqr(vC);
    if (dist_sqr < R * R)
        return true;
    return false;
}

bool CSceneObject::FrustumPick(const CFrustum& Frustum)
{
    u32 Mask = Frustum.getMask();
    return m_pReference && Frustum.testAABB(&m_TBBox.min.x, Mask) != fcvNone &&
        m_pReference->FrustumPick(Frustum, _Transform());
}

void CSceneObject::GetFullTransformToWorld(Fmatrix& m)
{
    m.set(_Transform());
}

void CSceneObject::GetFullTransformToLocal(Fmatrix& m)
{
    m.set(_ITransform());
}

CEditableObject* CSceneObject::SetReference(LPCSTR ref_name)
{
    m_ReferenceName = ref_name;
    return UpdateReference();
}

CEditableObject* CSceneObject::UpdateReference()
{
    CSceneObjectData Data;
    Data.Reference = m_ReferenceName;
    if (!Data.Reference.size() || !LUI->Scene.ResolveModel(Data))
    {
        m_ReferenceName = Placement.Reference;
        return nullptr;
    }
    m_pReference = Data.Model;
    Placement.Reference = m_ReferenceName;
    ClearSurface();
    UpdateTransform(true);
    return m_pReference;
}

void CSceneObject::ReferenceChange(PropValue*)
{
    if (!UpdateReference())
        ELog.Msg(mtError, "! Scene Object: reference not found for %s", GetName());
    UI->RedrawScene();
}

void CSceneObject::OnChangeShader(PropValue* Sender)
{
    OnChangeSurface(Sender);
    UI->RedrawScene();
}

void CSceneObject::OnChangeSurface(PropValue* sender)
{
    InvalidatePreview();
    m_Flags.set(flUseSurface, 1);
}

bool CSceneObject::AfterEditGameMtl(PropValue* sender, shared_str& str)
{
    return str != "materials\\occ";
}

void CSceneObject::ClearSurface()
{
    InvalidatePreview();
    m_BlinkSurf = nullptr;
    m_Surfaces = m_pReference->Surfaces();
    m_Flags.set(flUseSurface, FALSE);
    Tools->UpdateProperties();
}

void CSceneObject::OnClickClearSurface(ButtonValue*, bool& Modified, bool&)
{
    ClearSurface();
    Modified = true;
    UI->RedrawScene();
}

void CSceneObject::FillProp(LPCSTR pref, PropItemVec& items)
{
    static shared_str occ_name = "materials\\occ";
    inherited::FillProp(pref, items);
    PropValue* V = PHelper().CreateChoose(items, PrepareKey(pref, "Reference"), &m_ReferenceName, smObject);
    V->OnChangeEvent.bind(this, &CSceneObject::ReferenceChange);
    if (IsDynamic())
        inherited::AnimationFillProp(pref, items);
    auto& s_lst = m_Surfaces;
    {
        shared_str Pref1 = PrepareKey(pref, "Surfaces").c_str();
        for (auto s_it = s_lst.begin(); s_it != s_lst.end(); s_it++)
        {
            shared_str Pref2 = PrepareKey(Pref1.c_str(), *s_it->Name).c_str();
            {
                if (s_it->GameMtl != occ_name)
                {
                    PropValue* V;
                    V = PHelper().CreateChoose(items, PrepareKey(Pref2.c_str(), "Texture"), &s_it->Texture, smTexture);
                    V->OnChangeEvent.bind(this, &CSceneObject::OnChangeShader);
                    V = PHelper().CreateChoose(items, PrepareKey(Pref2.c_str(), "Shader"), &s_it->Shader, smEShader);
                    V->OnChangeEvent.bind(this, &CSceneObject::OnChangeShader);
                    V = PHelper().CreateChoose(items, PrepareKey(Pref2.c_str(), "Compile"), &s_it->ShaderXRLC, smCShader);
                    V->OnChangeEvent.bind(this, &CSceneObject::OnChangeSurface);
                    auto VA = PHelper().CreateChoose(items, PrepareKey(Pref2.c_str(), "Game Mtl"), &s_it->GameMtl, smGameMaterial);
                    VA->OnChangeEvent.bind(this, &CSceneObject::OnChangeSurface);
                    VA->OnAfterEditEvent.bind(this, &CSceneObject::AfterEditGameMtl);
                }
            }
        }
        PHelper().CreateButton(items, PrepareKey(Pref1.c_str(), "Action"), "Clear", ButtonValue::flFirstOnly)->OnBtnClickEvent.bind(this, &CSceneObject::OnClickClearSurface);
    }
}

bool CSceneObject::Validate(bool bMsg)
{
    return inherited::Validate(bMsg) && m_pReference && m_TBBox.is_valid() &&
        m_Surfaces.size() == m_pReference->Surfaces().size();
}
bool CSceneObject::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    CEditableObject* E = GetReference();
    R_ASSERT(E);
    if (IsStatic() || IsMUStatic())
    {
        for (const auto& Surface : m_Surfaces)
        {
            if (!Surface.Texture.size())
                continue;
            float Area = 0.f;
            float PixelArea = 0.f;
            const float Factor = Surface.Flags.is(CSurface::sf2Sided) ? 1.f : 0.5f;
            for (const auto& Mesh : E->Meshes())
            {
                for (const auto& Batch : Mesh.SurfaceFaces())
                {
                    if (stricmp(Batch.first.c_str(), *Surface.Name))
                        continue;
                    for (const int Index : Batch.second)
                    {
                        const auto& Face = Mesh.Faces()[Index];
                        Fvector P[3], UV[3] = {};
                        for (int k = 0; k < 3; ++k)
                        {
                            P[k] = Mesh.Vertices()[Face.pv[k].pindex];
                            for (const auto& Ref : Mesh.References()[Face.pv[k].vmref])
                            {
                                const auto& Map = Mesh.Maps()[Ref.vmap_index];
                                if (Map.type != vmtUV)
                                    continue;
                                const auto& T = Map.getUV(Ref.index);
                                UV[k].set(T.x, T.y, 0.f);
                                break;
                            }
                        }
                        Fvector Cross, A, B;
                        Area += Factor * Cross.crossproduct(A.sub(P[1], P[0]), B.sub(P[2], P[0])).magnitude();
                        PixelArea += Factor * Cross.crossproduct(A.sub(UV[1], UV[0]), B.sub(UV[2], UV[0])).magnitude();
                    }
                }
            }
            xr_string Name = EFS.ChangeFileExt(*Surface.Texture, "");
            xr_strlwr(Name);
            inf->AppendTexture(Name.c_str(), SSceneSummary::sttBase, Area, PixelArea, m_ReferenceName);
        }
        if (E->HasFlag(CEditableObject::eoUsingLOD))
        {
            xr_string Texture = xr_string("lod_") + *m_ReferenceName;
            std::replace(Texture.begin(), Texture.end(), '\\', '_');
            inf->AppendTexture(EFS.AppendFolderToName(Texture, 1, TRUE).c_str(), SSceneSummary::sttLOD, 0, 0, "$LOD$");
            inf->lod_objects.insert(*m_ReferenceName);
            inf->object_lod_ref_cnt++;
        }
        if (E->HasFlag(CEditableObject::eoMultipleUsage))
        {
            inf->mu_objects.insert(*m_ReferenceName);
            inf->object_mu_ref_cnt++;
        }

        inf->face_cnt += E->GetFaceCount();
        inf->vert_cnt += E->GetVertexCount();
    }
    if (E->HasFlag(CEditableObject::eoHOM))
    {
        inf->hom_face_cnt += E->GetFaceCount();
        inf->hom_vert_cnt += E->GetVertexCount();
    }
    if (E->HasFlag(CEditableObject::eoSoundOccluder))
    {
        inf->snd_occ_face_cnt += E->GetFaceCount();
        inf->snd_occ_vert_cnt += E->GetVertexCount();
    }
    inf->AppendObject(m_ReferenceName);
    return true;
}

void CSceneObject::OnShowHint(SStringVec& Dest)
{
    inherited::OnShowHint(Dest);
    Dest.emplace_back((xr_string("Reference: ") + *m_ReferenceName).c_str());
    if (!m_pReference)
        return;

    float Distance = UI->ZFar();
    SRayPickInfo Hit;
    if (!RayPick(Distance, UI->m_CurrentRStart, UI->m_CurrentRDir, &Hit))
        return;
    for (const auto& Entry : Hit.e_mesh->SurfaceFaces())
    {
        if (std::find(Entry.second.begin(), Entry.second.end(), Hit.inf.id) == Entry.second.end())
            continue;
        for (const auto& Surface : m_Surfaces)
        {
            if (stricmp(*Surface.Name, Entry.first.c_str()))
                continue;
            Dest.emplace_back((xr_string("Surface: ") + *Surface.Name).c_str());
            Dest.emplace_back(Surface.Flags.is(CSurface::sf2Sided) ? "2 Sided: on" : "2 Sided: off");
            if (Surface.Texture.size())
                Dest.emplace_back((xr_string("Texture: ") + *Surface.Texture).c_str());
            if (Surface.GameMtl.size())
                Dest.emplace_back((xr_string("Game Mtl: ") + *Surface.GameMtl).c_str());
            return;
        }
    }
}
