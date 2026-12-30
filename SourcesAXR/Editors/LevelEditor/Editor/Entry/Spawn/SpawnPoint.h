// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Spawn/SpawnPoint.h
#pragma once

#define SPAWNPOINT_VERSION 0x0017

// refs
#include "../CustomObject.h"
#include "../../Utils/xrSEFactoryManager.h"
#include "../../../Scene/SpawnPoint.h"
#include "../../../../xrECore/Editor/PhysicsShellHolderEditorBase.h"
#include "../../../../../Include/xrRender/RenderVisual.h"
#include "../../../../../xrCore/net_utils.h"
class CObjectAnimator;

class CLE_Visual: private pureDrawUI
{
    virtual void OnDrawUI();

public:
    xrSEFactoryManager*    source;
    IRenderVisual* visual;
    void           OnChangeVisual();
    void           StopAllAnimations();
    void           PlayAnimation();
    void           PlayAnimationFirstFrame();
    void           PlayAnimationLastFrame();
    void           PauseAnimation();

public:
    CLE_Visual(xrSEFactoryManager* src);
    virtual ~CLE_Visual();
};
class CSpawnPoint: public CCustomObject, public CPhysicsShellHolderEditorBase
{
    typedef CCustomObject inherited;

    friend class SceneBuilder;

public:
    class CLE_Motion
    {
    public:
        xrSEFactoryManager*      source;
        CObjectAnimator* animator;
        void             OnChangeMotion();
        void             PlayMotion();

    public:
        CLE_Motion(xrSEFactoryManager* src);
        virtual ~CLE_Motion();
    };
    struct SSpawnData
    {
        CLASS_ID               m_ClassID;
        shared_str             m_Profile;
        xrSEFactoryManager     m_Data;
        shared_str             Section, VisualName, StartAnimation, MotionName;
        bool                   VisualChanged = false;
        bool                   AnimationChanged = false;
        void                   RefreshModels();
        void                   OnChangeVisual(PropValue*);
        void                   OnChangeMotion(PropValue*);
        xrSDKALifeProperties   Life{};
        Flags32                LifeFlags{};
        struct ClassProperty
        {
            SSpawnData* Owner;
            xrSDKClassField Field;
            shared_str Key, Text, Filter;
            xr_vector<shared_str> Options;
            u32 Integer;
            float Decimal;
            BOOL Boolean;
            void Changed(PropValue*);
        };
        xr_list<ClassProperty> ClassProperties;
        void FillClassProperties(LPCSTR Prefix, PropItemVec& Items);
        xrSDKRestrictor        Restrictor{};
        BOOL                   CheckSeparator{}, Silent{};
        shared_str             NextLevel, NextPoint;
        void                   OnChangeRestrictor(PropValue*);
        void                   OnChangeLevelChange(PropValue*);
        shared_str             CustomData;
        void                   OnChangeCustomData(PropValue*);
        u8                     Locations[4]{};
        shared_str             ConnectionLevel, ConnectionPoint;
        void                   OnChangeALife(PropValue*);
        void                   OnChangeGraphPoint(PropValue*);
        CLE_Visual*            m_Visual;
        Flags8                 m_flags;
        xr_vector<CLE_Visual*> m_VisualHelpers;

        CLE_Motion*            m_Motion;
        CSpawnPoint*           m_owner;
        enum
        {
            eSDTypeRespawn = (1 << 0),
        };
        SSpawnData(CSpawnPoint* o)
        {
            m_ClassID = 0;
            m_Visual  = 0;
            m_Motion  = 0;
            m_owner   = o;
            m_flags.zero();
        }
        ~SSpawnData()
        {
            Destroy();
        }
        bool Create(LPCSTR entity_ref, NET_Packet* Packet = nullptr);
        void Destroy();
        bool Valid() const
        {
            return bool(m_Data);
        }

        bool             LoadStream(IReader&);
        void             SaveStream(IWriter&);
        bool             LoadLTX(CInifile& ini, LPCSTR sect_name);
        void             SaveLTX(CInifile& ini, LPCSTR sect_name);

