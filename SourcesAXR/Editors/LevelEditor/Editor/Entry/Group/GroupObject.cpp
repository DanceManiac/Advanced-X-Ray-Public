// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Group/GroupObject.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Group/GroupObject.h"
#include "../../Tools/Group/ESceneGroupTools.h"
#include "../../Tools/Group/ESceneGroupControls.h"
#include "../../../UI/Tools/UIGroupTool.h"
#include "../../../../xrECore/Editor/EThumbnail.h"
#pragma hdrstop

#include "GroupObject.h"
#include "../../../../xrECore/Editor/EditorPreferences.h"

#include "../../Tools/Base/ESceneCustomOTools.h"

#include "../../UI_LevelMain.h"

//----------------------------------------------------
#define GROUPOBJ_CURRENT_VERSION_SOC    0x0011
#define GROUPOBJ_CURRENT_VERSION        0x0012
//----------------------------------------------------
#define GROUPOBJ_CHUNK_VERSION          0x0000
#define GROUPOBJ_CHUNK_OBJECT_LIST      0x0001
#define GROUPOBJ_CHUNK_FLAGS            0x0003
#define GROUPOBJ_CHUNK_REFERENCE        0x0004
#define GROUPOBJ_CHUNK_OPEN_OBJECT_LIST 0x0005

CGroupObject::CGroupObject(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}

void CGroupObject::Construct(LPVOID data)
{
    FClassID = OBJCLASS_GROUP;
}

CGroupObject::~CGroupObject() {}

void CGroupObject::Bind(const CGroupObjectData& Data, int Part)
{
    save_id = Part;
    CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Ini.set_override_names(TRUE);
    Data.SaveLTX(Ini, "group");
    if (!LoadLTX(Ini, "group"))
    {
        Msg("! Group '%s': failed to restore one or more members", *Data.Name);
        SetValid(false);
    }
}

void CGroupObject::Capture(CGroupObjectData& Data)
{
    CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Ini.set_override_names(TRUE);
    LUI->Scene.SaveObjectLTX(this, "group", Ini);
    if (!Data.LoadLTX(Ini, "group"))
    {
        Msg("! Group '%s': failed to serialize nested objects", GetName());
        SetValid(false);
    }
}

u32 CGroupObject::GetObjects(ObjectList& lst)
{
    lst.clear();

    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
        lst.push_back(it->pObject);

    return lst.size();
}

void CGroupObject::Select(int flag)
{
    inherited::Select(flag);
    if (EPrefs->object_flags.test(epoSelectInGroup))
    {
        for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
            it->pObject->Select(flag);
    }
}

void CGroupObject::ClearInternal(ObjectsInGroup& v)
{
    for (ObjectsInGroup::iterator it = v.begin(); it != v.end(); ++it)
    {
        it->pObject->m_pOwnerObject = 0;
        // Destruction must also unregister members of a read-only class.
        auto Tool = LUI->Scene.GetOTool(it->pObject->FClassID);
        if (Tool && !Tool->IsEditable())
            Tool->_RemoveObject(it->pObject);
        else
            LUI->Scene.RemoveObject(it->pObject, false, true);
        xr_delete(it->pObject);
    }
    v.clear();
}

void CGroupObject::OnFrame()
{
    inherited::OnFrame();
    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
        it->pObject->OnFrame();
}

bool CGroupObject::LL_AppendObject(CCustomObject* object)
{
    if (!object->CanAttach())
    {
        Msg("! Can't attach object: '%s'", object->GetName());
        return false;
    }
    if (object->GetOwner())
    {
        if (mrNo == ELog.DlgMsg(mtConfirmation, mbYes | mbNo, "Object '%s' already in group '%s'. Change group?", object->GetName(), object->GetOwner()->GetName()))
            return false;

        object->OnDetach();
    }

    object->OnAttach(this);
    object->m_CO_Flags.set(flObjectInGroupUnique, FALSE);
    m_ObjectsInGroup.resize(m_ObjectsInGroup.size() + 1);
    m_ObjectsInGroup.back().pObject = object;

    return true;
}

