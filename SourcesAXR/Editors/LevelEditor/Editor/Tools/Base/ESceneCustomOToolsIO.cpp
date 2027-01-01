// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Base
#include "ESceneCustomOTools.h"
#include "../../UI_LevelMain.h"
#include "../../Entry/CustomObject.h"
#include "../../../Scene/Scene.h"
#include "../../Builder/Builder.h"

// chunks

static const u32 CHUNK_VERSION      = 0x0001;
static const u32 CHUNK_OBJECT_COUNT = 0x0002;
static const u32 CHUNK_FLAGS        = 0x0004;

bool             ESceneCustomOTool::OnLoadSelectionAppendObject(CCustomObject* obj)
{
    string256 buf;
    LUI->Scene.GenObjectName(obj->FClassID, buf, obj->GetName());
    obj->SetName(buf);
    LUI->Scene.AppendObject(obj, false);
    obj->Select(true);
    return true;
}

bool ESceneCustomOTool::OnLoadAppendObject(CCustomObject* O)
{
    LUI->Scene.AppendObject(O, false);
    return true;
}

bool ESceneCustomOTool::LoadSelection(IReader& F)
{
    int count = 0;
    F.r_chunk(CHUNK_OBJECT_COUNT, &count);

    string256 Text;
    xr_sprintf(Text, "Loading %s(stream)...", ClassDesc());
    SPBItem* pb = UI->ProgressStart(count, Text);
    bool Loaded = LUI->Scene.ReadObjectsStream(F, CHUNK_OBJECTS, EScene::TAppendObject(this, &ESceneCustomOTool::OnLoadSelectionAppendObject), pb);
    UI->ProgressEnd(pb);

    return Loaded;
}

void ESceneCustomOTool::SaveSelection(IWriter& F)
{
    F.open_chunk(CHUNK_OBJECTS);
    int count = 0;
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it)->Selected() && !(*it)->IsDeleted())
        {
            F.open_chunk(count++);
            LUI->Scene.SaveObjectStream(*it, F);
            F.close_chunk();
        }
    }
    F.close_chunk();

    F.w_chunk(CHUNK_OBJECT_COUNT, &count, sizeof(count));
}

bool ESceneCustomOTool::LoadLTX(CInifile& ini)
{
    if (!inherited::LoadLTX(ini) || !ini.line_exist("main", "objects_count"))
        return false;
    bool Loaded = true;

    u32       count = ini.r_u32("main", "objects_count");

    string256 Text;
    xr_sprintf(Text, "Loading %s(ltx)...", ClassDesc());
    SPBItem* pb = UI->ProgressStart(count, Text);

    u32       i     = 0;
    string128 buff;

    for (i = 0; i < count; ++i)
    {
        CCustomObject* obj = NULL;
        xr_sprintf(buff, "object_%d", i);
        if (LUI->Scene.ReadObjectLTX(ini, buff, obj))
        {
            if (!OnLoadAppendObject(obj))
                xr_delete(obj);
        }
        else
            Loaded = false;
        pb->Inc();
    }
    UI->ProgressEnd(pb);

    return Loaded;
}

bool ESceneCustomOTool::LoadStream(IReader& F)
{
    if (!inherited::LoadStream(F))
        return false;

    int count = 0;
    F.r_chunk(CHUNK_OBJECT_COUNT, &count);

    string256 Text;
    xr_sprintf(Text, "Loading %s...", ClassDesc());
    SPBItem* pb = UI->ProgressStart(count, Text);
    bool Loaded = LUI->Scene.ReadObjectsStream(F, CHUNK_OBJECTS, EScene::TAppendObject(this, &ESceneCustomOTool::OnLoadAppendObject), pb);
    UI->ProgressEnd(pb);

    return Loaded;
}

void ESceneCustomOTool::SaveLTX(CInifile& ini, int id)
{
    inherited::SaveLTX(ini, id);

    u32 count = 0;
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        CCustomObject* O = (*it);
        if (O->save_id != id)
            continue;

        if (O->IsDeleted() || O->m_CO_Flags.test(CCustomObject::flObjectInGroup))
            continue;

        string128 buff;
        xr_sprintf(buff, "object_%d", count);
        LUI->Scene.SaveObjectLTX(*it, buff, ini);
        count++;
    }

    ini.w_u32("main", "objects_count", count);
}

void ESceneCustomOTool::SaveStream(IWriter& F)
{
    inherited::SaveStream(F);
    F.open_chunk(CHUNK_OBJECTS);
    int objectsCount = 0;

    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); ++it)
    {
        if ((*it)->IsDeleted() || (*it)->m_CO_Flags.test(CCustomObject::flObjectInGroup))
            continue;

        F.open_chunk(objectsCount++);
        LUI->Scene.SaveObjectStream(*it, F);
        F.close_chunk();
    }

    F.close_chunk();
    F.w_chunk(CHUNK_OBJECT_COUNT, &objectsCount, sizeof(objectsCount));
}

bool ESceneCustomOTool::Export(LPCSTR path)
{
    return true;
}

bool ESceneCustomOTool::ExportGame(SExportStreams* F)
{
    bool bres = true;
    for (ObjectIt it = m_Objects.begin(); it != m_Objects.end(); it++)
        if (!(*it)->ExportGame(F))
            bres = false;
    return bres;
}

bool ESceneCustomOTool::ExportStatic(SceneBuilder* B, bool b_selected_only)
{
    return B->ParseStaticObjects(m_Objects, NULL, b_selected_only);
}

BOOL GetStaticCformData(ObjectList& lst, mesh_build_data& data, bool b_selected_only);
bool ESceneCustomOTool::GetStaticCformData(mesh_build_data& data,
    bool                                                    b_selected_only)   // b_vertex* verts, int& vert_cnt, int& vert_it,b_face* faces, int& face_cnt, int& face_it,
{
    return ::GetStaticCformData(m_Objects, data, b_selected_only);
}
