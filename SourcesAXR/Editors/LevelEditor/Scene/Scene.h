#pragma once
#include "../../xrECore/SDKProject.h"
#include "../../xrECore/Editor/EditMesh.h"
#include "ESceneCustomOTool.h"
#include "SpawnPoint.h"
#include "Sector.h"
#include "GroupObject.h"
#include "SceneResources.h"
#include "WallmarkPart.h"
#include "DetailPart.h"
#include "../Editor/Tools/AIMap/AIMapPart.h"
#include "WayPoint.h"
#include "LevelOptions.h"
#include "CFromBuilder.h"
#include <memory>
class CLevelGraphEditor;
class CGameGraphEditor;
#include "../Editor/Tools/ESceneClassList.h"
#include "../../../xrCDB/xrCDB.h"
struct SPBItem;
struct SExportStreams;
class ButtonValue;
class ESceneToolBase;
class ESceneCustomOTool;
#include "../../xrECore/Editor/LibraryHistory.h"

class CEditableObject;
class CEditorRenderDevice;
struct SRayPickInfo;
class SPickQuery;
class xrGameMaterialLibraryInterface;

struct CSceneObjectData
{
    shared_str Name, Reference, Source, Section;
    Fvector Position, Rotation, Scale;
    CEditableObject* Model = nullptr;
    u32 Template = u32(-1);
    u32 CommonFlags = 0;
    enum { flUseSurface = 1 << 0 };
    u32 Flags = 0;
    xr_vector<CSurface> Overrides;
    bool LoadSurfaces(CInifile& Ini, LPCSTR SectionName);
    bool LoadSurfaces(IReader& Body);
    static bool ReadReference(IReader& Body, u16& Version, string1024& Name);
    bool ResolveSurfaces();
    void SaveSurfaces(CInifile& Ini, LPCSTR SectionName) const;
    bool ReadSurfaceList(IReader& Stream);
    void WriteSurfaceList(IWriter& Stream) const;
    Fmatrix Transform() const;
    bool LoadLTX(CInifile& Ini, LPCSTR Id);
    bool LoadStream(IReader& Body);
};

// Map-level fields from HybridXRay LevelEditor/Editor/Scene/SceneIO.cpp.
// Kept with the pending scene until all layers and models have loaded.
struct SLevelDocument
{
    u64 Guid[2] = {};
    xr_string Owner;
    u64 Created = 0;
    bool LegacyTime = false;
    bool HasCamera = false;
    Fvector HPB = {}, Position = {};
    xr_vector<xr_string> SnapObjects;
    bool Read(CInifile& Ini);
    bool Read(IReader& File);
    void SaveLTX(CInifile& Ini, st_LevelOptions& Options) const;
    void Save(IWriter& File, st_LevelOptions& Options) const;
    void SaveGuid(CInifile& Ini) const;
};

// The object library owns each mesh once. Scene entries only own placement.
class EScene
{
    friend class SDKProject;
    friend class CSceneObject;
    friend class CLevelTool;
#ifdef SDK_CHECK_WORKSPACES
    friend class EditorSession;
#endif
    fastdelegate::FastDelegate0<> RestoreSceneObjects;
    fastdelegate::FastDelegate0<> CommitSceneObjects;
    fastdelegate::FastDelegate4<float&, const Fvector&, const Fvector&, SRayPickInfo*, bool> PickSceneObject;
    xr_map<ObjClassID, ESceneToolBase*> m_SceneTools;
    ObjectList m_ESO_SnapObjects;
    enum
    {
        flUpdateSnapList = 1 << 2,
        flIsBuildedCForm = 1 << 3,
        flIsBuildedAIMap = 1 << 4,
        flIsBuildedGameGraph = 1 << 5
    };
    Flags32 m_RTFlags = {};
    int m_Locked = 0;
    xrGameMaterialLibraryInterface& Materials;
    xr_map<xr_string, CEditableObject*> Objects;
    xr_vector<CSceneObjectData> Instances;
    CLibraryHistory History;
    st_LevelOptions SavedOptions;
    struct PlacementSource
    {
        CSceneObjectData Object;
        CInifile::Items Fields;
    };
    xr_vector<PlacementSource> Templates;
    xr_map<xr_string, xr_vector<u8>> SavedParts;
    bool PlacementsChanged = false;
    bool ResolveModel(CSceneObjectData& Item);
    bool ReloadModel(CEditableObject* Object, LPCSTR Filename);
    void Snapshot(CMemoryWriter& Data, LPCSTR Source) const;
    void MarkPartSaved(LPCSTR Source);
    void UpdateDirty();
    void GenObjectName(CSceneObjectData& Item);
    bool CanRemove(const CSceneObjectData& Item) const;