bool CGroupObject::AppendObjectLoadCB(CCustomObject* object)
{
    object->m_pOwnerObject = this;
    object->m_CO_Flags.set(flObjectInGroup, TRUE);
    m_ObjectsInGroup.resize(m_ObjectsInGroup.size() + 1);
    m_ObjectsInGroup.back().pObject = object;

    string256 buf;
    LUI->Scene.GenObjectName(object->FClassID, buf, object->GetName());
    LPCSTR N = object->GetName();
    if (xr_strcmp(N, buf) != 0)
    {
        Msg("~ Load_Append name changed from[%s] to[%s]", object->GetName(), buf);
        object->SetName(buf);
    }

    LUI->Scene.AppendObject(object, false);

    return true;
}

void CGroupObject::SetRefName(LPCSTR nm)
{
    m_ReferenceName_ = nm;
    if (nm && strstr(nm, "light_preset"))
        save_id = 1;
    else
        save_id = 0;
}

//------------------------------------------------------------------------------
bool CGroupObject::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");
    if (version < 0x0011)
    {
        Msg("! CGroupObject: unsupported file version. Object can't load.");
        return false;
    }
    CCustomObject::LoadLTX(ini, sect_name);

    Flags32 tmp_flags;
    tmp_flags.zero();
    if (version < 0x0012)
        tmp_flags.assign(ini.r_u32(sect_name, "flags"));

    // objects
    if (/*IsOpened()*/ tmp_flags.test((1 << 0)))
    {
        // old opened group save format
        Msg("! old opened group save format");
        return false;
        /*
        u32 cnt = ini.r_u32(sect_name, "objects_in_group_count");
        shared_str tmp;
        string128  buff;

        for (u32 k = 0; k < cnt; ++k)
        {
            m_ObjectsInGroup.resize(m_ObjectsInGroup.size() + 1);
            sprintf(buff, "objects_in_group_%d", k);
            m_ObjectsInGroup.back().ObjectName = ini.r_string(sect_name, buff);
        }
        */
    }
    else
    {
        if (!LUI->Scene.ReadObjectsLTX(ini, sect_name, "ingroup", EScene::TAppendObject(this, &CGroupObject::AppendObjectLoadCB), 0))
        {
            ClearInternal(m_ObjectsInGroup);
            return false;
        }
    }
    if (m_ObjectsInGroup.empty())
        return false;

    SetRefName(ini.r_string(sect_name, "ref_name"));
    if (!m_ReferenceName_.size())
        Msg("ERROR: group '%s' - has empty reference. Corrupted file?", GetName());

    if (version < 0x0012)
    {
        for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
            if (it->pObject)
            {
                it->pObject->m_CO_Flags.set(flObjectInGroup, TRUE);
                it->pObject->m_CO_Flags.set(flObjectInGroupUnique, TRUE);
            }
    }

    // Refresh the group matrix before the next editor command.
    inherited::OnUpdateTransform();
    return true;
}

void CGroupObject::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    CCustomObject::SaveLTX(ini, sect_name);

    ini.w_u32(sect_name, "version", GROUPOBJ_CURRENT_VERSION);

    ObjectList grp_lst;
    GetObjects(grp_lst);
    ObjectList::iterator it;
    for (it = grp_lst.begin(); it != grp_lst.end(); ++it)
        (*it)->m_CO_Flags.set(CCustomObject::flObjectInGroup, FALSE);

    LUI->Scene.SaveObjectsLTX(grp_lst, sect_name, "ingroup", ini);

    for (it = grp_lst.begin(); it != grp_lst.end(); ++it)
        (*it)->m_CO_Flags.set(CCustomObject::flObjectInGroup, TRUE);

    ini.w_string(sect_name, "ref_name", m_ReferenceName_.c_str());
}

