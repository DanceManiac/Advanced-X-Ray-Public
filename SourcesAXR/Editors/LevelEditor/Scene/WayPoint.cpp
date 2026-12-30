// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/WayPoint/WayPoint.cpp
#include "../../../xrCore/xrCore.h"
#include "WayPoint.h"

static constexpr u32 WAYOBJECT_VERSION = 0x13;

CWayPoint::CWayPoint(LPCSTR name)
{
    m_Name = name;
    m_vPosition.set(0, 0, 0);
    m_Flags.zero();
    m_bSelected = false;
}

CWayPoint::~CWayPoint()
{
    for (WPLIt it = m_Links.begin(); it != m_Links.end(); it++)
        xr_delete(*it);
    m_Links.clear();
}
WPLIt CWayPoint::FindLink(CWayPoint* P)
{
    for (WPLIt it = m_Links.begin(); it != m_Links.end(); it++)
        if ((*it)->way_point == P)
            return it;
    return m_Links.end();
}
void CWayPoint::InvertLink(CWayPoint* P)
{
    WPLIt A = FindLink(P);
    WPLIt B = P->FindLink(this);
    bool  a = (A != m_Links.end()), b = (B != P->m_Links.end());
    float p_a;
    float p_b;
    if (a)
    {
        p_a = (*A)->probability;
        xr_delete(*A);
        m_Links.erase(A);
    }
    if (b)
    {
        p_b = (*B)->probability;
        xr_delete(*B);
        P->m_Links.erase(B);
    }
    if (a)
    {
        P->CreateLink(this, p_a);
    }
    if (b)
    {
        CreateLink(P, p_b);
    }
}
void CWayPoint::Convert1Link(CWayPoint* P)
{
    WPLIt A = FindLink(P);
    WPLIt B = P->FindLink(this);
    bool  a = (A != m_Links.end()), b = (B != P->m_Links.end());
    float p_a = 1.f;
    float p_b = 1.f;
    if ((a && !b) || (!a && b) || (!a && !b))
        return;
    if (a)
    {
        p_a = (*A)->probability;
        xr_delete(*A);
        m_Links.erase(A);
    }

    if (b)
    {
        //        p_b = (*B)->probability;
        xr_delete(*B);
        P->m_Links.erase(B);
    }

    CreateLink(P, p_a);
}
void CWayPoint::Convert2Link(CWayPoint* P)
{
    WPLIt A = FindLink(P);
    WPLIt B = P->FindLink(this);
    bool  a = (A != m_Links.end()), b = (B != P->m_Links.end());
    float p_a = 1.f;
    float p_b = 1.f;
    if ((a && b) || (!a && !b))
        return;
    if (a)
    {
        p_a = (*A)->probability;
        xr_delete(*A);
        m_Links.erase(A);
    }
    if (b)
    {
        p_b = (*B)->probability;
        xr_delete(*B);
        P->m_Links.erase(B);
    }
    P->CreateLink(this, p_b);
    CreateLink(P, p_a);
}
void CWayPoint::CreateLink(CWayPoint* P, float pb)
{
    if (P != this)
        m_Links.push_back(xr_new<SWPLink>(P, pb));
}
bool CWayPoint::AppendLink(CWayPoint* P, float pb)
{
    if (P != this && FindLink(P) == m_Links.end())
    {
        CreateLink(P, pb);
        return true;
    }
    return false;
}
bool CWayPoint::DeleteLink(CWayPoint* P)
{
    WPLIt it = FindLink(P);
    if (it != m_Links.end())
    {
        xr_delete(*it);
        m_Links.erase(it);
        return true;
    }
    return false;
}
bool CWayPoint::AddSingleLink(CWayPoint* P)
{
    return AppendLink(P, 1.f);
}
bool CWayPoint::AddDoubleLink(CWayPoint* P)
{
    bool bRes = AppendLink(P, 1.f);
    bRes |= P->AppendLink(this, 1.f);
    return bRes;
}
bool CWayPoint::RemoveLink(CWayPoint* P)
{
    bool Removed = DeleteLink(P);
    return P->DeleteLink(this) || Removed;
}

CWayObjectData::CWayObjectData(CWayObjectData&& Source) noexcept : CSingleSectionObject(std::move(Source)), m_Type(Source.m_Type)
{
    m_WayPoints.swap(Source.m_WayPoints);
}

