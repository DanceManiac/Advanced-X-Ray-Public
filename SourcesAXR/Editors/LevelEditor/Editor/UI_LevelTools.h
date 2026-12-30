#pragma once
#include "../../../xrCore/xrCore.h"
#include <mutex>

// HybridXRay e9e52c53, unified Level Editor compiler commands.
class UIPropertiesForm;
#include "Utils/SoundManager_LE.h"
class CAIMapPart;
class CSDKSpawnBuild;
class CLevelToolResources
{
protected:
    UIPropertiesForm* m_Props;
    UIPropertiesForm* m_WorldProps;
private:
    PROCESS_INFORMATION m_CompilerProcess = {};
    HANDLE CompilerOutput = nullptr;
    HANDLE OutputThread = nullptr;
    std::mutex OutputLock;
    xr_deque<xr_string> PendingLines;
    DWORD LastBuildResult = ERROR_NOT_READY;
    std::unique_ptr<CSDKSpawnBuild> SpawnBuild;
    xr_deque<xr_string> Lines;
    static unsigned __stdcall ReadCompilerOutput(void* Context);
    void QueueLine(xr_string& Line);
    bool StartCompiler(LPCSTR File, LPCSTR Arguments);

public:
    enum Task { CompileLevel, DetailLighting, BuildAI, DraftAI, VerifyAI, BuildSpawn };
    CLevelToolResources();
    IC UIPropertiesForm* GetProperties() const
    {
        return m_Props;
    }
    IC UIPropertiesForm* GetWorldProperties() const
    {
        return m_WorldProps;
    }
    ~CLevelToolResources();
    CLevelToolResources(const CLevelToolResources&) = delete;
    CLevelToolResources& operator=(const CLevelToolResources&) = delete;
    bool Run(Task Operation, LPCSTR Level, LPCSTR Output = nullptr);
    bool BuildNavigation(Task Operation, LPCSTR Level, const CAIMapPart& Map);
    bool GenerateFont(LPCSTR Font, LPCSTR Output, int Height, bool Legacy);
    bool IsCompilerRunning() const { return SpawnBuild || m_CompilerProcess.hProcess != nullptr; }
    DWORD BuildResult() const { return LastBuildResult; }
    const auto& LogLines() const { return Lines; }
    void PollCompiler();
    void Terminated();
};

#include "../../xrECore/Editor/UI_ToolsCustom.h"
#include "../../xrECore/Editor/EditorRenderDevice.h"
#include "Tools/ESceneClassList.h"

class EScene;
struct SRayPickInfo;
class UIToolCustom;
class ESceneToolBase;
class TfrmObjectList;
#define estDefault 0

class CLevelTool : public CToolCustom, public CLevelToolResources
{
    typedef CToolCustom inherited;
    EScene& Scene;
    u32 WeatherFrame = u32(-1);

    PROCESS_INFORMATION m_GameProcess = {};
    enum class PlayRequest { None, Editor, PC };
    PlayRequest PendingPlay = PlayRequest::None;
    void FinishPlayBuild();
    UIToolCustom*       m_ToolForm;
    int                 sub_target;
    ObjClassID          target;
    Flags32             m_Flags;

    enum
    {
        flChangeAction     = (1 << 0),
        flChangeTarget     = (1 << 1),
        flUpdateProperties = (1 << 2),
        flUpdateObjectList = (1 << 3)
        //  flSimulating		= (1<<4)
    };

    int               iNeedAction;
    ObjClassID        iNeedTarget;
    int               iNeedSubTarget;

    ESceneToolBase*   pCurTool;

    TfrmObjectList*   pObjectListForm;

    void              SetTargetAction();

    void              RealSetAction(ETAction act);
    void              RealSetTarget(ObjClassID tgt, int sub_tgt, bool bForced);   //=false);

    void              OnPropsModified();
    void              RestoreSceneObjects();
    bool              InitializeLayers(bool Binary);
    friend class ESceneGroupTool;
    void              RestoreSectors();
    void              CommitSceneObjects();
    bool              PickSceneObject(float& Range, const Fvector& Start, const Fvector& Direction, SRayPickInfo* Info);
    void              OnPropsClose();