//------------------------------------------------------------------------------
bool CGroupObject::LoadStream(IReader& F)
{
    u16 version = 0;

    if (!F.r_chunk(GROUPOBJ_CHUNK_VERSION, &version))
        return false;
    if (version < 0x0011)
    {
        Msg("! CGroupObject: unsupported file version. Object can't load.");
        return false;
    }
    CCustomObject::LoadStream(F);

    Flags32 tmp_flags;
    tmp_flags.zero();
    if (version < 0x0012)
        F.r_chunk(GROUPOBJ_CHUNK_FLAGS, &tmp_flags);

    // In the old SoC format the objects have already been loaded by their
    // own class tools. Resolve the whole list before changing any ownership.
    if (tmp_flags.test(1 << 0))
    {
        if (xrGameManager::GetGame() != EGame::SHOC)
            return false;
        const u32 Bytes = F.find_chunk(GROUPOBJ_CHUNK_OPEN_OBJECT_LIST);
        if (Bytes < sizeof(u32))
            return false;
        IReader List(F.pointer(), Bytes);
        const u32 Count = List.r_u32();
        xr_set<CCustomObject*> Seen;
        ObjectList Members;
        for (u32 Index = 0; Index < Count; ++Index)
        {
            if (!List.elapsed() || !memchr(List.pointer(), 0, List.elapsed()))
                return false;
            shared_str Name;
            List.r_stringZ(Name);
            auto Object = LUI->Scene.FindObjectByName(*Name, OBJCLASS_DUMMY);
            if (!Object || Object->GetOwner() || !Object->CanAttach() || !Seen.insert(Object).second)
            {
                Msg("! Group '%s' has invalid member '%s'", GetName(), Name.size() ? *Name : "");
                return false;
            }
            Members.push_back(Object);
        }
        for (auto Object : Members)
        {
            Object->m_pOwnerObject = this;
            m_ObjectsInGroup.emplace_back().pObject = Object;
        }
    }
    else if (!LUI->Scene.ReadObjectsStream(F, GROUPOBJ_CHUNK_OBJECT_LIST,
        EScene::TAppendObject(this, &CGroupObject::AppendObjectLoadCB), nullptr))
    {
        ClearInternal(m_ObjectsInGroup);
        return false;
    }
    if (m_ObjectsInGroup.empty())
        return false;

    if (F.find_chunk(GROUPOBJ_CHUNK_REFERENCE))
    {
        shared_str rn;
        F.r_stringZ(rn);
        SetRefName(rn.c_str());
    }

    if (version < 0x0012)
    {
        for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
            if (it->pObject)
            {
                it->pObject->m_CO_Flags.set(flObjectInGroup, TRUE);
                it->pObject->m_CO_Flags.set(flObjectInGroupUnique, TRUE);
            }
    }

    // Refresh the group matrix before the next editor command.
    inherited::OnUpdateTransform();
    return true;
}

void CGroupObject::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);

    F.open_chunk(GROUPOBJ_CHUNK_VERSION);
    if (xrGameManager::GetGame() == EGame::SHOC)
    {
        F.w_u16(GROUPOBJ_CURRENT_VERSION_SOC);
        F.close_chunk();

        Flags32 flags;
        flags.zero();
        F.w_chunk(GROUPOBJ_CHUNK_FLAGS, &flags, sizeof(flags));
    }
    else
    {
        F.w_u16(GROUPOBJ_CURRENT_VERSION);
        F.close_chunk();
    }

    {
        ObjectList grp_lst;
        GetObjects(grp_lst);
        ObjectList::iterator it;
        for (it = grp_lst.begin(); it != grp_lst.end(); ++it)
            (*it)->m_CO_Flags.set(CCustomObject::flObjectInGroup, FALSE);

        LUI->Scene.SaveObjectsStream(grp_lst, GROUPOBJ_CHUNK_OBJECT_LIST, F);

        for (it = grp_lst.begin(); it != grp_lst.end(); ++it)
            (*it)->m_CO_Flags.set(CCustomObject::flObjectInGroup, TRUE);
    }

    F.open_chunk(GROUPOBJ_CHUNK_REFERENCE);
    F.w_stringZ(m_ReferenceName_);
    F.close_chunk();
}
//----------------------------------------------------

bool CGroupObject::ExportGame(SExportStreams* data)
{
    return true;
}

void CGroupObject::ReferenceChange(PropValue* sender)
{
    UpdateReference(true);
}
//----------------------------------------------------

bool CGroupObject::SetReference(LPCSTR ref_name)
{
    shared_str old_refs = m_ReferenceName_;
    SetRefName(ref_name);
    bool bres = UpdateReference(old_refs != ref_name);
    if (false == bres)
        SetRefName(old_refs.c_str());

    return bres;
}