void CWayObjectData::CopyRoute(const CWayObjectData& Source)
{
    if (this == &Source)
        return;
    Clear();
    static_cast<CSingleSectionObject&>(*this) = Source;
    m_Type = Source.m_Type;
    xr_map<const CWayPoint*, CWayPoint*> Copies;
    for (auto Original : Source.m_WayPoints)
    {
        auto Point = xr_new<CWayPoint>(*Original->m_Name);
        Point->m_vPosition = Original->m_vPosition;
        Point->m_Flags = Original->m_Flags;
        Point->m_bSelected = Original->m_bSelected;
        Copies.emplace(Original, Point);
        m_WayPoints.push_back(Point);
    }
    for (auto Original : Source.m_WayPoints)
        for (auto Link : Original->m_Links)
            Copies.at(Original)->CreateLink(Copies.at(Link->way_point), Link->probability);
}

CWayObjectData::~CWayObjectData()
{
    Clear();
}

void CWayObjectData::Clear()
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        xr_delete(*it);
    m_WayPoints.clear();
}

void CWayObjectData::InvertLink()
{
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        _A1--;
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A;
            _B++;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                A->InvertLink(B);
            }
        }
    }
}

void CWayObjectData::Convert1Link()
{
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        _A1--;
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A;
            _B++;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                A->Convert1Link(B);
            }
        }
    }
}

void CWayObjectData::Convert2Link()
{
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        _A1--;
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A;
            _B++;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                A->Convert2Link(B);
            }
        }
    }
}

bool CWayObjectData::Add1Link()
{
    bool  bRes = false;
    // RemoveLink();
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        _A1--;
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A;
            _B++;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                bRes |= A->AddSingleLink(B);
                A->InvertLink(B);
            }
        }
    }
    return bRes;
}

bool CWayObjectData::Add2Link()
{
    bool  bRes = false;
    // RemoveLink();
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        _A1--;
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A;
            _B++;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                bRes |= A->AddDoubleLink(B);
            }
        }
    }
    return bRes;
}

void CWayObjectData::RemoveLink()
{
    WPVec objects;
    if (GetSelectedPoints(objects))
    {
        WPIt _A0 = objects.begin();
        WPIt _A1 = objects.end();
        WPIt _B1 = objects.end();
        for (WPIt _A = _A0; _A != _A1; _A++)
        {
            CWayPoint* A  = (CWayPoint*)(*_A);
            WPIt       _B = _A0;
            for (; _B != _B1; _B++)
            {
                CWayPoint* B = (CWayPoint*)(*_B);
                A->RemoveLink(B);
            }
        }
    }
}

void CWayObjectData::RemoveSelectedPoints()
{
    for (WPIt f_it = m_WayPoints.begin(); f_it != m_WayPoints.end(); f_it++)
    {
        if ((*f_it)->m_bSelected)
        {
            for (WPIt l_it = m_WayPoints.begin(); l_it != m_WayPoints.end(); l_it++)
            {
                if (l_it == f_it)
                    continue;
                (*l_it)->DeleteLink(*f_it);
            }
        }
    }
    for (int i = 0; i < (int)m_WayPoints.size(); i++)
        if (m_WayPoints[i]->m_bSelected)
        {
            WPIt it = m_WayPoints.begin() + i;
            xr_delete(*it);
            m_WayPoints.erase(it);
            i--;
        }
}

int CWayObjectData::GetSelectedPoints(WPVec& lst)
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        if ((*it)->m_bSelected)
            lst.push_back(*it);
    return lst.size();
}

CWayPoint* CWayObjectData::GetFirstSelected()
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        if ((*it)->m_bSelected)
            return *it;
    return 0;
}

CWayPoint* CWayObjectData::AppendWayPoint()
{
    for (WPIt it = m_WayPoints.begin(); it != m_WayPoints.end(); it++)
        (*it)->m_bSelected = false;
    string_path buffer;
    {
        const char* pref = "wp";
        for (int i = 0; true; i++)
        {
            bool      result;
            xr_string temp;
            if (i == 0)
            {
                temp = pref;
            }
            else
            {
                xr_sprintf(buffer, "%s_%02d", pref, i - 1);
                temp = buffer;
            }
            result = std::any_of(m_WayPoints.begin(), m_WayPoints.end(),
                [&](CWayPoint* Point) { return !xr_strcmp(*Point->m_Name, temp.c_str()); });
            if (!result)
            {
                xr_strcpy(buffer, 256, temp.c_str());
                break;
            }
        }
    }
    m_WayPoints.push_back(xr_new<CWayPoint>(buffer));
    m_WayPoints.back()->m_bSelected = true;
    return m_WayPoints.back();
}