    bool ReadLayer(LPCSTR Path);
    bool ResolveModels();
    void Modified();
    void SwapDocument(EScene& Next);
    void MarkLoaded();
    void Install(EScene& Next);

public:
    CBinaryScenePart Wallmarks, Details;
    ESceneLevelParts<CSectorData> Sectors;
    ESceneLevelParts<CPortalData> Portals;
    bool ValidatePortals() const;
    bool FindDuplicateName();
    bool Validate(bool bNeedOkMsg, bool bTestPortal, bool bTestHOM, bool bTestGlow, bool bTestShaderCompatible, bool bFullTest);
    bool ExportGame(SExportStreams* F);
    bool SplitSector(size_t Sector, size_t Mesh, LPCSTR Name);
    bool MoveMesh(size_t Sector, size_t Mesh, size_t Target);
    bool AddPortal(size_t Front, size_t Back, LPCSTR Name, const xr_vector<Fvector>& Vertices);
    bool StepSectors(bool Forward);
    ESceneLevelParts<CEditShapeData> Shapes;
    ESceneLevelParts<EParticlesObjectData> Effects;
    ESceneLevelParts<ESoundSourceData> Sources;
    ESceneLevelParts<ESoundEnvironmentData> Zones;
    ESceneLevelParts<CGroupObjectData> Groups;
    ESceneLevelParts<EFogVolumeData> Fog;
    CAIMapPart AIMap;
    ESceneLevelParts<CLightData> Lights;
    ESceneLevelParts<CGlowData> Glows;
    ESceneLevelParts<CSpawnPointData> Spawns;
    ESceneLevelParts<CWayObjectData> Routes;
    template<typename T, typename Predicate>
    bool Uses(const ESceneLevelParts<T>& Layer, Predicate Test) const
    {
        return Layer.Any(Test) || Groups.Any([&](const CGroupObjectData& Group)
        {
            for (const auto& Member : Group.Members)
                if (const auto Object = std::get_if<T>(&Member); Object && Test(*Object))
                    return true;
            return false;
        });
    }

    explicit EScene(xrGameMaterialLibraryInterface& Owner) : Materials(Owner) {}
    xrGameMaterialLibraryInterface& GetMaterials() const { return Materials; }
    EScene(const EScene&) = delete;
    EScene& operator=(const EScene&) = delete;
    ~EScene();

