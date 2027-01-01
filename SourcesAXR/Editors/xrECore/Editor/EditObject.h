#pragma once
#include "EditMesh.h"
#include "LibraryHistory.h"

class xrGameMaterialLibraryInterface;
class CActorTools;

DEFINE_VECTOR(CSMotion*, SMotionVec, SMotionIt);

struct SBonePart
{
    shared_str alias;
    RStringVec bones;
};
DEFINE_VECTOR(SBonePart, BPVec, BPIt);

// Shared Actor and Level Editor document. Pass unrelated chunks through unchanged.
class CEditableObject
{
    friend class CActorTools;
    friend class CEditableMesh;
    friend class CExportSkeleton;
    friend class CExportObjectOGF;
    BoneVec m_Bones;
    BPVec m_BoneParts;
    SMotionVec m_SMotions;
    CSMotion* m_ActiveSMotion = nullptr;
    xr_string m_ClassScript;
    shared_str m_Name;
    bool ReadActorData(IReader& Body);
    void WriteActorData(IWriter& Stream);
    bool OldParts = false;
    bool ShortFlags = false;
    xr_vector<CEditableMesh> m_Meshes;
    xr_vector<CSurface> m_Surfaces;
    xr_vector<u8> Extra;
    Flags32 m_objectFlags = {};
    int m_ObjectVersion = 0;
    u64 GeometryRevision = 1;
    u32 SurfaceVersion = 0;
    bool LegacyXRLC = false;
    bool ReadBody(IReader& Body);
    void WriteBody(IWriter& Stream);
    bool ReadSurfaces(IReader& Body);
    void WriteSurfaces(IWriter& Stream);
    xrGameMaterialLibraryInterface& Materials;
    CLibraryHistory History;

    bool PrepareBones();
    bool ReadBones(IReader& Stream);
    void WriteBones(IWriter& Stream);

public:
    explicit CEditableObject(xrGameMaterialLibraryInterface& Owner) : Materials(Owner) {}
    ~CEditableObject();
    CEditableObject(const CEditableObject&) = delete;
    CEditableObject& operator=(const CEditableObject&) = delete;
    enum
    {
        eoDynamic       = (1 << 0),
        eoProgressive   = (1 << 1),
        eoUsingLOD      = (1 << 2),
        eoHOM           = (1 << 3),
        eoMultipleUsage = (1 << 4),
        eoSoundOccluder = (1 << 5),
        eoHQExport      = (1 << 6),
        eoHQExportPlus  = (1 << 7),
        eoOptimizeSurf  = (1 << 8),
        eoStripify      = (1 << 9),
        eoNormals       = (1 << 10),
        eoSoCSmooth     = (1 << 11),
        eoCoPSmooth     = (1 << 12),
        eoSoCInfluence  = (1 << 13),
        eoSoCRefs       = (1 << 14)
    };
    Fvector a_vPosition = {}, a_vRotate = {};
    float a_vScale = 1.f;
    BOOL a_vAdjustMass = FALSE;
    shared_str m_LODs;
    SAnimParams m_SMParam;
    RStringVec m_SMotionRefs;

    LPCSTR GetName() const { return m_Name.size() ? *m_Name : ""; }
    xr_string& GetClassScript() { return m_ClassScript; }
    int SurfaceCount() const { return int(m_Surfaces.size()); }
    bool IsSkeleton() const { return !m_Bones.empty(); }
    IC BPIt FirstBonePart()
    {
        return m_BoneParts.begin();
    }
    IC BPIt LastBonePart()
    {
        return m_BoneParts.end();
    }
    IC BPVec& BoneParts()
    {
        return m_BoneParts;
    }
    IC int BonePartCount()
    {
        return m_BoneParts.size();
    }


