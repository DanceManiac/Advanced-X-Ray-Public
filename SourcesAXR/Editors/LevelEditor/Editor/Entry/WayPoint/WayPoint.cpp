// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/WayPoint/WayPoint.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/WayPoint/WayPoint.h"
#include "../../Tools/WayPoint/ESceneWayTools.h"
#include "../../Tools/WayPoint/ESceneWayControls.h"
#include "../../../UI/Tools/UIWayTool.h"

#define WAYPOINT_SIZE   1.5f
#define WAYPOINT_RADIUS WAYPOINT_SIZE * .5f

bool IsPointMode()
{
    return LTools->GetSubTarget() == estWayModePoint;
}

// Way Point
void CWayPoint::GetBox(Fbox& bb)
{
    bb.set(m_vPosition, m_vPosition);
    bb.max.y += WAYPOINT_SIZE;
    bb.max.x += WAYPOINT_RADIUS;
    bb.max.z += WAYPOINT_RADIUS;
    bb.min.x -= WAYPOINT_RADIUS;
    bb.min.z -= WAYPOINT_RADIUS;
}
void CWayPoint::Render(LPCSTR parent_name, bool bParentSelect)
{
    Fvector pos;
    pos.set(m_vPosition.x, m_vPosition.y + WAYPOINT_SIZE * 0.85f, m_vPosition.z);
    DU->DrawCross(pos, WAYPOINT_RADIUS, WAYPOINT_SIZE * 0.85f, WAYPOINT_RADIUS, WAYPOINT_RADIUS, WAYPOINT_SIZE * 0.15f, WAYPOINT_RADIUS, 0xff00ff00);
    // draw links
    Fvector p1;
    p1.set(m_vPosition.x, m_vPosition.y + WAYPOINT_SIZE * 0.85f, m_vPosition.z);

    if (bParentSelect)
    {
        u32       c    = (m_bSelected) ? 0xFF80FF70 : 0xFFFFFFFF;
        u32       s    = 0xFF000000;

        xr_string hint = xr_string(" ") + parent_name;
        hint += " [";
        hint += *m_Name;
        hint += "]";
        Fvector p2;
        for (WPLIt it = m_Links.begin(); it != m_Links.end(); it++)
        {
            SWPLink* O = (SWPLink*)(*it);
            p2.set(O->way_point->m_vPosition.x, O->way_point->m_vPosition.y + WAYPOINT_SIZE * 0.85f, O->way_point->m_vPosition.z);
            Fvector xx;
            xx.sub(p2, p1);
            xx.mul(0.95f);
            xx.add(p1);
            DU->OutText(xx, *shared_str().printf("P: %1.2f", O->probability), c, s);
        }
        DU->OutText(m_vPosition, hint.c_str(), c, s);
    }

    Fvector p2;
    u32     l = 0xff606000;
    if (bParentSelect)
        l = m_bSelected ? 0xffffff00 : 0xff909000;
    for (WPLIt it = m_Links.begin(); it != m_Links.end(); it++)
    {
        SWPLink* O = (SWPLink*)(*it);
        p2.set(O->way_point->m_vPosition.x, O->way_point->m_vPosition.y + WAYPOINT_SIZE * 0.85f, O->way_point->m_vPosition.z);
        DU->DrawLink(p1, p2, 0.25f, l);
    }
    if (bParentSelect && m_bSelected)
    {
        Fbox bb;
        GetBox(bb);
        u32 clr = 0xffffffff;
        DU->DrawSelectionBoxB(bb, &clr);
    }
}
bool CWayPoint::RayPick(float& distance, const Fvector& S, const Fvector& D)
{
    Fvector ray2;
    ray2.sub(m_vPosition, S);
    ray2.y += WAYPOINT_RADIUS;

    float d = ray2.dotproduct(D);
    if (d > 0)
    {
        float d2 = ray2.magnitude();
        if (((d2 * d2 - d * d) < (WAYPOINT_RADIUS * WAYPOINT_RADIUS)) && (d > WAYPOINT_RADIUS))
        {
            if (d < distance)
            {
                distance = d;
                return true;
            }
        }
    }
    return false;
}
bool CWayPoint::FrustumPick(const CFrustum& frustum)
{
    Fvector P = m_vPosition;
    P.y += WAYPOINT_RADIUS;
    return (frustum.testSphere_dirty(P, WAYPOINT_RADIUS)) ? true : false;
}
bool CWayPoint::FrustumSelect(int flag, const CFrustum& frustum)
{
    if (FrustumPick(frustum))
    {
        Select(flag);
        return true;
    }
    return false;
}
void CWayPoint::Select(int flag)
{
    m_bSelected = (flag == -1) ? (m_bSelected ? false : true) : flag;
    UI->RedrawScene();
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}
CWayObject::CWayObject(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}

