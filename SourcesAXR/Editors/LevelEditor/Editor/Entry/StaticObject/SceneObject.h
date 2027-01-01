// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/StaticObject
#pragma once
#include "../CustomObject.h"
#include "../../../Scene/Scene.h"
#include "../../../../xrECore/Editor/EditObject.h"

class IRenderVisual;

class CSceneObject: public CCustomObject
{
    shared_str       m_ReferenceName;
    CEditableObject* m_pReference;
    IRenderVisual* PreviewVisual = nullptr;
    const CEditableObject* PreviewSource = nullptr;
    u64 PreviewRevision = 0;
    void InvalidatePreview();
    void             ReferenceChange(PropValue* sender);
    void             OnChangeShader(PropValue* sender);
    void             OnChangeSurface(PropValue* sender);
    bool             AfterEditGameMtl(PropValue* sender, shared_str& str);
    void             OnClickClearSurface(ButtonValue*, bool&, bool&);

public:
    xr_vector<CSurface> m_Surfaces;
    friend class CLevelTool;
    CSceneObjectData Placement;
    void Bind(const CSceneObjectData& Data);
    const CSceneObjectData& Capture();
    bool RenderMesh(CEditorRenderDevice& Renderer);
    IRenderVisual* GameVisual();
    enum
    {
        //    	flDynamic	= (1<<0),
        flUseSurface = (1 << 0),
        flFORCE32    = u32(-1)
    };

private:
    Fbox    m_TBBox;
    // options
    Flags32 m_Flags;

public:
    virtual void SetScale(const Fvector& scale)
    {
        if (m_pReference && m_pReference->IsDynamic())
        {
            ELog.Msg(mtError, "& Dynamic object %s - can't scale.", GetName());
        }
        else
        {
            FScale.set(scale);
            UpdateTransform();
        }
    }

protected:
    typedef CCustomObject inherited;
    int                   m_iBlinkTime;
    CSurface*             m_BlinkSurf;


public:
    // constructor/destructor methods
    CSceneObject(LPVOID data, LPCSTR name);
    virtual ~CSceneObject();

    virtual void Select(BOOL flag);
    void         Construct(LPVOID data);

    // get object properties methods
    IC bool      RefCompare(CEditableObject* to)
    {
        return m_pReference ? !!(m_pReference == to) : false;
    }
    IC bool RefCompare(LPCSTR ref)
    {
        return ref && m_pReference ? (strcmp(ref, *m_ReferenceName) == 0) : false;
    }
    IC CEditableObject* GetReference()
    {
        return m_pReference;
    }
    CEditableObject* SetReference(LPCSTR ref_name);
    CEditableObject* UpdateReference();
    bool UsesSurfaceOverrides() const { return m_Flags.test(flUseSurface); }
    const auto& Surfaces() const { return m_Surfaces; }
    IC xr_vector<CEditableMesh>* Meshes()
    {
        return m_pReference ? &m_pReference->Meshes() : 0;
    }
    virtual LPCSTR RefName()
    {
        return m_pReference ? *m_ReferenceName : 0;
    }
    virtual bool CanAttach()
    {
        return true;
    }

    // statistics methods
    IC bool IsDynamic()
    {
        return (m_pReference ? m_pReference->IsDynamic() : false);
    }
    IC bool IsStatic()
    {
        return (m_pReference ? m_pReference->IsStatic() : false);
    }
    IC bool IsMUStatic()
    {
        return (m_pReference ? m_pReference->IsMUStatic() : false);
    }
    int          GetFaceCount();
    int          GetVertexCount();
    int          GetSurfFaceCount(const char* surf_name);

    // render methods
    virtual bool IsRender();
    virtual void Render(int priority, bool strictB2F);

    // update methods

    virtual void OnUpdateTransform();

    // misc


    // pick methods
    virtual bool RayPick(float& dist, const Fvector& S, const Fvector& D, SRayPickInfo* pinf = 0);
    virtual bool FrustumPick(const CFrustum& frustum);
    virtual bool SpherePick(const Fvector& center, float radius);

    // get orintation/bounding volume methods
    virtual bool GetBox(Fbox& box);
    virtual bool GetUTBox(Fbox& box);
    void         GetFullTransformToWorld(Fmatrix& m);
    void         GetFullTransformToLocal(Fmatrix& m);

    // editor integration
    virtual void FillProp(LPCSTR pref, PropItemVec& values);
    virtual bool GetSummaryInfo(SSceneSummary* inf);

    // load/save methods
    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual void OnShowHint(SStringVec& dest);

    void         Blink(CSurface* surf = 0);

    virtual bool Validate(bool bMsg);

    void         ClearSurface();
};