    IC BoneIt FirstBone()
    {
        return m_Bones.begin();
    }
    IC BoneIt LastBone()
    {
        return m_Bones.end();
    }
    IC BoneVec& Bones()
    {
        return m_Bones;
    }
    IC int BoneCount() const
    {
        return m_Bones.size();
    }
    shared_str BoneNameByID(int id);
    int        GetRootBoneID();
    int        PartIDByName(LPCSTR name);
    IC CBone*  GetBone(u32 idx)
    {
        VERIFY(idx < m_Bones.size());
        return m_Bones[idx];
    }
    IC const CBone* GetBone(u32 idx) const
    {
        VERIFY(idx < m_Bones.size());
        return m_Bones[idx];
    }
    void         GetBoneWorldTransform(u32 bone_idx, float t, CSMotion* motion, Fmatrix& matrix);
    IC SMotionIt FirstSMotion()
    {
        return m_SMotions.begin();
    }
    IC SMotionIt LastSMotion()
    {
        return m_SMotions.end();
    }
    SMotionVec& SMotions()
    {
        return m_SMotions;
    }
    IC int SMotionCount()
    {
        return m_SMotions.size();
    }
    IC bool IsAnimated()
    {
        return SMotionCount() || m_SMotionRefs.size();
    }
    IC void SkeletonPlay()
    {
        m_SMParam.Play();
    }
    IC void SkeletonStop()
    {
        m_SMParam.Stop();
    }
    IC void SkeletonPause(bool val)
    {
        m_SMParam.Pause(val);
    }
    CSMotion* GetActiveSMotion() { return m_ActiveSMotion; }
    void SetActiveSMotion(CSMotion* mot);
    bool CheckBoneCompliance(CSMotion* M);
    void OptimizeSMotions();
    CSMotion* ResetSAnimation(bool bGotoBindPose = true);
    void GotoBindPose();
    bool RemoveSMotion(LPCSTR name);
    bool RenameSMotion(LPCSTR old_name, LPCSTR new_name);
    bool AppendSMotion(LPCSTR fname, SMotionVec* inserted = nullptr);
    void ClearSMotions();
    bool SaveSMotions(LPCSTR fname);
    int FindBoneByNameIdx(LPCSTR name);
    BoneIt FindBoneByNameIt(LPCSTR name);
    CBone* FindBoneByName(LPCSTR name);
    u16 GetBoneIndexByWMap(LPCSTR wm_name) const;
    CSMotion* FindSMotionByName(LPCSTR name, const CSMotion* Ignore = nullptr);
    void GenerateSMotionName(char* buffer, LPCSTR start_name, const CSMotion* M);
    int Version() const { return m_ObjectVersion; }
    u64 GetGeometryRevision() const { return GeometryRevision; }
    bool HasFlag(u32 Mask) const { return m_objectFlags.is(Mask); }
    bool IsDynamic() const { return m_objectFlags.is(eoDynamic); }
    bool IsStatic() const { return !m_objectFlags.is_any(eoSoundOccluder | eoDynamic | eoHOM | eoMultipleUsage); }
    bool IsMUStatic() const { return !m_objectFlags.is_any(eoSoundOccluder | eoDynamic | eoHOM) && m_objectFlags.is(eoMultipleUsage); }
    Fbox GetBox() const;
    int GetFaceCount() const;
    int GetSurfFaceCount(LPCSTR Name) const;
    int GetVertexCount() const;
    bool FrustumPick(const CFrustum& Frustum, const Fmatrix& Parent) const;
    const BoneVec& Bones() const { return m_Bones; }
    CEditableMesh* FindMeshByName(LPCSTR Name)
    {
        for (auto& Mesh : m_Meshes)
            if (Name && !stricmp(Name, *Mesh.m_Name))
                return &Mesh;
        return nullptr;
    }
    auto& Meshes() { return m_Meshes; }
    const auto& Meshes() const { return m_Meshes; }
    const auto& Surfaces() const { return m_Surfaces; }
    void GetFaceWorld(const Fmatrix& Parent, const CEditableMesh* Mesh, int Index, Fvector* Vertices) const;
    bool Render(CEditorRenderDevice& Renderer, const Fmatrix& Transform, const xr_vector<CSurface>* Surfaces = nullptr, bool Animate = false) const;
    bool RayPick(float& Distance, const Fvector& Start, const Fvector& Direction,
        const Fmatrix& Inverse, SRayPickInfo* Info);
    bool TranslateMesh(size_t Index, const Fvector& Delta);
    bool SetTexture(size_t Index, LPCSTR Name);
    bool Load(LPCSTR Filename);
    bool Save(LPCSTR Filename);
    void ResetBones();
    CBone* PickBone(const Fvector& S, const Fvector& D, const Fmatrix& Parent);
    void SelectBones(bool Selected);
    void SelectBone(CBone* Bone, bool Selected);
    int GetSelectedBones(BoneVec& Selection);
    void ClampByLimits(bool SelectedOnly);
    void OnBindTransformChange();
    void AddBone(CBone* Parent);
    bool DeleteBone(CBone* Bone);
    BPIt BonePart(CBone* Bone);
    void RenameBone(CBone* Bone, LPCSTR Name);
    bool LoadBoneData(IReader& F);
    void SaveBoneData(IWriter& F);
    bool GenerateBoneShape(bool SelectedOnly);
    bool VerifyBoneParts();
    void CalculateAnimation(CSMotion* motion);
    void CalculateBindPose();
    float GetBonesBottom();
    bool AnimateRootObject(CSMotion* motion);
    void GetAnchorForRootObjectAnimation(Fmatrix& anchor);
    void CalculateRootObjectAnimation(const Fmatrix& anchor);
    bool PrepareSVKeys(IWriter& F);
    bool PrepareSVDefs(IWriter& F);
    bool PrepareOMF(IWriter& F);
    bool ExportOMF(LPCSTR Filename);
    void PrepareOGFDesc(struct ogf_desc& Desc) const;
    bool PrepareSVGeometry(IWriter& F, u8 Influence);
    bool PrepareOGF(IWriter& F, u8 Influence, bool GenerateTB, CEditableMesh* Mesh);
    bool PrepareSkeletonOGF(IWriter& F, u8 Influence);
    bool PrepareRigidOGF(IWriter& F, bool GenerateTB, CEditableMesh* Mesh, const xr_vector<CSurface>* Overrides = nullptr, bool LevelVertices = false);
    bool ExportOGF(LPCSTR Filename, u8 Influence);
    bool ExportOBJ(LPCSTR Filename);
    bool ExportLWO(LPCSTR Filename);
    bool Evaluate(CSMotion& Motion, float Time);
    void Modified();
    bool StepHistory(bool Forward);
    bool IsModified() const { return History.Dirty(); }
};