        bool             ExportGame(SExportStreams* F, CSpawnPoint* owner);
        void             ExportSpawn(xr_vector<NET_Packet>& Ps, CSpawnPoint* owner);
        bool             PreExportSpawn(CSpawnPoint* owner);

        void             FillProp(LPCSTR pref, PropItemVec& values);

        void             Render(bool bSelected, const Fmatrix& parent, int priority, bool strictB2F);
        void             OnFrame();
        void             OnAnimControlClick(ButtonValue* value, bool& bModif, bool& bSafe);

        virtual void     get_bone_xform(LPCSTR name, Fmatrix& xform);

    };

    SSpawnData     m_SpawnData;
    CCustomObject* m_AttachedObject;

    EPointType     m_Type;
    shared_str     m_rpProfile;
    union
    {
        struct
        {
            u8              m_RP_TeamID;
            u8              m_RP_Type;
            GameTypeChooser m_GameType;
        };
        struct
        {
            float   m_EM_Radius;
            float   m_EM_Power;
            float   m_EM_ViewDist;
            u32     m_EM_FogColor;
            float   m_EM_FogDensity;
            u32     m_EM_AmbientColor;
            u32     m_EM_SkyColor;
            u32     m_EM_HemiColor;
            Flags16 m_EM_Flags;
        };
    };

    shared_str SectionToEditor(shared_str);
    shared_str EditorToSection(shared_str);
    void       OnProfileChange(PropValue* prop);
    void       OnRPointTypeChange(PropValue* prop);

    void       OnEnvModFlagChange(PropValue* prop);
    void       OnFillChooseItems(ChooseValue*);
    void       OnFillRespawnItemProfile(ChooseValue*);
    bool       OnAppendObject(CCustomObject* object);

protected:
    virtual void SetPosition(const Fvector& pos);
    virtual void SetRotation(const Fvector& rot);
    virtual void SetScale(const Fvector& scale);

protected:
    virtual void Move(Fvector& amount);

public:
    void Bind(const CSpawnPointData& Data, int Part);
    void Capture(CSpawnPointData& Data);
    CSpawnPoint(LPVOID data, LPCSTR name);
    void Construct(LPVOID data);
    virtual ~CSpawnPoint();
    virtual bool CanAttach()
    {
        return true;
    }

    bool           RefCompare(LPCSTR ref);
    virtual LPCSTR RefName();

    bool           CreateSpawnData(LPCSTR entity_ref);
    virtual void   Render(int priority, bool strictB2F);

    virtual bool   RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf = NULL);
    virtual bool   FrustumPick(const CFrustum& frustum);
    virtual bool   GetBox(Fbox& box);

    virtual void   OnFrame();

    virtual void   Select(int flag);

    virtual bool   LoadStream(IReader&);
    virtual bool   LoadLTX(CInifile& ini, LPCSTR sect_name);
    virtual void   SaveStream(IWriter&);
    virtual void   SaveLTX(CInifile& ini, LPCSTR sect_name);

    virtual bool   ExportGame(SExportStreams* data);

    virtual void   FillProp(LPCSTR pref, PropItemVec& values);

    bool           AttachObject(CCustomObject* obj);
    void           DetachObject();

    virtual bool   OnChooseQuery(LPCSTR specific);
    virtual void   OnSceneRemove();
    void           UseSimulatePose();
    virtual void   ExportSpawn(xr_vector<NET_Packet>& Ps);
    virtual void   PreExportSpawn();
    bool           IsGraphPoint() const;
    IRenderVisual* GameVisual(const Fmatrix*& Transform) const;

public:

    virtual IKinematics* _BCL ObjectKinematics()
    {
        if (!m_SpawnData.m_Visual || !m_SpawnData.m_Visual->visual)
            return 0;
        return m_SpawnData.m_Visual->visual->dcast_PKinematics();
    }

private:
    virtual void OnUpdateTransform();

private:
    void RenderSimBox();
    std::unique_ptr<CSpawnPointData> Unresolved;
};