void CWayObject::Construct(LPVOID data)
{
    FClassID = OBJCLASS_WAY;
    m_Type   = wtPatrolPath;
    AppendWayPoint();
}

void CWayObject::Bind(const CWayObjectData& Data, int Part)
{
    CopyRoute(Data);
    save_id = Part;
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    UpdateTransform(true);
}

void CWayObject::Capture(CWayObjectData& Data) const
{
    Data.CopyRoute(*this);
    Data.Name = FName;
    Data.Position = GetPosition();
    Data.Rotation = FRotation;
    Data.Scale = FScale;
}

void CWayObject::Select(int flag)
{
    if (IsPointMode())
    {
        if (Selected())
        {
            for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
                (*it)->Select(flag);
        }
    }
    else
    {
        inherited::Select(flag);
    }
}

bool CWayObject::RaySelect(int flag, const Fvector& start, const Fvector& dir, bool bRayTest)
{
    if (IsPointMode())
    {
        float      dist    = UI->ZFar();
        CWayPoint* nearest = 0;
        dist               = UI->ZFar();
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
            if ((*it)->RayPick(dist, start, dir))
                nearest = *it;
        if (nearest != 0)
        {
            nearest->Select(flag);
            return true;
        }
    }
    else
        return inherited::RaySelect(flag, start, dir, bRayTest);
    return false;
}

bool CWayObject::FrustumSelect(int flag, const CFrustum& frustum)
{
    if (IsPointMode())
    {
        if (Selected())
        {
            bool bRes = false;
            for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
                bRes |= (*it)->FrustumSelect(flag, frustum);
            return true;
        }
        return false;
    }
    else
        return inherited::FrustumSelect(flag, frustum);
}

bool CWayObject::GetBox(Fbox& box)
{
    box.invalidate();
    for (WPVec::const_iterator it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        box.modify((*it)->m_vPosition);

    box.max.x += WAYPOINT_RADIUS;
    box.max.z += WAYPOINT_RADIUS;
    box.max.y += WAYPOINT_SIZE;
    box.min.x -= WAYPOINT_RADIUS;
    box.min.z -= WAYPOINT_RADIUS;
    return true;
}

void CWayObject::MoveTo(const Fvector& pos, const Fvector& up)
{
    if (IsPointMode())
    {
        CWayPoint* sel_point = 0;
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
            if ((*it)->m_bSelected)
            {
                if (sel_point)
                {
                    Msg("! Only one selected way point supported.");
                    return;
                }
                sel_point = *it;
            }
        if (sel_point)
            sel_point->m_vPosition.set(pos);
    }
    else
    {
        if (!m_WayPoints.empty())
        {
            Fvector diff;
            diff.sub(pos, m_WayPoints.front()->m_vPosition);
            for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
                (*it)->m_vPosition.add(diff);
        }
    }
}

void CWayObject::Move(Fvector& amount)
{
    if (IsPointMode())
    {
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
            if ((*it)->m_bSelected)
                (*it)->m_vPosition.add(amount);
    }
    else
    {
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
            (*it)->m_vPosition.add(amount);
    }
}

void CWayObject::Render(int priority, bool strictB2F)
{
    //	inherited::Render(priority, strictB2F);
    if ((1 == priority) && (false == strictB2F))
    {
        DRender->CacheSetXformWorld(Fidentity);
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
            (*it)->Render(GetName(), Selected());
        if (Selected())
        {
            u32  clr = 0xFFFFFFFF;
            Fbox bb;
            GetBox(bb);
            DU->DrawSelectionBoxB(bb, &clr);
        }
    }
}

bool CWayObject::RayPick(float& distance, const Fvector& S, const Fvector& D, SRayPickInfo* pinf)
{
    bool bPick = false;
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        if ((*it)->RayPick(distance, S, D))
            bPick = true;
    return bPick;
}

bool CWayObject::FrustumPick(const CFrustum& frustum)
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        if ((*it)->FrustumPick(frustum))
            return true;
    return false;
}