bool CWayObjectData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    Clear();
    if (!ReadSection(ini, sect_name, 7) || ini.r_u32(sect_name, "version") != WAYOBJECT_VERSION ||
        ini.r_u32(sect_name, "clsid") != 7 || !ini.line_exist(sect_name, "wp_count") || !ini.line_exist(sect_name, "type"))
        return false;
    u32 cnt = ini.r_u32(sect_name, "wp_count");
    auto& Fields = ini.r_section(sect_name).Data;
    if (!cnt || cnt > 10000 || cnt > Fields.size() / 4)
        return false;
    m_WayPoints.resize(cnt, nullptr);
    string128 buff;
    for (u32 wp_idx = 0; wp_idx < cnt; ++wp_idx)
    {
        for (LPCSTR Suffix : { "pos", "flags", "selected", "name" })
        {
            xr_sprintf(buff, "wp_%u_%s", wp_idx, Suffix);
            if (!ini.line_exist(sect_name, buff) || !ini.r_string(sect_name, buff))
                return false;
        }
        CWayPoint* W = m_WayPoints[wp_idx] = xr_new<CWayPoint>("");
        xr_sprintf(buff, "wp_%u_pos", wp_idx);
        W->m_vPosition = ini.r_fvector3(sect_name, buff);

        xr_sprintf(buff, "wp_%d_flags", wp_idx);
        W->m_Flags.assign(ini.r_u32(sect_name, buff));

        xr_sprintf(buff, "wp_%d_selected", wp_idx);
        W->m_bSelected = ini.r_bool(sect_name, buff);

        xr_sprintf(buff, "wp_%d_name", wp_idx);
        W->m_Name = ini.r_string(sect_name, buff);

        if (!_valid(W->m_vPosition))
            return false;
    }
    for (const auto& Field : Fields)
    {
        if (!Field.first.size() || strncmp(*Field.first, "link_wp_", 8))
            continue;
        u32 From, Slot;
        char Tail;
        if (!Field.second.size() || sscanf(*Field.first, "link_wp_%4u_%4u%c", &From, &Slot, &Tail) != 2 || From >= cnt)
            return false;
        Fvector2 Value;
        if (sscanf(*Field.second, "%f,%f%c", &Value.x, &Value.y, &Tail) != 2 ||
            !_valid(Value.x) || !_valid(Value.y) || Value.x < 0 || Value.x >= cnt || Value.x != float(u32(Value.x)) ||
            !m_WayPoints[From]->AppendLink(m_WayPoints[u32(Value.x)], Value.y))
            return false;
    }
    m_Type = ini.r_u32(sect_name, "type");
    return true;
}

void CWayObjectData::SaveLTX(CInifile& ini, LPCSTR sect_name) const
{
    WriteSection(ini, sect_name, 7, WAYOBJECT_VERSION);
    // The original template still contains removed points and links after editing.
    xr_vector<shared_str> Keys;
    for (const auto& Field : ini.r_section(sect_name).Data)
        if (Field.first.size() && (!strncmp(*Field.first, "link_wp_", 8) || !strncmp(*Field.first, "wp_", 3)))
            Keys.push_back(Field.first);
    for (const auto& Key : Keys)
        ini.remove_line(sect_name, *Key);


    ini.w_u32(sect_name, "wp_count", m_WayPoints.size());

    u32       wp_idx = 0;
    string128 buff;
    for (auto it = m_WayPoints.begin(); it != m_WayPoints.end(); ++it, ++wp_idx)
    {
        CWayPoint* W = *it;
        xr_sprintf(buff, "wp_%d_pos", wp_idx);
        ini.w_fvector3(sect_name, buff, W->m_vPosition);
        xr_sprintf(buff, "wp_%d_flags", wp_idx);
        ini.w_u32(sect_name, buff, W->m_Flags.get());

        xr_sprintf(buff, "wp_%d_selected", wp_idx);
        ini.w_bool(sect_name, buff, W->m_bSelected);

        xr_sprintf(buff, "wp_%d_name", wp_idx);
        ini.w_string(sect_name, buff, *W->m_Name ? *W->m_Name : "");
    }
    wp_idx = 0;
    for (auto it = m_WayPoints.begin(); it != m_WayPoints.end(); ++it, ++wp_idx)
    {
        CWayPoint* W        = *it;
        u32        link_idx = 0;
        for (WPLIt l_it = W->m_Links.begin(); l_it != W->m_Links.end(); ++l_it, ++link_idx)
        {
            xr_sprintf(buff, "link_wp_%4d_%4d", wp_idx, link_idx);

            auto to = std::find(m_WayPoints.begin(), m_WayPoints.end(), (*l_it)->way_point);

            R_ASSERT(to != m_WayPoints.end());
            Fvector2 tmp;
            tmp.set(float((to - m_WayPoints.begin())), (*l_it)->probability);
            ini.w_fvector2(sect_name, buff, tmp);
        }
    }
    ini.w_u32(sect_name, "type", m_Type);
}
