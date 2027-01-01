// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/WayPoint/WayPoint.h
#pragma once
#include "ESceneCustomOTool.h"

class CFrustum;
class CWayPoint;
struct SWPLink
{
    CWayPoint* way_point;
    float probability;
    SWPLink(CWayPoint* wp, float pb) : way_point(wp), probability(pb) {}
};
using WPLVec = xr_vector<SWPLink*>;
using WPLIt = WPLVec::iterator;
using WPVec = xr_vector<CWayPoint*>;
using WPIt = WPVec::iterator;

class CWayPoint
{
public:
    shared_str m_Name;
    Fvector m_vPosition;
    Flags32 m_Flags;
    bool m_bSelected;
    WPLVec m_Links;
    CWayPoint(LPCSTR name);
    CWayPoint(const CWayPoint&) = delete;
    ~CWayPoint();
    void Render(LPCSTR parent_name, bool bParentSelect);
    bool RayPick(float& distance, const Fvector& S, const Fvector& D);
    bool FrustumPick(const CFrustum& frustum);
    bool FrustumSelect(int flag, const CFrustum& frustum);
    void Select(int flag);
    void MoveTo(const Fvector& pos) { m_vPosition.set(pos); }
    void GetBox(Fbox& bb);
    WPLIt FindLink(CWayPoint* P);
    bool AppendLink(CWayPoint* P, float pb);
    void CreateLink(CWayPoint* P, float pb);
    bool DeleteLink(CWayPoint* P);
    bool RemoveLink(CWayPoint* P);
    void InvertLink(CWayPoint* P);
    void Convert1Link(CWayPoint* P);
    void Convert2Link(CWayPoint* P);
    bool AddSingleLink(CWayPoint* P);
    bool AddDoubleLink(CWayPoint* P);
};

struct CWayObjectData : CSingleSectionObject
{
    WPVec m_WayPoints;
    u32 m_Type = 0;
    CWayObjectData() = default;
    void CopyRoute(const CWayObjectData& Source);
    CWayObjectData(CWayObjectData&& Source) noexcept;
    ~CWayObjectData();
    void Clear();
    void InvertLink();
    void Convert1Link();
    void Convert2Link();
    void RemoveLink();
    bool Add1Link();
    bool Add2Link();
    void RemoveSelectedPoints();
    int GetSelectedPoints(WPVec& lst);
    CWayPoint* GetFirstSelected();
    CWayPoint* AppendWayPoint();
    bool LoadLTX(CInifile& ini, LPCSTR sect_name);
    void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
};