bool CWayObject::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    return CWayObjectData::LoadLTX(ini, sect_name) && CCustomObject::LoadLTX(ini, sect_name);
}

void CWayObject::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    CCustomObject::SaveLTX(ini, sect_name);
    Position = GetPosition();
    Rotation = FRotation;
    CCustomObjectData::Scale = FScale;
    Name = FName;
    CWayObjectData::SaveLTX(ini, sect_name);
}

bool CWayObject::LoadStream(IReader& F)
{
    Clear();

    u16        version = 0;
    shared_str buf;

    if (!F.find_chunk(WAYOBJECT_CHUNK_VERSION))
        return false;
    if (!F.r_chunk(WAYOBJECT_CHUNK_VERSION, &version))
        return false;
    if (version != WAYOBJECT_VERSION)
    {
        Msg("& CWayPoint: Unsupported version.");
        return false;
    }

    if (!CCustomObject::LoadStream(F))
        return false;

    if (!F.find_chunk(WAYOBJECT_CHUNK_POINTS))
        return false;
    const u16 Count = F.r_u16();
    if (!Count || Count > 10000 || Count > F.elapsed() / 19)
        return false;
    m_WayPoints.resize(Count);
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
    {
        CWayPoint* W = xr_new<CWayPoint>("");
        *it          = W;
        F.r_fvector3(W->m_vPosition);
        W->m_Flags.assign(F.r_u32());
        W->m_bSelected = F.r_u16();
        F.r_stringZ(buf);
        W->m_Name = buf.c_str();
    }

    if (!F.find_chunk(WAYOBJECT_CHUNK_LINKS))
        return false;
    int l_cnt = F.r_u16();
    for (int k = 0; k < l_cnt; k++)
    {
        int   idx0 = F.r_u16();
        int   idx1 = F.r_u16();
        float pb   = F.r_float();
        if (idx0 >= Count || idx1 >= Count || idx0 == idx1 || !_valid(pb))
            return false;
        m_WayPoints[idx0]->CreateLink(m_WayPoints[idx1], pb);
    }

    if (!F.find_chunk(WAYOBJECT_CHUNK_TYPE))
        return false;
    m_Type = EWayType(F.r_u32());

    return true;
}

void CWayObject::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);

    F.open_chunk(WAYOBJECT_CHUNK_VERSION);
    F.w_u16(WAYOBJECT_VERSION);
    F.close_chunk();

    int l_cnt = 0;
    F.open_chunk(WAYOBJECT_CHUNK_POINTS);
    F.w_u16((u16)m_WayPoints.size());
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
    {
        CWayPoint* W = *it;
        F.w_fvector3(W->m_vPosition);
        F.w_u32(W->m_Flags.get());
        F.w_u16((u16)W->m_bSelected);
        F.w_stringZ(*W->m_Name ? *W->m_Name : "");
        l_cnt += W->m_Links.size();
    }
    F.close_chunk();

    F.open_chunk(WAYOBJECT_CHUNK_LINKS);
    F.w_u16((u16)l_cnt);
    for (auto it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
    {
        CWayPoint* W    = *it;
        int        from = it - m_WayPoints.begin();
        for (WPLIt l_it = W->m_Links.begin(); l_it != W->m_Links.end(); l_it++)
        {
            WPIt to = std::find(m_WayPoints.begin(), m_WayPoints.end(), (*l_it)->way_point);
            R_ASSERT(to != m_WayPoints.end());
            F.w_u16((u16)from);
            F.w_u16((u16)(to - m_WayPoints.begin()));
            F.w_float((*l_it)->probability);
        }
    }
    F.close_chunk();

    F.open_chunk(WAYOBJECT_CHUNK_TYPE);
    F.w_u32(m_Type);
    F.close_chunk();
}