    auto FirstTool() { return m_SceneTools.begin(); }
    auto LastTool() { return m_SceneTools.end(); }
    ESceneToolBase* GetTool(ObjClassID Class) const
    {
        auto It = m_SceneTools.find(Class);
        return It != m_SceneTools.end() ? It->second : nullptr;
    }
    SLevelDocument Document;
    xr_string FileName;
    st_LevelOptions m_LevelOp;
    void OnBuildControlClick(ButtonValue* V, bool& Modified, bool& Safe);
    void OnNameChange(PropValue* Sender);
    void FillProp(LPCSTR Prefix, PropItemVec& Items, ObjClassID Class);
    void FillPropObjects(LPCSTR Prefix, PropItemVec& Items, ObjClassID Class);
    void RegisterSceneTools(ESceneToolBase* mt);
    void CreateSceneTools();
    typedef fastdelegate::FastDelegate1<CCustomObject*, bool> TAppendObject;
    void SaveObjectLTX(CCustomObject* O, LPCSTR sect_name, CInifile& ini);
    void SaveObjectStream(CCustomObject* O, IWriter& F);
    void SaveObjectsLTX(ObjectList& lst, LPCSTR sect_name_parent, LPCSTR sect_name_prefix, CInifile& ini);
    void SaveObjectsStream(ObjectList& lst, u32 chunk_id, IWriter& F);
    bool ReadObjectStream(IReader& F, CCustomObject*& O);
    bool ReadObjectLTX(CInifile& ini, LPCSTR sect_name, CCustomObject*& O);
    bool ReadObjectsLTX(CInifile& ini, LPCSTR sect_name_parent, LPCSTR sect_name_prefix, TAppendObject on_append, SPBItem* pb);
    bool ReadObjectsStream(IReader& F, u32 chunk_id, TAppendObject on_append, SPBItem* pb);
    CFromBuilder m_cfrom_builder;
    bool BuildCForm();
    void ExportObj(bool SelectedOnly);
    bool IfModified();
    std::shared_ptr<CLevelGraphEditor> m_level_graph;
    std::shared_ptr<CGameGraphEditor> m_game_graph;
    bool BuildAIMap();
    bool BuildGameGraph();
    bool ExportPlayLevel();
    bool BuildForPCPlay(bool InEditor = false);
    void Play();
    void DestroySceneTools();
    void OnObjectsUpdate();
    bool ReloadObject(LPCSTR Filename);
    void CleanLibrary();
    CEditableObject* LibraryModel(LPCSTR Name);
    void ClearSummaryInfo();
    void CollectSummaryInfo();
    void ShowSummaryInfo();
    bool ExportSummaryInfo(LPCSTR Filename);
    void HighlightTexture(LPCSTR Name, bool Ratio, u32 Width, u32 Height, bool Append);
    void EvictObjects();
    bool ReloadObjects();
    void OnFrame(float dT);
    ObjectList* GetSnapList(bool bIgnoreUse);
    bool FindObjectInSnapList(CCustomObject* O);
    bool locked() const { return m_Locked != 0; }
    void lock() { ++m_Locked; }
    void unlock() { VERIFY(m_Locked > 0); --m_Locked; }
    template<class Operation>
    bool VisitHistoryLayers(Operation Apply)
    {
        return Apply(Shapes) && Apply(Glows) && Apply(Sources) && Apply(Zones) && Apply(Effects) &&
            Apply(Fog) && Apply(Routes) && Apply(Lights) && Apply(Sectors) && Apply(Portals) && Apply(Groups) && Apply(Spawns) && Apply(Wallmarks) && Apply(Details) && Apply(AIMap);
    }
    void WriteLayerHistory(IWriter& Data);
    bool ReadLayerHistory(IReader& Data);
    void UndoSave();
    void GenObjectName(ObjClassID Class, char* Buffer, LPCSTR Prefix = nullptr);
    CCustomObject* FindObjectByName(LPCSTR Name, ObjClassID Class);
    CCustomObject* FindObjectByName(LPCSTR Name, CCustomObject* Pass);
    void OnShowHint(SStringVec& Lines);
    ESceneCustomOTool* GetOTool(ObjClassID Class);
    ObjectList& ListObj(ObjClassID Class);
    bool GetBox(Fbox& Box, ObjClassID Class);
    bool GetBox(Fbox& Box, ObjectList& List);
    int RayQuery(SPickQuery& PQ, const Fvector& start, const Fvector& dir, float dist, u32 flags, ObjectList* snap_list);
    int BoxQuery(SPickQuery& PQ, const Fbox& bb, u32 flags, ObjectList* snap_list);
    int RayQuery(SPickQuery& PQ, const Fvector& start, const Fvector& dir, float dist, u32 flags, CDB::MODEL* model);
    int BoxQuery(SPickQuery& PQ, const Fbox& bb, u32 flags, CDB::MODEL* model);
    int FrustumPick(const CFrustum& frustum, ObjClassID classfilter, ObjectList& ol);
    int SpherePick(const Fvector& center, float radius, ObjClassID classfilter, ObjectList& ol);
    CCustomObject* RayPickObject(float nearest_dist, const Fvector& start, const Fvector& direction, ObjClassID classfilter, SRayPickInfo* pinf, ObjectList* from_list);
    int GetQueryObjects(ObjectList& lst, ObjClassID classfilter, int iSel, int iVis, int iLock);
    bool ContainsObject(CCustomObject* object, ObjClassID classfilter);
    int ObjCount();
    void AppendObject(CCustomObject* object, bool bUndo = true);
    bool RemoveObject(CCustomObject* object, bool bUndo, bool bDeleting);
    bool AddToSnapList(CCustomObject* O, bool bUpdateScene = true);
    bool DelFromSnapList(CCustomObject* O, bool bUpdateScene = true);
    int AddSelToSnapList();
    int DelSelFromSnapList();
    int SetSnapList();
    void ClearSnapList(bool bCurrentOnly);
    void SelectSnapList();
    void UpdateSnapList();
    void UpdateSnapListReal();
    int RaySelect(int flag, ObjClassID classfilter);
    void SelectObjects(bool flag, ObjClassID classfilter);
    int FrustumSelect(int flag, ObjClassID classfilter);
    void InvertSelection(ObjClassID classfilter);
    void RemoveSelection(ObjClassID classfilter);
    int MultiRenameObjects();
    bool SaveSelection(ObjClassID ClassFilter, IWriter& File);
    bool SaveSelection(ObjClassID ClassFilter, LPCSTR Name);
    bool LoadSelection(IReader& File);
    bool LoadSelection(LPCSTR Name);
    bool OnLoadSelectionAppendObject(CCustomObject* Object);
    bool DuplicateSelection(ObjClassID ClassFilter);
    bool CopySelection(ObjClassID ClassFilter);
    bool PasteSelection();
    bool CutSelection(ObjClassID ClassFilter);
    int SelectionCount(bool testflag, ObjClassID classfilter);
    void ShowObjects(bool flag, ObjClassID classfilter, bool bAllowSelectionFlag = false, bool bSelFlag = true);
    void SynchronizeObjects();
    void ZoomExtents(ObjClassID cls, BOOL bSel);
    bool Render(CEditorRenderDevice& Renderer) const;
    bool RayPick(float& Distance, const Fvector& Start, const Fvector& Direction, SRayPickInfo* Info) const;
    bool AppendPlacement(CInifile& Ini, LPCSTR Section, LPCSTR Source, LPCSTR Name);
    bool Load(LPCSTR Map, SDKSourceReport& Report);
    bool LoadObjectLayer(LPCSTR Path);
    bool AppendObject(LPCSTR Source, LPCSTR Reference, const Fvector& Position);
    bool DuplicateObject(size_t Index);
    bool RemoveObject(size_t Index);
    const auto& ObjectParts() const { return SavedParts; }
    bool SaveObjectLayer(LPCSTR Source, LPCSTR Output);
    const auto& Placements() const { return Instances; }
    size_t ModelCount() const { return Objects.size(); }
    bool SetTransform(size_t Index, const Fvector& Position, const Fvector& Rotation, const Fvector& Scale, bool Commit = true);
    void CommitTransform();
    bool SetSurfaceTexture(size_t Index, size_t Surface, LPCSTR Texture);
    bool IsModified() const
    {
        return !(SavedOptions == m_LevelOp) || Wallmarks.IsModified() || Details.IsModified() || Groups.IsModified() || Fog.IsModified() || Shapes.IsModified() || Effects.IsModified() || Sources.IsModified() || Zones.IsModified() ||
            (SavedParts.empty() ? History.Dirty() : History.Pending || PlacementsChanged) || AIMap.IsModified() || Lights.IsModified() || Glows.IsModified() ||
            Spawns.IsModified() || Routes.IsModified() || Sectors.IsModified() || Portals.IsModified();
    }
    bool StepHistory(bool Forward);
};
