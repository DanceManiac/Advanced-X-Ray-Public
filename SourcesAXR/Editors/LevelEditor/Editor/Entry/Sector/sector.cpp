// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Sector/sector.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/StaticObject/SceneObject.h"
#include "../../Entry/Sector/sector.h"
#include "../../Entry/Portal/portal.h"
#include "../../Tools/Sector/ESceneSectorTools.h"
#include "../../Tools/Portal/EScenePortalTools.h"
#include "../../Tools/Sector/ESceneSectorControls.h"
#include "../../Tools/Portal/EScenePortalControls.h"
#include "../../Utils/portalutils.h"
#include "../../../UI/Tools/UISectorTool.h"
#include "../../../UI/Tools/UIPortalTool.h"
#include "../../../../FreeMagic/MgcConvexHull2D.h"
#include "../../../../FreeMagic/MgcAppr3DPlaneFit.h"
#include "../../../../ShaderEditor/SHCompilerTools.h"

#define SECTOR_VERSION        0x0012
#define SECTOR_VERSION_SHOC   0x0011

#define SECTOR_CHUNK_VERSION  0xF010
#define SECTOR_CHUNK_COLOR    0xF020
#define SECTOR_CHUNK_PRIVATE  0xF025
#define SECTOR_CHUNK_ITEMS    0xF030
#define SECTOR_CHUNK_ONE_ITEM 0xF031
#define SECTOR_CHUNK_MAP_IDX  0xF032

CSectorItem::CSectorItem()
{
    object = NULL;
    mesh   = NULL;
}
CSectorItem::CSectorItem(CSceneObject* o, CEditableMesh* m)
{
    object = o;
    mesh   = m;
}
void CSectorItem::GetTransform(Fmatrix& parent)
{
    object->GetFullTransformToWorld(parent);
}
bool CSectorItem::IsItem(const char* O, const char* M)
{
    return (0 == stricmp(O, object->GetName())) && (0 == stricmp(M, mesh->m_Name.c_str()));
}

CSector::CSector(LPVOID data, LPCSTR name): CCustomObject(data, name)
{
    Construct(data);
}

void CSector::Construct(LPVOID data)
{
    FClassID = OBJCLASS_SECTOR;
    sector_color.set(1, 1, 1, 0);
    m_bDefault      = false;
    m_sector_num    = -1;
    m_bHasLoadError = false;
    m_Flags.zero();
    m_map_idx = u8(-1);
}

CSector::~CSector()
{
    OnDestroy();
}

void CSector::OnFrame()
{
    inherited::OnFrame();
    if (m_Flags.is(flNeedUpdateVolume))
        UpdateVolume();
}

bool CSector::FindSectorItem(const char* O, const char* M, SItemIt& it)
{
    for (it = sector_items.begin(); it != sector_items.end(); it++)
        if ((*it).IsItem(O, M))
            return true;
    return false;
}

bool CSector::FindSectorItem(CSceneObject* o, CEditableMesh* m, SItemIt& it)
{
    for (it = sector_items.begin(); it != sector_items.end(); it++)
        if ((*it).IsItem(o, m))
            return true;
    return false;
}

bool CSector::AddMesh(CSceneObject* O, CEditableMesh* M)
{
    VERIFY(O && M);
    SItemIt it;
    if (!(O->IsStatic() || O->IsMUStatic()))
        return false;
    if (!PortalUtils.FindSector(O, M))
        if (!FindSectorItem(O, M, it))
        {
            sector_items.push_back(CSectorItem(O, M));
            m_Flags.set(flNeedUpdateVolume, TRUE);
            return true;
        }
    return false;
}

int CSector::DelMesh(CSceneObject* O, CEditableMesh* M)
{
    VERIFY(O && M);
    int     res = 0;
    SItemIt it;
    if (FindSectorItem(O, M, it))
    {
        sector_items.erase(it);
        m_Flags.set(flNeedUpdateVolume, TRUE);
        res = 1;
    }
    if (res && sector_items.empty() && Unresolved.empty())
    {
        res = 2;
        Msg("& Last mesh deleted.\nSector has no meshes and will be removed.");
        DeleteThis();
    }
    return res;
}

