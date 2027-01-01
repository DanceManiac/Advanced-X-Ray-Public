// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/SceneIO.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/Tools/Base/ESceneCustomOTools.h"
#include "../Editor/Entry/CustomObject.h"
#include "Scene.h"

#define CHUNK_OBJECT_CLASS 0x7703

void EScene::SaveObjectLTX(CCustomObject* O, LPCSTR sect_name, CInifile& ini)
{
    ini.w_u32(sect_name, "clsid", O->FClassID);
    O->SaveLTX(ini, sect_name);
}

void EScene::SaveObjectStream(CCustomObject* O, IWriter& F)
{
    F.open_chunk(CHUNK_OBJECT_CLASS);
    F.w_u32(O->FClassID);
    F.close_chunk();
    F.open_chunk(CHUNK_OBJECT_BODY);
    O->SaveStream(F);
    F.close_chunk();
}

void EScene::SaveObjectsLTX(ObjectList& lst, LPCSTR sect_name_parent, LPCSTR sect_name_prefix, CInifile& ini)
{
    u32       i = 0;
    string256 buff;
    for (ObjectIt _F = lst.begin(); _F != lst.end(); ++_F, ++i)
    {
        xr_sprintf(buff, "%s_%s_%d", sect_name_parent, sect_name_prefix, i);
        SaveObjectLTX(*_F, buff, ini);
    }
    xr_sprintf(buff, "%s_count", sect_name_prefix);
    ini.w_u32(sect_name_parent, buff, lst.size());
}

void EScene::SaveObjectsStream(ObjectList& lst, u32 chunk_id, IWriter& F)
{
    F.open_chunk(chunk_id);
    int count = 0;
    for (ObjectIt _F = lst.begin(); _F != lst.end(); ++_F)
    {
        F.open_chunk(count);
        ++count;
        SaveObjectStream(*_F, F);
        F.close_chunk();
    }
    F.close_chunk();
}

bool EScene::ReadObjectStream(IReader& F, CCustomObject*& O)
{
    ObjClassID clsid = OBJCLASS_DUMMY;
    O = nullptr;
    if (F.find_chunk(CHUNK_OBJECT_CLASS) != sizeof(u32))
        return false;
    clsid      = ObjClassID(F.r_u32());
    auto Tool = GetOTool(clsid);
    if (!Tool || !(O = Tool->CreateObject(nullptr, nullptr)))
        return false;

    IReader* S = F.open_chunk(CHUNK_OBJECT_BODY);
    if (!S)
    {
        xr_delete(O);
        return false;
    }
    bool bRes = O->LoadStream(*S);
    S->close();

    if (!bRes)
        xr_delete(O);

    return bRes;
}

bool EScene::ReadObjectLTX(CInifile& ini, LPCSTR sect_name, CCustomObject*& O)
{
    ObjClassID clsid = OBJCLASS_DUMMY;
    O = nullptr;
    if (!ini.line_exist(sect_name, "clsid"))
        return false;
    clsid            = ObjClassID(ini.r_u32(sect_name, "clsid"));
    auto Tool = GetOTool(clsid);
    if (!Tool || !(O = Tool->CreateObject(nullptr, nullptr)))
        return false;

    bool bRes        = O->LoadLTX(ini, sect_name);

    if (!bRes)
        xr_delete(O);

    return bRes;
}

bool EScene::ReadObjectsLTX(CInifile& ini, LPCSTR sect_name_parent, LPCSTR sect_name_prefix, TAppendObject on_append, SPBItem* pb)
{
    string128 buff;
    R_ASSERT(on_append);
    xr_sprintf(buff, "%s_count", sect_name_prefix);
    u32  count = ini.r_u32(sect_name_parent, buff);
    bool bRes  = true;

    for (u32 i = 0; i < count; ++i)
    {
        xr_sprintf(buff, "%s_%s_%d", sect_name_parent, sect_name_prefix, i);
        CCustomObject* obj = NULL;

        if (ReadObjectLTX(ini, buff, obj))
        {
            LPCSTR         obj_name = obj->GetName();
            CCustomObject* existing = FindObjectByName(obj_name, obj->FClassID);
            if (existing)
            {

                string256 buf;
                GenObjectName(obj->FClassID, buf, obj->GetName());
                obj->SetName(buf);
            }
            if (obj && !on_append(obj))
                xr_delete(obj);
        }

        else
            bRes = false;

        if (pb)
            pb->Inc();
    }
    return bRes;
}

bool EScene::ReadObjectsStream(IReader& F, u32 chunk_id, TAppendObject on_append, SPBItem* pb)
{
    R_ASSERT(on_append);
    bool     bRes = true;
    IReader* OBJ  = F.open_chunk(chunk_id);
    if (OBJ)
    {
        IReader* O = OBJ->open_chunk(0);
        for (int count = 1; O; ++count)
        {
            CCustomObject* obj = NULL;
            if (ReadObjectStream(*O, obj))
            {
                LPCSTR         obj_name = obj->GetName();
                CCustomObject* existing = FindObjectByName(obj_name, obj->FClassID);
                if (existing)
                {

                    string256 buf;
                    GenObjectName(obj->FClassID, buf, obj->GetName());
                    obj->SetName(buf);

                }
                if (obj && !on_append(obj))
                    xr_delete(obj);
            }
            else
                bRes = false;

            O->close();
            O = OBJ->open_chunk(count);

            if (pb)
                pb->Inc();
        }
        OBJ->close();
    }
    return bRes;
}
