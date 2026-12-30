// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Glow/glow.h
#pragma once
#include "../CustomObject.h"
#include "../../../Scene/ESceneCustomOTool.h"
class IUIShader;

class CFrustum;

class CGlow: public CCustomObject
{
    typedef CCustomObject inherited;
    CInifile::Items SourceFields;
public:
    static void RenderSprite(const Fvector& Center, float Radius, bool Fixed, IUIShader* Shader);
private:
    IUIShader* m_GShader = nullptr;

public:
    enum EFlags
    {
        gfFixedSize = (1 << 0),
        gfForce_u8  = u8(-1)
    };
    void Bind(const CGlowData& Data, int Part);
    void Capture(CGlowData& Data) const;
    shared_str m_ShaderName;
    shared_str m_TexName;
    float      m_fRadius;
    Flags8     m_Flags;

    bool       m_bDefLoad;
    void       ShaderChange(PropValue* value);

private:
    mutable Fvector Ftemp;

protected:
    virtual const Fvector& GetScale() const
    {
        Ftemp.set(m_fRadius, m_fRadius, m_fRadius);
        return Ftemp;
    }
    virtual void SetScale(const Fvector& sc)
    {
        float v = m_fRadius;
        if (!fsimilar(FScale.x, sc.x))
            v = sc.x;
        if (!fsimilar(FScale.y, sc.y))
            v = sc.y;
        if (!fsimilar(FScale.z, sc.z))
            v = sc.z;
        FScale.set(v, v, v);
        m_fRadius = v;
        UpdateTransform();
    }

public:
    CGlow(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~CGlow();
    virtual bool CanAttach()
    {
        return true;
    }



    virtual void Render(int priority, bool strictB2F);
    virtual bool RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf = NULL);
    virtual bool FrustumPick(const CFrustum& frustum);

    virtual bool LoadStream(IReader&);
    virtual bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void SaveStream(IWriter&);
    virtual void SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual bool GetBox(Fbox& box);
    virtual void FillProp(LPCSTR pref, PropItemVec& values);

    // device dependent routine
    virtual void OnDeviceCreate();
    virtual void OnDeviceDestroy();

    virtual bool GetSummaryInfo(SSceneSummary* inf);
};