bool CSector::GetBox(Fbox& box)
{
    box.set(m_SectorBox);
    return true;
}

void CSector::Render(int priority, bool strictB2F)
{
    if (priority == 2 && !strictB2F && Selected() && !sector_items.empty())
    {
        DRender->CacheSetXformWorld(Fidentity);
        DU->DrawSelectionBoxB(m_SectorBox);
    }
}

void CSector::DrawMeshes(CEditorRenderDevice& Graphics, bool Transparent)
{
    const auto Tool = static_cast<ESceneSectorTool*>(FParentTools);
    if (!!Tool->m_Flags.is(ESceneSectorTool::flDrawSolid) == Transparent)
        return;
    Fcolor Color = sector_color;
    Color.a = Transparent ? (Selected() ? 0.4f : 0.2f) : 1.f;
    Fcolor Edge = Color;
    if (!Transparent)
    {
        Color.mul_rgb(Selected() ? 0.8f : 0.5f);
        Edge.mul_rgb(Selected() ? 0.5f : 0.2f);
    }
    for (auto& Item : sector_items)
    {
        Fmatrix World;
        Item.GetTransform(World);
        Graphics.SetOverlay(Color);
        Item.mesh->Render(Graphics, World, *Item.object->GetReference());
        if (!Transparent)
        {
            Graphics.SetOverlay(Edge, true);
            Item.mesh->Render(Graphics, World, *Item.object->GetReference());
        }
    }
}

void CSector::Move(Fvector& amount)
{
    // internal use only!!!
    m_SectorCenter.add(amount);
}

bool CSector::FrustumPick(const CFrustum& frustum)
{
    if (!frustum.testSphere_dirty(m_SectorCenter, m_SectorRadius))
        return false;
    for (SItemIt s_it = sector_items.begin(); s_it != sector_items.end(); s_it++)
        if (s_it->mesh->FrustumPick(frustum, s_it->object->_Transform()))
            return true;
    return false;
}

bool CSector::RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf)
{
    bool bPick = false;
    for (SItemIt s_it = sector_items.begin(); s_it != sector_items.end(); s_it++)
        if (s_it->mesh->RayPick(distance, start, direction, s_it->object->_ITransform(), *s_it->object->GetReference(), pinf))
            bPick = true;
    return bPick;
}

void CSector::UpdateVolume()
{
    Fbox    bb;
    Fvector pt;
    m_SectorBox.invalidate();
    for (SItemIt s_it = sector_items.begin(); s_it != sector_items.end(); s_it++)
    {
        bb = s_it->mesh->Box();
        bb.xform(s_it->object->_Transform());
        for (int i = 0; i < 8; i++)
        {
            bb.getpoint(i, pt);
            m_SectorBox.modify(pt);
        }
    }
    m_SectorBox.getsphere(m_SectorCenter, m_SectorRadius);

    UI->RedrawScene();

    m_Flags.set(flNeedUpdateVolume, FALSE);
}

void CSector::OnDestroy()
{
    // remove existence sector portal
    PortalUtils.RemoveSectorPortal(this);
}

void CSector::OnSceneUpdate()
{
    /*
        bool bUpdate=false;
        for(SItemIt it = sector_items.begin();it!=sector_items.end();it++){
            if
       (!(LUI->Scene.ContainsObject(it->object,OBJCLASS_SCENEOBJECT)&&it->object->GetReference()->ContainsMesh(it->mesh))){
                sector_items.erase(it); it--;
                bUpdate=true;
            }
        }
        if (bUpdate) PortalUtils.RemoveSectorPortal(this);
    */
    m_Flags.set(flNeedUpdateVolume, TRUE);
}

EVisible CSector::Intersect(const Fvector& center, float radius)
{
    float   dist = m_SectorCenter.distance_to(center);

    Fvector R;
    m_SectorBox.getradius(R);

    bool bInSphere = ((dist + radius) < m_SectorRadius) && (radius > R.x) && (radius > R.y) && (radius > R.z);
    if (m_SectorBox.contains(center))
    {
        if (bInSphere)
            return fvFully;
        else
            return fvPartialInside;
    }
    else
    {
        if (dist < (radius + m_SectorRadius))
            return fvPartialOutside;
    }
    return fvNone;
}

