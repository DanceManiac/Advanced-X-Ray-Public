// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Light/ELight.h
#pragma once
#include "../CustomObject.h"
#include "../../../Scene/ESceneCustomOTool.h"

#include "LightDefs.h"
#include "../../../../../xrEngine/Render.h"

// refs
class CLAItem;

class CLight: public CCustomObject
{
protected:
    typedef CCustomObject inherited;
    CInifile::Items SourceFields;

public:
    // flags
    Flags32       m_Flags;

    // light
    ref_light PreviewLight;
    ELight::EType m_Type;
    Fcolor        m_Color;
    float         m_Brightness;
    float         m_Range;
    float         m_Attenuation0;
    float         m_Attenuation1;
    float         m_Attenuation2;
    float         m_Cone;

    float         m_VirtualSize;

    shared_str    m_AnimRef;

    // spot light
    shared_str    m_FalloffTex;

    // controller
    u32           m_LControl;

    // build options
    BOOL          m_UseInD3D;

    // fuzzy
    using SFuzzyData = CLightData::SFuzzyData;
    SFuzzyData*  m_FuzzyData;

    virtual void OnUpdateTransform();
    void         OnTypeChange(PropValue* value);

    void         OnFuzzyFlagChange(PropValue* value);
    void         OnFuzzyDataChange(PropValue* value);
    void         OnFuzzyTypeChange(PropValue* value);

    void         OnFuzzyGenerateClick(ButtonValue* value, bool& bModif, bool& bSafe);
    void         OnAutoClick(ButtonValue* value, bool& bModif, bool& bSafe);
    void         OnNeedUpdate(PropValue* value);

    void         OnPointDataChange(PropValue* value);
    void         OnAttenuationDraw(CanvasValue* sender);
    void         OnPointDataTestEqual(CanvasValue* a, CanvasValue* b, bool& res);

protected:
    //    virtual Fvector& GetPosition	()						{ return m_D3D.position; 	}
    //    virtual void 	SetPosition		(const Fvector& pos)	{ m_D3D.position.set(pos);	UpdateTransform();}

public:
    void Bind(const CLightData& Data, int Part);
    void Capture(CLightData& Data) const;
    CLight(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~CLight();
    void         CopyFrom(CLight* src);
    virtual bool CanAttach()
    {
        return true;
    }

    // pick functions
    virtual bool RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf = NULL);
    virtual bool FrustumPick(const CFrustum& frustum);

    // change position/orientation methods
    virtual void Scale(Fvector& amount)
    {
        ;
    }

    // placement functions
    virtual bool GetBox(Fbox& box);

    // file system function
    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual void FillProp(LPCSTR pref, PropItemVec& items);

    void         FillPointProp(LPCSTR pref, PropItemVec& items);
    void         FillSpotProp(LPCSTR pref, PropItemVec& items);
    void         FillAttProp(LPCSTR pref, PropItemVec& items);
    virtual bool GetSummaryInfo(SSceneSummary* inf);

    // render utility function
    void         AffectD3D(BOOL flag);

    virtual void Render(int priority, bool strictB2F);
    virtual void OnFrame();
    void         Update();

    LPCSTR       GetLControlName();

    // events
    virtual void OnShowHint(SStringVec& dest);
};