    void              RealUpdateProperties();
    void              RealUpdateObjectList();

public:
    CLevelSoundManager SoundManager;
    float     fFogness;
    u32       dwFogColor;
    xr_string m_LastSelectionName;

public:
    explicit CLevelTool(EScene& Level);
    virtual ~CLevelTool();

    IC UIToolCustom* GetToolForm() const
    {
        return m_ToolForm;
    }
    IC ObjClassID GetTarget()
    {
        return target;
    }
    IC int GetSubTarget()
    {
        return sub_target;
    }
    virtual void SetAction(ETAction act);
    void         SetTarget(ObjClassID tgt, int sub_tgt);

    virtual void SetFog(u32 fog_color, float fogness)
    {
        dwFogColor = fog_color;
        fFogness   = fogness;
    }
    virtual void GetCurrentFog(u32& fog_color, float& s_fog, float& e_fog);

    virtual void Render();
    void RenderRespawn(const class CEditableObject& Model, const Fmatrix& Transform);
    bool RenderGameScene();
    virtual void RenderEnvironment();
    void RenderWeatherRain();
    void StopWeatherRain();
    virtual void OnFrame();

    virtual bool OnCreate();
    virtual void OnDestroy();

    virtual bool IfModified();
    virtual bool IsModified();
    void Modified() override;
    LPCSTR GetInfo() override;
    void ZoomObject(BOOL bSelOnly) override;
    bool Load(LPCSTR Name) override;
    bool Save(LPCSTR Name, bool Internal = false) override;
    bool SaveDocument(LPCSTR Name, bool Internal, bool Binary);
    void Reload() override;
    void OnDeviceCreate() override;
    void OnDeviceDestroy() override;
    void Clear() override;
    virtual void OnShowHint(SStringVec& SS);

    virtual bool MouseStart(TShiftState Shift);
    virtual bool MouseEnd(TShiftState Shift);
    virtual void MouseMove(TShiftState Shift);
    virtual bool HiddenMode();
    virtual bool KeyDown(WORD Key, TShiftState Shift);
    virtual bool KeyUp(WORD Key, TShiftState Shift);
    virtual bool KeyPress(WORD Key, TShiftState Shift);

    virtual bool Pick(TShiftState Shift);
    virtual bool RayPick(const Fvector& start, const Fvector& dir, float& dist, Fvector* pt, Fvector* n);

    virtual void ShowProperties(LPCSTR focused_item);
    virtual void UpdateProperties(BOOL bForced)
    {
        m_Flags.set(flUpdateProperties | flUpdateObjectList, TRUE);
        if (bForced)
            OnFrame();
    }
    virtual void RefreshProperties();
    virtual bool UpdateCamera();

private:
    virtual void Simulate();
    virtual void UseSimulatePositions();

public:
    // specified functions
    void         Reset();

    void         ResetSubTarget();

    void         OnObjectsUpdate();

    ObjClassID   CurrentClassID();

    void         ShowObjectList();
    virtual bool GetSelectionPosition(Fmatrix& result);

    // commands
    CCommandVar  CommandChangeTarget(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandShowObjectList(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandEnableTarget(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandShowTarget(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandReadonlyTarget(CCommandVar p1, CCommandVar p2);
    CCommandVar  CommandMultiRenameObjects(CCommandVar p1, CCommandVar p2);

public:
    bool BuildPlaySpawn(bool InEditor);
    void RunGame(const char* Params = "");
    bool ChoosingHighlightTexture = false;
    bool ShowingSummary = false;
    void RunXrLC();
    void RunFontGenerator(int Height, bool Legacy);
    void RunXrDO();
    void RunXrAI_Spawn(bool current_level, LPCSTR Output = "all");
    void RunXrAI_AIMap(bool draw);
    void RunXrAI_Verify();
    bool IsGameRunning();
};
extern CLevelTool* LTools;
extern TShiftState ssRBOnly;