EVisible CSector::Intersect(const Fbox& box)
{
    if (m_SectorBox.intersect(box))
    {
        Fvector c;
        float   r;
        box.getsphere(c, r);
        return Intersect(c, r);
    }
    else
        return fvNone;
}

void CSector::CaptureInsideVolume()
{
    // test all mesh faces
    // fill object list (test bounding sphere intersection)
    ObjectList lst;
    if (LUI->Scene.SpherePick(m_SectorCenter, m_SectorRadius, OBJCLASS_SCENEOBJECT, lst))
    {
        // test all object meshes
        Fmatrix       matrix;
        CSceneObject* obj = NULL;
        // ignore dynamic objects
        for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
        {
            obj = (CSceneObject*)(*_F);
            if (!(obj->IsStatic() || obj->IsMUStatic()))
                continue;
            auto* M = obj->Meshes();
            R_ASSERT(M);
            for (auto m_def = M->begin(); m_def != M->end(); m_def++)
            {
                obj->GetFullTransformToWorld(matrix);
                Fbox bb;
                bb = m_def->Box();
                bb.xform(matrix);
                EVisible vis = Intersect(bb);
                if ((fvFully == vis) || (fvPartialInside == vis))
                    AddMesh(obj, &*m_def);
            }
        }
        m_Flags.set(flNeedUpdateVolume, TRUE);
        UI->RedrawScene();
        ExecCommand(COMMAND_UPDATE_PROPERTIES);
    }
}

//. Fvector _dir[6]={{0,-1,0},{0,1,0},}

void CSector::DistributeInsideObjects()
{
    /*
        // test all mesh faces
        // fill object list (test bounding sphere intersection)
        ObjectList lst;
        if (LUI->Scene.SpherePick(m_SectorCenter, m_SectorRadius, OBJCLASS_SCENEOBJECT, lst)){
        // test all object meshes
            Fmatrix matrix;
            CSceneObject *obj=NULL;
            // ignore dynamic objects
            for(ObjectIt _F = lst.begin();_F!=lst.end();_F++){
                obj = (CSceneObject*)(*_F);
                if (!(obj->IsStatic()||obj->IsMUStatic())) continue;
                auto* M = obj->Meshes();
                R_ASSERT(M);
                for(auto m_def = M->begin();m_def!=M->end();m_def++){
                    obj->GetFullTransformToWorld(matrix);
                    Fbox bb;
                    bb = m_def->Box();
                    bb.xform		(matrix);
                    EVisible vis=Intersect(bb);
                    if ((fvFully==vis)||(fvPartialInside==vis)){
                        float dist		= m_SectorRadius;
                        Fvector start,dir;
                        bb.getcenter	(start);
                        _f o r ()
                        LUI->Scene.RayPickObject(dist,start,dir,)
                        //.AddMesh(obj,*m_def);
                    }
                }
            }
            m_Flags.set		(flNeedUpdateVolume,TRUE);
            UI->RedrawScene	();
            ExecCommand		(COMMAND_UPDATE_PROPERTIES);
        }
    */
}

void CSector::CaptureAllUnusedMeshes()
{
    U32Vec        fl;
    CSceneObject* obj = NULL;
    ObjectList&   lst = LUI->Scene.ListObj(OBJCLASS_SCENEOBJECT);
    // ignore dynamic objects
    SPBItem*      pb  = UI->ProgressStart(lst.size(), "Capturing unused face...");
    for (ObjectIt _F = lst.begin(); _F != lst.end(); _F++)
    {
        pb->Inc();
        obj = (CSceneObject*)(*_F);
        if (!(obj->IsStatic() || obj->IsMUStatic()))
            continue;
        auto* M = obj->Meshes();
        R_ASSERT(M);
        for (auto m_def = M->begin(); m_def != M->end(); m_def++)
            AddMesh(obj, &*m_def);
    }
    UI->ProgressEnd(pb);
    UI->RedrawScene();
}