bool CGroupObject::UpdateReference(bool bForceReload)
{
    if (!m_ReferenceName_.size())
    {
        Msg("ERROR: '%s' - has empty reference.", GetName());
        return false;
    }

    xr_string fn  = m_ReferenceName_.c_str();
    fn            = EFS.ChangeFileExt(fn, ".group");
    IReader* R    = FS.r_open("$groups$", fn.c_str());
    bool     bres = false;
    if (R)
    {
        ObjectsInGroup ObjectsInGroupBk = m_ObjectsInGroup;

        if (bForceReload)
            ClearInternal(ObjectsInGroupBk);

        m_ObjectsInGroup.clear();

        xr_string  nm       = GetName();
        shared_str old_refs = m_ReferenceName_;
        UpdateTransform(true);
        Fvector old_pos = GetPosition();
        Fvector old_rot = GetRotation();
        Fvector old_sc  = GetScale();

        if (LoadStream(*R))
        {
            SetName(nm.c_str());
            bres = true;
            UpdateTransform(true);
        }
        FS.r_close(R);

        SetRefName(old_refs.c_str());
        NumSetPosition(old_pos);
        NumSetRotation(old_rot);
        NumSetScale(old_sc);
        UpdateTransform(true);

        if (m_ObjectsInGroup.size() == ObjectsInGroupBk.size())
        {
            ObjectsInGroup::iterator it   = m_ObjectsInGroup.begin();
            ObjectsInGroup::iterator itBk = ObjectsInGroupBk.begin();
            for (; it != m_ObjectsInGroup.end(); ++it, ++itBk)
            {
                it->pObject->m_CO_Flags.set(flObjectInGroupUnique, FALSE);

                if (itBk->pObject->m_CO_Flags.test(flObjectInGroupUnique))
                {
                    std::swap(*itBk, *it);
                }
                else
                    it->pObject->SetName(itBk->pObject->GetName());
            }
        }
        else
        {
            if (ObjectsInGroupBk.size())
            {
                Msg("Not all objects synchronised correctly", GetName());
                for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
                    it->pObject->m_CO_Flags.set(flObjectInGroupUnique, FALSE);
            }
            else
            {   // first setup
                for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
                    it->pObject->m_CO_Flags.set(flObjectInGroupUnique, FALSE);
            }
        }

        ClearInternal(ObjectsInGroupBk);

        // append level prefox to spawn elements
        if (LUI->Scene.m_LevelOp.m_LevelPrefix.size())
        {
            string256 prefix;
            strconcat(sizeof(prefix), prefix, LUI->Scene.m_LevelOp.m_LevelPrefix.c_str(), "_");

            ObjectsInGroup::iterator it, end;
            it = m_ObjectsInGroup.begin();
            end = m_ObjectsInGroup.end();
            for (; it != end; it++)
                if ((*it).pObject->FClassID == OBJCLASS_SPAWNPOINT && strncmp((*it).pObject->GetName(), prefix, strlen(prefix)) != 0)
                {
                    string256 prefixed_name, new_name;
                    strconcat(sizeof prefixed_name, prefixed_name, prefix, (*it).pObject->GetName());
                    LUI->Scene.GenObjectName(OBJCLASS_SPAWNPOINT, new_name, prefixed_name);
                    (*it).pObject->FName = new_name;
                }
        }
    }
    else
    {
        Msg("ERROR: Can't open group file: '%s'.", fn.c_str());
    }

    return bres;
}
//----------------------------------------------------

void CGroupObject::FillProp(LPCSTR pref, PropItemVec& items)
{
    inherited::FillProp(pref, items);
    PropValue* V = PHelper().CreateChoose(items, PrepareKey(pref, "Reference"), &m_ReferenceName_, smGroup);
    V->OnChangeEvent.bind(this, &CGroupObject::ReferenceChange);

    ButtonValue* B;
    B = PHelper().CreateButton(items, PrepareKey(pref, "FreezeObjects"), "Unique,Reference", 0);
    B->OnBtnClickEvent.bind(this, &CGroupObject::OnFreezeAllClick);

    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
    {
        string_path pk;
        sprintf(pk, "%s (%s)", PrepareKey(pref, it->pObject->GetName()).c_str(), it->pObject->FParentTools->ClassDesc());
        V = PHelper().CreateFlag32(items, pk, &it->pObject->m_CO_Flags, flObjectInGroupUnique);
        V->OnChangeEvent.bind(this, &CCustomObject::OnChangeIngroupUnique);
    }
}