bool CWayObject::ExportGame(SExportStreams* F)
{
    F->patrolpath.stream.open_chunk(F->patrolpath.chunk++);
    {
        F->patrolpath.stream.open_chunk(WAYOBJECT_CHUNK_VERSION);
        F->patrolpath.stream.w_u16(WAYOBJECT_VERSION);
        F->patrolpath.stream.close_chunk();

        F->patrolpath.stream.open_chunk(WAYOBJECT_CHUNK_NAME);
        F->patrolpath.stream.w_stringZ(GetName());
        F->patrolpath.stream.close_chunk();

        int l_cnt = 0;
        F->patrolpath.stream.open_chunk(WAYOBJECT_CHUNK_POINTS);
        F->patrolpath.stream.w_u16((u16)m_WayPoints.size());
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        {
            CWayPoint* W = *it;
            F->patrolpath.stream.w_fvector3(W->m_vPosition);
            F->patrolpath.stream.w_u32(W->m_Flags.get());
            F->patrolpath.stream.w_stringZ(*W->m_Name ? *W->m_Name : "");
            l_cnt += W->m_Links.size();
        }
        F->patrolpath.stream.close_chunk();

        F->patrolpath.stream.open_chunk(WAYOBJECT_CHUNK_LINKS);
        F->patrolpath.stream.w_u16((u16)l_cnt);
        for (auto it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        {
            CWayPoint* W    = *it;
            int        from = it - m_WayPoints.begin();
            for (WPLIt l_it = W->m_Links.begin(); l_it != W->m_Links.end(); l_it++)
            {
                WPIt to = std::find(m_WayPoints.begin(), m_WayPoints.end(), (*l_it)->way_point);
                R_ASSERT(to != m_WayPoints.end());
                F->patrolpath.stream.w_u16((u16)from);
                F->patrolpath.stream.w_u16((u16)(to - m_WayPoints.begin()));
                F->patrolpath.stream.w_float((*l_it)->probability);
            }
        }
        F->patrolpath.stream.close_chunk();
    }
    F->patrolpath.stream.close_chunk();
    return true;
}

CWayPoint* CWayObject::FindWayPoint(const shared_str& nm)
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        if ((*it)->m_Name.equal(nm))
            return *it;
    return 0;
}

bool CWayObject::OnWayPointNameAfterEdit(PropValue* sender, shared_str& edit_val)
{
    xr_string name = edit_val.c_str();
    xr_strlwr(name);
    edit_val = name.c_str();
    return !FindWayPoint(edit_val);
}

void CWayObject::OnNameChange(PropValue* sender)
{
    SetName(FName.c_str());
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CWayObject::FillProp(LPCSTR pref, PropItemVec& items)
{
    //.	inherited::FillProp	(pref,items);

    PropValue* V;

    FName = GetName();
    V     = PHelper().CreateNameCB(items, PrepareKey(pref, "Way Name"), &FName, NULL, NULL, RTextValue::TOnAfterEditEvent(this, &CCustomObject::OnObjectNameAfterEdit));
    V->OnChangeEvent.bind(this, &CWayObject::OnNameChange);

    if (IsPointMode())
    {
        for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); ++it)
        {
            CWayPoint* W = *it;
            if ((*it)->m_bSelected)
            {
                PHelper().CreateNameCB(items, PrepareKey(pref, "Way Point\\Name"), &W->m_Name, 0, 0, RTextValue::TOnAfterEditEvent(this, &CWayObject::OnWayPointNameAfterEdit));
                PHelper().CreateVector(items, PrepareKey(pref, "Way Point\\Transform\\Position"), &W->m_vPosition, -10000, 10000, 0.01, 2);

                for (WPLIt l_it = W->m_Links.begin(); l_it != W->m_Links.end(); l_it++)
                    PHelper().CreateFloat(items, PrepareKey(pref, "Way Point\\Links", *(*l_it)->way_point->m_Name), &(*l_it)->probability);

                for (int k = 0; k < 32; k++)
                    PHelper().CreateFlag32(items, PrepareKey(pref, "Way Point\\Flags", *shared_str().printf("%d", k)), &W->m_Flags, 1u << k);
            }
        }
    }
}

bool CWayObject::OnSelectionRemove()
{
    if (IsPointMode())
    {
        RemoveSelectedPoints();
        return m_WayPoints.empty();
    }
    else
        return true;
}