bool CSector::SpherePick(const Fvector& center, float radius)
{
    float R        = radius + m_SectorRadius;
    float dist_sqr = center.distance_to_sqr(m_SectorCenter);
    if (dist_sqr < R * R)
        return true;
    return false;
}

bool CSector::IsEmpty()
{
    int count = 0;
    for (SItemIt it = sector_items.begin(); it != sector_items.end(); it++)
        count += it->mesh->Faces().size();
    return !count;
}

void CSector::GetCounts(int* objects, int* meshes, int* faces)
{
    if (faces)
    {
        *faces = 0;
        for (SItemIt it = sector_items.begin(); it != sector_items.end(); it++)
            *faces += it->mesh->Faces().size();
    }
    if (meshes)
        *meshes = sector_items.size();
    if (objects)
    {
        xr_set<CSceneObject*> objs;
        for (SItemIt it = sector_items.begin(); it != sector_items.end(); it++)
            objs.insert(it->object);
        *objects = objs.size();
    }
}

void CSector::LoadSectorDef(IReader* F)
{
    string256   o_name = "";
    string256   m_name = "";

    CSectorItem sitem;

    // sector item
    R_ASSERT(F->find_chunk(SECTOR_CHUNK_ONE_ITEM));
    F->r_stringZ(o_name, sizeof(o_name));
    sitem.object = (CSceneObject*)LUI->Scene.FindObjectByName(o_name, OBJCLASS_SCENEOBJECT);
    if (sitem.object == NULL)
    {
        Msg("! Sector Item contains object '%s' - can't load.\nObject not found.", o_name);
        m_bHasLoadError = true;
        return;
    }

    if (!(sitem.object->IsStatic() || sitem.object->IsMUStatic()))
    {
        Msg("! Sector Item contains object '%s' - can't load.\nObject is dynamic.", o_name);
        m_bHasLoadError = true;
        return;
    }

    F->r_stringZ(m_name, sizeof(m_name));
    sitem.mesh = sitem.object->GetReference()->FindMeshByName(m_name);
    if (sitem.mesh == 0)
    {
        Msg("! Sector Item contains object '%s' mesh '%s' - can't load.\nMesh not found.", o_name, m_name);
        m_bHasLoadError = true;
        return;
    }

    sector_items.push_back(sitem);
}

void CSector::LoadSectorDefLTX(CInifile& ini, LPCSTR sect_name, u32 item_idx)
{
    LPCSTR      o_name = NULL;
    LPCSTR      m_name = NULL;

    CSectorItem sitem;
    string512   buff;

    sprintf(buff, "item_object_name_%.4d", item_idx);
    o_name = ini.r_string(sect_name, buff);

    // sector item
    o_name = ini.r_string(sect_name, buff);
    if (!o_name)
        Msg("! Sector Item contains not nnamed object - can't load");

    sitem.object = (CSceneObject*)LUI->Scene.FindObjectByName(o_name, OBJCLASS_SCENEOBJECT);
    if (sitem.object == NULL)
    {
        Msg("! Sector Item contains object '%s' - can't load.\nObject not found.", o_name);
        m_bHasLoadError = true;
        return;
    }

    if (!(sitem.object->IsStatic() || sitem.object->IsMUStatic()))
    {
        Msg("! Sector Item contains object '%s' - can't load.\nObject is dynamic.", o_name);
        m_bHasLoadError = true;
        return;
    }

    sprintf(buff, "item_mesh_name_%.4d", item_idx);
    m_name     = ini.r_string(sect_name, buff);

    sitem.mesh = sitem.object->GetReference()->FindMeshByName(m_name);
    if (sitem.mesh == 0)
    {
        Msg("! Sector Item contains object '%s' mesh '%s' - can't load.\nMesh not found.", o_name, m_name);
        m_bHasLoadError = true;
        return;
    }

    sector_items.push_back(sitem);
}

