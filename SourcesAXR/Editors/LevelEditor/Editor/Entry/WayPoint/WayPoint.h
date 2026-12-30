// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/WayPoint/WayPoint.h
#pragma once

#include "../CustomObject.h"
#include "../../../Scene/WayPoint.h"
#include "../../../../../xrServerEntities/LevelGameDef.h"

class CWayObject: public CCustomObject, public CWayObjectData
{
protected:
    friend class TfrmPropertiesWayPoint;
    friend class CPatrolPath;
    friend class CPatrolPoint;

    typedef CCustomObject inherited;
    CWayPoint*            FindWayPoint(const shared_str& nm);
    void                  FindWPByName(LPCSTR new_name, bool& res)
    {
        res = !!FindWayPoint(new_name);
    }
    bool OnWayPointNameAfterEdit(PropValue* sender, shared_str& edit_val);
    void OnNameChange(PropValue* sender);

public:
    void Bind(const CWayObjectData& Data, int Part);
    void Capture(CWayObjectData& Data) const;
    CWayObject(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~CWayObject() = default;

    virtual bool CanAttach()
    {
        return true;
    }

    EWayType GetType()
    {
        return EWayType(m_Type);
    }

    virtual void Select(int flag);
    virtual bool RaySelect(int flag, const Fvector& start, const Fvector& dir, bool bRayTest = false);   // flag 1,0,-1 (-1 invert)
    virtual bool FrustumSelect(int flag, const CFrustum& frustum);


    // change position/orientation methods
    virtual void MoveTo(const Fvector& pos, const Fvector& up);
    virtual void Move(Fvector& amount);
    virtual void RotateParent(Fvector& axis, float angle)
    {
        ;
    }
    virtual void RotateLocal(Fvector& axis, float angle)
    {
        ;
    }
    virtual void RotatePivot(const Fmatrix& prev_inv, const Fmatrix& current)
    {
        ;
    }
    virtual void Scale(Fvector& amount)
    {
        ;
    }
    virtual void ScalePivot(const Fmatrix& prev_inv, const Fmatrix& current, Fvector& amount)
    {
        ;
    }

    virtual bool           GetBox(Fbox& box);
    virtual void           Render(int priority, bool strictB2F);
    virtual bool           RayPick(float& distance, const Fvector& S, const Fvector& D, SRayPickInfo* pinf = NULL);
    virtual bool           FrustumPick(const CFrustum& frustum);

    virtual bool           LoadStream(IReader&);
    virtual bool           LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void           SaveStream(IWriter&);
    virtual void           SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual bool           ExportGame(SExportStreams* data);

    virtual void           FillProp(LPCSTR pref, PropItemVec& items);

    virtual bool           OnSelectionRemove();

    virtual const Fvector& GetPosition() const
    {
        return m_WayPoints.empty() ? FPosition : m_WayPoints.front()->m_vPosition;
    }
    virtual void SetPosition(const Fvector& pos)
    {
        MoveTo(pos, Fvector().set(0, 1, 0));
        UpdateTransform();
    }
};