void CGroupObject::OnFreezeAllClick(ButtonValue* sender, bool& bModif, bool& bSafe)
{
    ButtonValue* V         = dynamic_cast<ButtonValue*>(sender);
    BOOL         bDoUnique = FALSE;
    switch (V->btn_num)
    {
        case 0:
        {
            bDoUnique = TRUE;
        }
        break;
        case 1:
        {
            bDoUnique = FALSE;
        }
        break;
    }
    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
        it->pObject->m_CO_Flags.set(flObjectInGroupUnique, bDoUnique);

    bModif = true;
}

//----------------------------------------------------

void CGroupObject::OnShowHint(SStringVec& dest)
{
    inherited::OnShowHint(dest);
    dest.push_back((xr_string("Reference: ") + m_ReferenceName_.c_str()).c_str());
    dest.push_back("-------");
    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
        dest.push_back(it->pObject->GetName());
}
//----------------------------------------------------

void CGroupObject::OnObjectRemove(const CCustomObject* object)
{
    ObjectsInGroup::iterator it = std::find(m_ObjectsInGroup.begin(), m_ObjectsInGroup.end(), object);
    if (it == m_ObjectsInGroup.end())
        return;

    m_ObjectsInGroup.erase(it);
}
//----------------------------------------------------

void CGroupObject::OnSceneUpdate()
{
    inherited::OnSceneUpdate();

    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
    {
        if (it->pObject == NULL)
        {
            if (xrGameManager::GetGame() == EGame::SHOC)
            {
                R_ASSERT(it->ObjectName.size());
                CCustomObject* CO = LUI->Scene.FindObjectByName(it->ObjectName.c_str(), (CCustomObject*)0);

                R_ASSERT2(!CO->m_CO_Flags.test(flObjectInGroup), it->ObjectName.c_str());
                it->pObject = CO;

                /*
                string256 buf;
                LUI->Scene.GenObjectName(CO->FClassID, buf, CO->GetName());
                if (CO->GetName() != buf)
                {
                    Msg("# OG name changed from[%s] to[%s]", CO->GetName(), buf);
                    CO->FName = buf;
                    it->ObjectName = buf;
                }
                */

                it->pObject->m_CO_Flags.set(flObjectInGroup, TRUE);
                it->pObject->m_CO_Flags.set(flObjectInGroupUnique, TRUE);
                if (it->pObject == NULL)
                    Msg("Group '%s' has invalid reference to object '%s'.", GetName(), it->ObjectName.c_str());
            }
            else
                R_ASSERT(0);
        }
    }
    if (m_ObjectsInGroup.empty())
    {
        Msg("Group '%s' has no objects and will be removed.", GetName());
        DeleteThis();
    }
}

//----------------------------------------------------
bool CGroupObject::CanUngroup(bool bMsg)
{
    bool res = true;
    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
    {
        ESceneToolBase* tool = LUI->Scene.GetTool(it->pObject->FClassID);
        if (!tool->IsEditable())
        {
            if (bMsg)
                Msg("!.Can't detach object '%s'. Target '%s' in readonly mode.", it->pObject->GetName(), tool->ClassDesc());
            res = false;
        }
    }
    return res;
}

void CGroupObject::GroupObjects(ObjectList& lst)
{
    R_ASSERT(lst.size());
    for (ObjectIt it = lst.begin(); it != lst.end(); ++it)
    {
        if ((*it)->m_CO_Flags.test(flObjectInGroup))
        {
            Msg("object[%s] already in group", (*it)->GetName());
            continue;
        }
        LL_AppendObject(*it);
    }
    if (m_ObjectsInGroup.size())
        UpdatePivot(0, false);
}

void CGroupObject::UngroupObjects()
{
    for (ObjectsInGroup::iterator it = m_ObjectsInGroup.begin(); it != m_ObjectsInGroup.end(); ++it)
        it->pObject->OnDetach();

    m_ObjectsInGroup.clear();
}