bool CSector::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");
    if (version < 0x0011)
    {
        Msg("& CSector: Unsupported version.");
        return false;
    }

    CCustomObject::LoadLTX(ini, sect_name);

    sector_color.set(ini.r_color(sect_name, "sector_color"));

    m_bDefault  = ini.r_bool(sect_name, "default");

    u32 obj_cnt = ini.r_u32(sect_name, "items_count");
    for (u32 i = 0; i < obj_cnt; ++i)
    {
        LoadSectorDefLTX(ini, sect_name, i);
    }

    if (version >= 0x0012)
        m_map_idx = ini.r_u8(sect_name, "change_map_to_idx");

    if (sector_items.empty())
        return false;

    m_Flags.set(flNeedUpdateVolume, TRUE);
    return true;
}

void CSector::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    CCustomObject::SaveLTX(ini, sect_name);

    ini.w_u32(sect_name, "version", SECTOR_VERSION);

    ini.w_color(sect_name, "sector_color", sector_color.get());

    ini.w_bool(sect_name, "default", m_bDefault);

    int count = 0;
    ini.w_u32(sect_name, "items_count", sector_items.size());
    string512 buff;
    for (SItemIt it = sector_items.begin(); it != sector_items.end(); ++it)
    {
        sprintf(buff, "item_object_name_%.4d", count);
        ini.w_string(sect_name, buff, it->object->GetName());
        sprintf(buff, "item_mesh_name_%.4d", count);
        ini.w_string(sect_name, buff, it->mesh->m_Name.c_str());
        ++count;
    }
    if (xrGameManager::GetGame() != EGame::SHOC)
        ini.w_u8(sect_name, "change_map_to_idx", m_map_idx);
}

bool CSector::LoadStream(IReader& F)
{
    u16  version = 0;

    char buf[1024];
    if (!F.r_chunk(SECTOR_CHUNK_VERSION, &version))
        return false;
    if (version < 0x0011)
    {
        Msg("! CSector: Unsupported version.");
        return false;
    }

    CCustomObject::LoadStream(F);

    if (!F.r_chunk(SECTOR_CHUNK_COLOR, &sector_color))
        return false;

    if (!F.find_chunk(SECTOR_CHUNK_PRIVATE))
        return false;
    m_bDefault   = F.r_u8();

    // Objects
    IReader* OBJ = F.open_chunk(SECTOR_CHUNK_ITEMS);
    if (OBJ)
    {
        IReader* O = OBJ->open_chunk(0);
        for (int count = 1; O; count++)
        {
            LoadSectorDef(O);
            O->close();
            O = OBJ->open_chunk(count);
        }
        OBJ->close();
    }

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        if (F.find_chunk(SECTOR_CHUNK_MAP_IDX))
            m_map_idx = F.r_u8();
    }

    if (sector_items.empty())
        return false;

    m_Flags.set(flNeedUpdateVolume, TRUE);
    return true;
}

void CSector::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);

    F.open_chunk(SECTOR_CHUNK_VERSION);
    if (xrGameManager::GetGame() == EGame::SHOC)
        F.w_u16(SECTOR_VERSION_SHOC);
    else
        F.w_u16(SECTOR_VERSION);
    F.close_chunk();

    F.w_chunk(SECTOR_CHUNK_COLOR, &sector_color, sizeof(Fcolor));

    F.open_chunk(SECTOR_CHUNK_PRIVATE);
    F.w_u8(m_bDefault);
    F.close_chunk();

    F.open_chunk(SECTOR_CHUNK_ITEMS);
    int count = 0;
    for (SItemIt it = sector_items.begin(); it != sector_items.end(); it++)
    {
        F.open_chunk(count);
        count++;
        F.open_chunk(SECTOR_CHUNK_ONE_ITEM);
        F.w_stringZ(it->object->GetName());
        F.w_stringZ(it->mesh->m_Name);
        F.close_chunk();
        F.close_chunk();
    }
    F.close_chunk();

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        F.open_chunk(SECTOR_CHUNK_MAP_IDX);
        F.w_u8(m_map_idx);
        F.close_chunk();
    }
}

xr_token level_sub_map[] = {{"default", u8(-1)}, {"#0", 0}, {"#1", 1}, {"#2", 2}, {"#3", 3}, {NULL, 4}};

void     CSector::FillProp(LPCSTR pref, PropItemVec& items)
{
    inherited::FillProp(pref, items);
    PHelper().CreateFColor(items, PrepareKey(pref, "Color"), &sector_color);
    int faces, objects, meshes;
    GetCounts(&objects, &meshes, &faces);
    PHelper().CreateCaption(items, PrepareKey(pref, GetName(), "Contents\\Objects"), std::to_string(objects).c_str());
    PHelper().CreateCaption(items, PrepareKey(pref, GetName(), "Contents\\Meshes"), std::to_string(meshes).c_str());
    PHelper().CreateCaption(items, PrepareKey(pref, GetName(), "Contents\\Faces"), std::to_string(faces).c_str());
    PHelper().CreateToken8(items, PrepareKey(pref, GetName(), "Change LevelMap to"), &m_map_idx, level_sub_map);
}

bool CSector::GetSummaryInfo(SSceneSummary* inf)
{
    inherited::GetSummaryInfo(inf);
    inf->sector_cnt++;
    return true;
}

const int SectorMinFaceCount = 4;

bool      CSector::Validate(bool bMsg)
{
    bool bRes      = true;

    // verify face count
    int  faceCount = 0;
    GetCounts(0, 0, &faceCount);

    if (faceCount <= SectorMinFaceCount)
    {
        if (bMsg)
            Msg("! ERROR: Sector: '%s' - face count < %u!", GetName(), SectorMinFaceCount);
        bRes = false;
    }

    bool bRenderableFound = false;
    CSHCompilerTools Library(1);
    string_path Path;
    if (!FS.exist(Path, "$sdk_library$", "shaders_xrlc.xr") || !Library.Load(Path))
        return false;
    for (const auto& Item : sector_items)
        for (const auto& Surface : Item.object->Surfaces())
        {
            const auto& Faces = Item.mesh->SurfaceFaces();
            if (!Surface.Name.size() || !Surface.ShaderXRLC.size() || !Faces.count(*Surface.Name))
                continue;
            for (const auto& Shader : Library.Items())
                if (Shader.flags.bRendering && !stricmp(Shader.Name, *Surface.ShaderXRLC))
                    bRenderableFound = true;
        }

    if (!bRenderableFound)
    {
        if (bMsg)
            Msg("! ERROR: Sector: '%s' - can't find any renderable face!", GetName());
        bRes = false;
    }
    return bRes;
}

void CSector::Bind(const CSectorData& Data, int Part)
{
    save_id = Part;
    FName = Data.Name;
    FPosition = Data.Position;
    FRotation = Data.Rotation;
    FScale = Data.Scale;
    sector_color = Data.sector_color;
    m_bDefault = Data.m_bDefault;
    m_map_idx = Data.m_map_idx;
    sector_items.clear();
    Unresolved.clear();
    for (const auto& Item : Data.sector_items)
    {
        auto Object = static_cast<CSceneObject*>(LUI->Scene.FindObjectByName(*Item.Object, OBJCLASS_SCENEOBJECT));
        auto Ref = Object ? Object->GetReference() : nullptr;
        auto Mesh = Ref ? Ref->FindMeshByName(*Item.Mesh) : nullptr;
        if (Mesh)
            sector_items.emplace_back(Object, Mesh);
        else
            Unresolved.push_back(Item);
    }
    m_bHasLoadError = !Unresolved.empty();
    if (!sector_items.empty())
        UpdateVolume();
}

void CSector::Capture(CSectorData& Data) const
{
    Data.Name = FName;
    Data.Position = FPosition;
    Data.Rotation = FRotation;
    Data.Scale = FScale;
    Data.Version = xrGameManager::GetGame() == EGame::SHOC ? SECTOR_VERSION_SHOC : SECTOR_VERSION;
    Data.sector_color = sector_color;
    Data.m_bDefault = m_bDefault;
    Data.m_map_idx = m_map_idx;
    Data.sector_items = Unresolved;
    for (const auto& Item : sector_items)
    {
        auto& Target = Data.sector_items.emplace_back();
        Target.Object = Item.object->GetName();
        Target.Mesh = Item.mesh->m_Name;
    }
}
