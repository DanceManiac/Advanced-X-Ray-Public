// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/Spawn/SpawnPoint.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../../Scene/SceneSummaryInfo.h"
#include "../../../../../xrEngine/device.h"
#include "../../../../../Include/xrRender/DebugRender.h"
#include "../../../../../Include/xrRender/DrawUtils.h"
#include "../../Entry/Spawn/SpawnPoint.h"
#include "../../Tools/Spawn/ESceneSpawnTools.h"
#include "../../Tools/Spawn/ESceneSpawnControls.h"
#include "../../../UI/Tools/UISpawnTool.h"
#include "../../Entry/Shape/EShape.h"
#include "../../../../../Layers/xrAPI/xrGameManager.h"
#include "../../../../../Include/xrRender/UIShader.h"
#include "../../../../../Include/xrRender/RenderFactory.h"
#include "../../../../xrECore/Editor/EditObject.h"
#include "../Glow/glow.h"
#include "../../Utils/iniStreamImpl.h"
#include "../../../../../xrServerEntities/clsid_game.h"
#include "../../../../../Include/xrRender/UIRender.h"
#include "../../../../../Include/xrRender/Kinematics.h"
#include "../../../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../../../Include/xrRender/animation_blend.h"
#include "../../../../../xrEngine/Render.h"
#include "../../../../../xrEngine/ObjectAnimator.h"
#include "../../../../../xrEngine/MeshPaths.h"
#include "../../../../xrECore/Editor/pick_defs.h"
#include "../../../../xrETools/Intersect.h"

// HybridXRay xrEngine/LevelGameDef.cpp. SoC uses index 2 for the team base.
xr_token rpoint_type[] = {{"Actor Spawn", rptActorSpawn}, {"Artefact Spawn", rptArtefactSpawn}, {"Item Spawn", rptItemSpawn}, {0, 0}};
static xr_token rpoint_type_soc[] = {{"Actor Spawn", rptActorSpawn}, {"Artefact Spawn", rptArtefactSpawn}, {"TeamBase Particle", rptItemSpawn}, {0, 0}};

#define SPAWNPOINT_CHUNK_VERSION      0xE411
#define SPAWNPOINT_CHUNK_POSITION     0xE412
#define SPAWNPOINT_CHUNK_RPOINT       0xE413
#define SPAWNPOINT_CHUNK_DIRECTION    0xE414
#define SPAWNPOINT_CHUNK_SQUADID      0xE415
#define SPAWNPOINT_CHUNK_GROUPID      0xE416
#define SPAWNPOINT_CHUNK_TYPE         0xE417

#define SPAWNPOINT_CHUNK_ENTITYREF    0xE419
#define SPAWNPOINT_CHUNK_SPAWNDATA    0xE420

#define SPAWNPOINT_CHUNK_ATTACHED_OBJ 0xE421

#define SPAWNPOINT_CHUNK_ENVMOD       0xE422
#define SPAWNPOINT_CHUNK_ENVMOD2      0xE423
#define SPAWNPOINT_CHUNK_ENVMOD3      0xE424
#define SPAWNPOINT_CHUNK_FLAGS        0xE425

const float RPOINT_SIZE         = 0.5f;
const float ENVMOD_SIZE         = 0.25f;
const int   MAX_TEAM            = 32;

const u32   RP_COLORS[MAX_TEAM] =
{
    0xff0000, 0x00ff00, 0x0000ff, 0xffff00, 0x00ffff, 0xff00ff, 0xCD5C5C, 0xF08080,
    0xDC143C, 0xB22222, 0x8B0000, 0xFFC0CB, 0xFF69B4, 0xC71585, 0xFF7F50, 0xFF8C00,
    0xFFD700, 0xFFFFE0, 0xFFE4B5, 0xF0E68C, 0xBDB76B, 0xE6E6FA, 0xDDA0DD, 0xEE82EE,
    0xFF00FF, 0xBA55D3, 0x9400D3, 0x4B0082, 0xB8860B, 0x800000, 0x808080, 0x000000
};

//------------------------------------------------------------------------------
// CLE_Visual
//------------------------------------------------------------------------------
CLE_Visual::CLE_Visual(xrSEFactoryManager* src)
{
    source = src;
    visual = 0;
}

CLE_Visual::~CLE_Visual()
{
    ::Render->model_Delete(visual, TRUE);
}

void CLE_Visual::OnDrawUI()
{
    bool       ok;
    shared_str name;
    if (UIChooseForm::GetResult(ok, name))
    {
        if (ok)
        {
            if (source->SetVisual(name.size() ? *name : "", source->Animation()))
                OnChangeVisual();
        }
        UI->seqDrawUI.Remove(this);
    }
    UIChooseForm::Update();
}

void CLE_Visual::OnChangeVisual()
{
    ::Render->model_Delete(visual, TRUE);
    LPCSTR Name = source->Visual();
    if (Name && *Name)
    {
        string_path Path;
        if (FindLevelMesh(Path, Name, strext(Name) ? "" : ".ogf"))
            visual = ::Render->model_Create(Name);
        if (visual)
            PlayAnimationFirstFrame();
        else
            Msg("! SDK: cannot preview model '%s'", Name);
    }
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CLE_Visual::PlayAnimation()
{
    // play motion if skeleton
    StopAllAnimations();

    IKinematicsAnimated* KA = visual ? visual->dcast_PKinematicsAnimated() : nullptr;
    IKinematics*         K  = visual ? visual->dcast_PKinematics() : nullptr;
    if (KA)
    {
        MotionID M = KA->ID_Cycle_Safe((source->Animation() ? source->Animation() : ""));
        if (M.valid())
            KA->PlayCycle(M);
    }
    if (K)
        K->CalculateBones();
}

void CLE_Visual::StopAllAnimations()
{
    // play motion if skeleton
    IKinematicsAnimated* KA = visual ? visual->dcast_PKinematicsAnimated() : nullptr;
    if (KA)
    {
        for (u16 i = 0; i < MAX_PARTS; ++i)
            KA->LL_CloseCycle(i, u8(-1));
    }
}

void CLE_Visual::PlayAnimationFirstFrame()
{
    // play motion if skeleton

    StopAllAnimations();

    IKinematicsAnimated* KA = visual ? visual->dcast_PKinematicsAnimated() : nullptr;
    IKinematics*         K  = visual ? visual->dcast_PKinematics() : nullptr;
    if (KA)
    {
        MotionID M = KA->ID_Cycle_Safe((source->Animation() ? source->Animation() : ""));
        if (M.valid())
        {
            KA->PlayCycle(M);
            PauseAnimation();
        }
        else
            Msg("! visual [%s] has no animation [%s]", source->Visual(), (source->Animation() ? source->Animation() : ""));
    }
    if (K)
        K->CalculateBones();
}
struct SetBlendLastFrameCB: public IterateBlendsCallback
{
    virtual void operator()(CBlend& B)
    {
        B.timeCurrent = _max(0.f, B.timeTotal - SAMPLE_SPF);
        B.blendAmount = 1.0f;
        B.playing     = false;
    }
} g_Set_blend_last_frame_CB;

void CLE_Visual::PlayAnimationLastFrame()
{
    // play motion if skeleton

    StopAllAnimations();

    IKinematicsAnimated* KA = visual ? visual->dcast_PKinematicsAnimated() : nullptr;
    IKinematics*         K  = visual ? visual->dcast_PKinematics() : nullptr;
    if (KA)
    {
        MotionID M = KA->ID_Cycle_Safe((source->Animation() ? source->Animation() : ""));
        if (M.valid())
        {
            KA->PlayCycle(M);
            KA->LL_IterateBlends(g_Set_blend_last_frame_CB);
        }
    }
    if (K)
        K->CalculateBones();
}

struct TogglelendCB: public IterateBlendsCallback
{
    virtual void operator()(CBlend& B)
    {
        B.playing = !B.playing;
    }
} g_toggle_pause_blendCB;

void CLE_Visual::PauseAnimation()
{
    IKinematicsAnimated* KA = visual ? visual->dcast_PKinematicsAnimated() : nullptr;
    IKinematics*         K  = visual ? visual->dcast_PKinematics() : nullptr;

    if (KA)
        KA->LL_IterateBlends(g_toggle_pause_blendCB);

    if (K)
        K->CalculateBones();
}

//------------------------------------------------------------------------------
// CLE_Motion
//------------------------------------------------------------------------------
CSpawnPoint::CLE_Motion::CLE_Motion(xrSEFactoryManager* src)
{
    source   = src;
    animator = 0;
}
CSpawnPoint::CLE_Motion::~CLE_Motion()
{
    xr_delete(animator);
}
void CSpawnPoint::CLE_Motion::OnChangeMotion()
{
    xr_delete(animator);
    if (source->Motion() && *source->Motion())
    {
        string_path File;
        if (!FindObjectMotionFile(File, source->Motion()))
        {
            Msg("! SDK: cannot preview motion '%s'", source->Motion());
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
            return;
        }
        animator = xr_new<CObjectAnimator>();
        animator->Load(source->Motion());
        PlayMotion();
    }
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}
void CSpawnPoint::CLE_Motion::PlayMotion()
{
    // play motion if skeleton
    if (animator)
        animator->Play(true);
}
//------------------------------------------------------------------------------
// SpawnData
//------------------------------------------------------------------------------
bool CSpawnPoint::SSpawnData::Create(LPCSTR EntityRef, NET_Packet* Packet)
{
    if (!EntityRef || !*EntityRef || !pSettings || !pSettings->section_exist(EntityRef) ||
        !m_Data.CreateEntity(EntityRef, Packet))
    {
        Msg("! Cannot create spawn section %s", EntityRef ? EntityRef : "");
        return false;
    }
    Section = EntityRef;
    m_ClassID = pSettings->r_clsid(EntityRef, "class");
    if (!Packet && pSettings->line_exist(EntityRef, "$player"))
        m_Data.SetPlayer(pSettings->r_bool(EntityRef, "$player"));
    RefreshModels();
    return true;
}

void CSpawnPoint::SSpawnData::RefreshModels()
{
    m_owner->DeletePhysicsShell();
    xr_delete(m_Visual);
    xr_delete(m_Motion);
    VisualName = m_Data.Visual();
    StartAnimation = m_Data.Animation();
    MotionName = m_Data.Motion();
    if (m_Data.Visual())
        m_Visual = xr_new<CLE_Visual>(&m_Data);
    if (m_Data.Motion())
        m_Motion = xr_new<CLE_Motion>(&m_Data);
    VisualChanged = true;
}

void CSpawnPoint::SSpawnData::OnChangeVisual(PropValue* Sender)
{
    if (!m_Data.SetVisual(VisualName.size() ? *VisualName : "", StartAnimation.size() ? *StartAnimation : ""))
        return;
    const auto Choice = dynamic_cast<ChooseValue*>(Sender);
    if (Choice && Choice->m_ChooseID == smSkeletonAnims)
        AnimationChanged = true;
    else
        VisualChanged = true;
}

void CSpawnPoint::SSpawnData::OnChangeMotion(PropValue*)
{
    if (m_Data.SetMotion(MotionName.size() ? *MotionName : "") && m_Motion)
        m_Motion->OnChangeMotion();
}

void CSpawnPoint::SSpawnData::Destroy()
{
    xr_delete(m_Visual);
    xr_delete(m_Motion);
    m_Data.DestroyEntity();
    Section = nullptr;
}
void CSpawnPoint::SSpawnData::get_bone_xform(LPCSTR name, Fmatrix& xform)
{
    xform.identity();
    if (name && name[0] && m_Visual && m_Visual->visual)
    {
        IKinematics* P = m_Visual->visual->dcast_PKinematics();
        if (P)
        {
            u16 id = P->LL_BoneID(name);
            if (id != BI_NONE)
                xform = P->LL_GetTransform(id);
        }
    }
}

bool CSpawnPoint::SSpawnData::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    xr_string temp = ini.r_string(sect_name, "name");


    if (ini.line_exist(sect_name, "fl"))
        m_flags.assign(ini.r_u8(sect_name, "fl"));

    NET_Packet     Packet;
    SIniFileStream ini_stream;
    ini_stream.ini  = &ini;
    ini_stream.sect = sect_name;
    ini_stream.move_begin();
    Packet.inistream = &ini_stream;

    Packet.timeReceive = 0;
    return ini_stream.ValidateSpawn(temp.c_str()) && Create(temp.c_str(), &Packet);
}

void CSpawnPoint::SSpawnData::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    ini.w_string(sect_name, "name", Section.c_str());
    ini.w_u8(sect_name, "fl", m_flags.get());

    NET_Packet     Packet;
    SIniFileStream ini_stream;
    ini_stream.ini  = &ini;
    ini_stream.sect = sect_name;
    ini_stream.move_begin();
    Packet.inistream = &ini_stream;

    m_Data.Write(Packet, true);
}

void CSpawnPoint::SSpawnData::SaveStream(IWriter& F)
{
    F.open_chunk(SPAWNPOINT_CHUNK_ENTITYREF);
    F.w_stringZ(Section.c_str());
    F.close_chunk();

    if (xrGameManager::GetGame() != EGame::SHOC)
    {
        F.open_chunk(SPAWNPOINT_CHUNK_FLAGS);
        F.w_u8(m_flags.get());
        F.close_chunk();
    }

    F.open_chunk(SPAWNPOINT_CHUNK_SPAWNDATA);
    NET_Packet Packet;
    m_Data.Write(Packet, true);
    F.w_u32(Packet.B.count);
    F.w(Packet.B.data, Packet.B.count);
    F.close_chunk();
}

bool CSpawnPoint::SSpawnData::LoadStream(IReader& F)
{
    string64 temp;
    if (!F.find_chunk(SPAWNPOINT_CHUNK_ENTITYREF))
        return false;
    F.r_stringZ(temp, sizeof(temp));

    if (F.find_chunk(SPAWNPOINT_CHUNK_FLAGS))
        m_flags.assign(F.r_u8());

    NET_Packet Packet;
    if (!F.find_chunk(SPAWNPOINT_CHUNK_SPAWNDATA))
        return false;
    Packet.B.count = F.r_u32();
    if (Packet.B.count >= NET_PacketSizeLimit || Packet.B.count > F.elapsed())
        return false;
    F.r(Packet.B.data, Packet.B.count);
    Packet.timeReceive = 0;
    return Create(temp, &Packet);
}

bool CSpawnPoint::SSpawnData::ExportGame(SExportStreams* F, CSpawnPoint* owner)
{
    if (!PreExportSpawn(owner))
        return false;

    NET_Packet Packet;
    m_Data.Write(Packet, true);

    SExportStreamItem& tgt = (m_flags.test(eSDTypeRespawn)) ? F->spawn_rs : F->spawn;
    tgt.stream.open_chunk(tgt.chunk++);
    tgt.stream.w(Packet.B.data, Packet.B.count);
    tgt.stream.close_chunk();

    return true;
}

void CSpawnPoint::SSpawnData::ExportSpawn(xr_vector<NET_Packet>& Ps, CSpawnPoint* owner)
{
    if (!PreExportSpawn(owner))
        return;
    Ps.emplace_back();
    if (!m_Data.Write(Ps.back(), true))
        Ps.pop_back();
}

bool CSpawnPoint::SSpawnData::PreExportSpawn(CSpawnPoint* owner)
{
    const auto& P = owner->GetPosition();
    const auto& A = owner->GetRotation();
    float Position[] = { P.x, P.y, P.z };
    float Rotation[] = { A.x, A.y, A.z };
    if (!m_Data.SetName(owner->GetName()) || !m_Data.SetTransform(Position, Rotation))
        return false;
    if (m_Data.HasShape())
    {
        auto Shape = dynamic_cast<CEditShape*>(owner->m_AttachedObject);
        if (!Shape || Shape->GetShapes().empty())
        {
            Msg("! Spawn point '%s' requires a shape", owner->GetName());
            return false;
        }
        Shape->ApplyScale();
        owner->SetScale(Shape->GetScale());
        if (!m_Data.AssignShapes(Shape->GetShapes()))
            return false;
    }
    return true;
}

void CSpawnPoint::SSpawnData::OnAnimControlClick(ButtonValue* value, bool& bModif, bool& bSafe)
{
    ButtonValue* B = dynamic_cast<ButtonValue*>(value);
    R_ASSERT(B);
    if (m_Visual)
    {
        switch (B->btn_num)
        {
            // "First,Play,Pause,Stop,Last",
            case 0:   // first
                m_Visual->PlayAnimationFirstFrame();
            break;
            case 1:   // play
                m_Visual->PlayAnimation();
            break;
            case 2:   // pause
                m_Visual->PauseAnimation();
            break;
            case 3:   // stop
                m_Visual->StopAllAnimations();
            break;
            case 4:   // last
                m_Visual->PlayAnimationLastFrame();
            break;
        }
    }
    else
    {
        xr_vector<CLE_Visual*>::iterator v_it, v_end;
        for (v_it = m_VisualHelpers.begin(), v_end = m_VisualHelpers.end(); v_it != v_end; v_it++)
        {
            CLE_Visual* V = *v_it;
            switch (B->btn_num)
            {
                case 0:
                    V->PlayAnimationFirstFrame();
                break;   // first
                case 1:
                    V->PlayAnimation();
                break;   // play
                case 2:
                    V->PauseAnimation();
                break;   // pause
                case 3:
                    V->StopAllAnimations();
                break;   // stop
                case 4:
                    V->PlayAnimationLastFrame();
                break;   // last
            }
        }
    }
}

void CSpawnPoint::SSpawnData::OnChangeALife(PropValue*)
{
    Life.Flags = LifeFlags.get();
    if (m_Data.SetALife(Life))
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
}

void CSpawnPoint::SSpawnData::ClassProperty::Changed(PropValue*)
{
    using F = xrSDKClassField;
    switch (Field.Kind)
    {
    case F::String: Field.Text = Text.size() ? *Text : ""; break;
    case F::Decimal:
    case F::Angle: Field.Number = Decimal; break;
    case F::Boolean: Field.Number = Boolean != FALSE; break;
    default: Field.Number = Integer; break;
    }
    const bool Applied = Owner->m_Data.SetClassField(Field);
    if (Applied)
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
    if (!Applied || Field.Kind == F::Boolean || Field.Select == F::List)
        LTools->UpdateProperties(FALSE);
}

void CSpawnPoint::SSpawnData::FillClassProperties(LPCSTR Prefix, PropItemVec& Items)
{
    ClassProperties.clear();
    m_Data.ClassFields(this, [](void* Context, const xrSDKClassField& Field)
    {
        auto Owner = static_cast<SSpawnData*>(Context);
        auto& P = Owner->ClassProperties.emplace_back();
        P.Owner = Owner;
        P.Field = Field;
        P.Key = Field.Key;
        P.Field.Key = *P.Key;
        if (Field.Select == xrSDKClassField::List)
        {
            for (u32 I = 0; I < Field.Count; ++I)
                P.Options.emplace_back(Field.Options[I]);
            P.Field.Options = nullptr;
        }
        P.Text = Field.Text;
        P.Filter = Field.Filter;
        P.Field.Text = nullptr;
    });
    for (auto& P : ClassProperties)
    {
        using F = xrSDKClassField;
        const F& Field = P.Field;
        const auto Key = PrepareKey(Prefix, Field.Key);
        PropValue* Edit = nullptr;
        switch (Field.Kind)
        {
        case F::Integer:
            P.Integer = u32(Field.Number);
            Edit = PHelper().CreateU32(Items, Key, &P.Integer, u32(Field.Minimum), u32(Field.Maximum), u32(Field.Step));
            break;
        case F::Decimal:
        case F::Angle:
            P.Decimal = float(Field.Number);
            Edit = Field.Kind == F::Angle ?
                PHelper().CreateAngle(Items, Key, &P.Decimal, float(Field.Minimum), float(Field.Maximum), float(Field.Step)) :
                PHelper().CreateFloat(Items, Key, &P.Decimal, float(Field.Minimum), float(Field.Maximum), float(Field.Step));
            break;
        case F::Boolean:
            P.Boolean = Field.Number != 0;
            Edit = PHelper().CreateBOOL(Items, Key, &P.Boolean);
            break;
        case F::String:
        {
            static constexpr u32 Modes[] = {0, smTexture, smSoundSource, smLAnim, smSkeletonBones, smSkeletonAnims, smSpawnItem};
            if (Field.Select == F::List && !P.Options.empty())
                Edit = PHelper().CreateRList(Items, Key, &P.Text, P.Options.data(), u32(P.Options.size()));
            else if (Field.Select > F::None && Field.Select <= F::Restriction)
            {
                const bool PathFilter = Field.Select == F::Texture;
                Edit = PHelper().CreateChoose(Items, Key, &P.Text, Modes[Field.Select],
                    PathFilter ? *P.Filter : nullptr, PathFilter ? nullptr : (void*)*P.Filter, Field.Count);
            }
            else
                Edit = PHelper().CreateRText(Items, Key, &P.Text);
            break;
        }
        case F::Color:
            P.Integer = u32(Field.Number);
            Edit = PHelper().CreateColor(Items, Key, &P.Integer);
            break;
        case F::PhysicsType:
        {
            static xr_token Types[] = {{"Box", 0}, {"Fixed chain", 1}, {"Free chain", 2}, {"Skeleton", 3}, {nullptr, 0}};
            P.Integer = u32(Field.Number);
            Edit = PHelper().CreateToken32(Items, Key, &P.Integer, Types);
            break;
        }
        }
        if (Edit)
            Edit->OnChangeEvent.bind(&P, &ClassProperty::Changed);
    }
}

void CSpawnPoint::SSpawnData::OnChangeRestrictor(PropValue*)
{
    Restrictor.CheckSeparator = CheckSeparator != FALSE;
    if (m_Data.SetRestrictor(Restrictor))
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
}

void CSpawnPoint::SSpawnData::OnChangeLevelChange(PropValue*)
{
    if (m_Data.SetLevelChange({NextLevel.size() ? *NextLevel : "", NextPoint.size() ? *NextPoint : "", Silent != FALSE}))
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
    else
        LTools->UpdateProperties(FALSE);
}

void CSpawnPoint::SSpawnData::OnChangeCustomData(PropValue*)
{
    if (m_Data.SetCustomData(CustomData.size() ? *CustomData : ""))
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
    else
    {
        Msg("! SDK: custom data exceeds the spawn packet capacity for %s", *Section);
        CustomData = m_Data.CustomData();
    }
}

void CSpawnPoint::SSpawnData::OnChangeGraphPoint(PropValue*)
{
    if (m_Data.SetGraphPoint(Locations, ConnectionLevel.size() ? *ConnectionLevel : "",
        ConnectionPoint.size() ? *ConnectionPoint : ""))
        LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT)->SetChanged(TRUE);
}

void CSpawnPoint::SSpawnData::FillProp(LPCSTR pref, PropItemVec& items)
{
    auto Tool = static_cast<ESceneSpawnTool*>(LUI->Scene.GetTool(OBJCLASS_SPAWNPOINT));
    FillClassProperties(pref, items);
    if (m_Data.GetRestrictor(Restrictor))
    {
        static xr_token Types[] = {{"NOT A restrictor", 3}, {"NONE default restrictor", 0},
            {"OUT default restrictor", 1}, {"IN default restrictor", 2}, {nullptr, 0}};
        CheckSeparator = Restrictor.CheckSeparator;
        PHelper().CreateToken8(items, PrepareKey(pref, "Restrictor\\Type"), &Restrictor.Type, Types)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeRestrictor);
        PHelper().CreateBOOL(items, PrepareKey(pref, "Restrictor\\Check for separator"), &CheckSeparator)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeRestrictor);
    }
    xrSDKLevelChange Change;
    if (Tool && m_Data.GetLevelChange(Change))
    {
        NextLevel = Change.Level ? Change.Level : "";
        NextPoint = Change.Point ? Change.Point : "";
        Silent = Change.Silent;
        PHelper().CreateRList(items, PrepareKey(pref, "Level changer\\Level to change"), &NextLevel,
            Tool->ConnectionLevels.data(), u32(Tool->ConnectionLevels.size()))
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeLevelChange);
        PHelper().CreateRText(items, PrepareKey(pref, "Level changer\\Level point to change"), &NextPoint)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeLevelChange);
        PHelper().CreateBOOL(items, PrepareKey(pref, "Level changer\\Silent mode"), &Silent)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeLevelChange);
    }
    if (Tool && m_Data.GetALife(Life))
    {
        if (LPCSTR Text = m_Data.CustomData())
        {
            CustomData = Text;
            PHelper().CreateRText(items, PrepareKey(pref, "Custom data"), &CustomData)
                ->OnChangeEvent.bind(this, &SSpawnData::OnChangeCustomData);
        }
        LifeFlags.assign(Life.Flags);
        const auto Story = [&](LPCSTR Key, u32* Value, xr_vector<xr_rtoken>& Tokens)
        {
            PHelper().CreateRToken32(items, PrepareKey(pref, Key), Value, Tokens.data(), u32(Tokens.size()))
                ->OnChangeEvent.bind(this, &SSpawnData::OnChangeALife);
        };
        Story("ALife\\Story ID", &Life.StoryID, Tool->StoryIDs);
        Story("ALife\\Spawn Story ID", &Life.SpawnStoryID, Tool->SpawnStoryIDs);
        const auto Flag = [&](LPCSTR Key, u32 Mask)
        {
            if (Life.EditableFlags & Mask)
                PHelper().CreateFlag32(items, PrepareKey(pref, Key), &LifeFlags, Mask)
                    ->OnChangeEvent.bind(this, &SSpawnData::OnChangeALife);
        };
        Flag("ALife\\Can switch online", xrSDKALifeProperties::Online);
        Flag("ALife\\Can switch offline", xrSDKALifeProperties::Offline);
        Flag("ALife\\Interactive", xrSDKALifeProperties::Interactive);
        Flag("ALife\\Used AI locations", xrSDKALifeProperties::UseAILocations);
    }
    LPCSTR Level = nullptr, Point = nullptr;
    if (Tool && m_Data.CanEditGraphPoint() && m_Data.GetGraphPoint(Locations, &Level, &Point))
    {
        ConnectionLevel = Level ? Level : "";
        ConnectionPoint = Point ? Point : "";
        for (u32 I = 0; I < 4; ++I)
        {
            string32 Key;
            xr_sprintf(Key, "Location\\%u", I + 1);
            auto& Names = Tool->Locations[I];
            if (!Names.empty())
                PHelper().CreateRToken8(items, PrepareKey(pref, Key), &Locations[I], Names.data(), u32(Names.size()))
                    ->OnChangeEvent.bind(this, &SSpawnData::OnChangeGraphPoint);
        }
        PHelper().CreateRList(items, PrepareKey(pref, "Connection\\Level name"), &ConnectionLevel,
            Tool->ConnectionLevels.data(), u32(Tool->ConnectionLevels.size()))
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeGraphPoint);
        PHelper().CreateRText(items, PrepareKey(pref, "Connection\\Point name"), &ConnectionPoint)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeGraphPoint);
    }
    if (m_Visual)
    {
        PHelper().CreateChoose(items, PrepareKey(pref, "Model\\Visual"), &VisualName, smVisual)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeVisual);
        PHelper().CreateChoose(items, PrepareKey(pref, "Model\\Startup animation"), &StartAnimation,
            smSkeletonAnims, nullptr, (void*)*VisualName)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeVisual);
    }
    if (m_Motion)
        PHelper().CreateChoose(items, PrepareKey(pref, "Motion"), &MotionName, smGameAnim)
            ->OnChangeEvent.bind(this, &SSpawnData::OnChangeMotion);

    if (LUI->Scene.m_LevelOp.m_mapUsage.MatchType(eGameIDDeathmatch | eGameIDTeamDeathmatch | eGameIDArtefactHunt | eGameIDCaptureTheArtefact))
        PHelper().CreateFlag8(items, PrepareKey(pref, "MP respawn"), &m_flags, eSDTypeRespawn);

    if (m_Visual || m_VisualHelpers.size())
    {
        ButtonValue* BV = PHelper().CreateButton(items, PrepareKey(pref, Section.c_str(), "Model\\AnimationControl"), "|<<,Play,Pause,Stop,>>|", 0);
        BV->OnBtnClickEvent.bind(this, &CSpawnPoint::SSpawnData::OnAnimControlClick);
    }
}

IRenderVisual* CSpawnPoint::GameVisual(const Fmatrix*& Transform) const
{
    Transform = &FTransformRP;
    return m_SpawnData.m_Visual ? m_SpawnData.m_Visual->visual : nullptr;
}

void CSpawnPoint::SSpawnData::Render(bool bSelected, const Fmatrix& parent, int priority, bool strictB2F)
{
    if (!UI->GamePreviewActive() && m_Visual && m_Visual->visual)
        if (auto Commands = UI->GetViewportCommands())
            Commands->DrawVisual(m_Visual->visual, &parent._11, priority, strictB2F);
    DRender->CacheSetXformWorld(Fidentity);
    if (bSelected && priority == 1 && !strictB2F && m_Motion && m_Motion->animator && m_Motion->animator->m_Current)
        CCustomObject::DrawMotionPath(*m_Motion->animator->m_Current);
}

void CSpawnPoint::SSpawnData::OnFrame()
{
    if (m_Visual)
    {
        if (VisualChanged)
            m_Visual->OnChangeVisual();
        else if (AnimationChanged)
            m_Visual->PlayAnimationFirstFrame();
        if (m_Visual->visual && m_Visual->visual->dcast_PKinematics())
            m_Visual->visual->dcast_PKinematics()->CalculateBones(TRUE);
    }
    if (m_Motion)
    {
        if (VisualChanged)
            m_Motion->OnChangeMotion();
        if (m_Motion->animator)
            m_Motion->animator->Update(Device.fTimeDelta);
    }
    VisualChanged = false;
    AnimationChanged = false;
}
//------------------------------------------------------------------------------
CSpawnPoint::CSpawnPoint(LPVOID data, LPCSTR name): CCustomObject(data, name), m_SpawnData(this)
{
    m_rpProfile = "";
    m_EM_Flags.one();
    Construct(data);
}

void CSpawnPoint::Bind(const CSpawnPointData& Data, int Part)
{
    save_id = Part;
    CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Ini.set_override_names(TRUE);
    Data.SaveLTX(Ini, "spawn");
    if (!LoadLTX(Ini, "spawn"))
    {
        // An unavailable script class must not erase the source packet on save.
        Unresolved = std::make_unique<CSpawnPointData>(Data);
        SetValid(false);
        Msg("! Unresolved spawn '%s' (%s)", *Data.Name, Data.Section.size() ? *Data.Section : "");
    }
}

void CSpawnPoint::Capture(CSpawnPointData& Data)
{
    if (Unresolved && !m_SpawnData.Valid())
    {
        Data = *Unresolved;
        Data.Name = GetName();
        Data.Position = GetPosition();
        Data.Rotation = GetRotation();
        Data.Scale = GetScale();
        return;
    }
    CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
    Ini.set_override_names(TRUE);
    LUI->Scene.SaveObjectLTX(this, "spawn", Ini);
    if (!Data.LoadLTX(Ini, "spawn"))
    {
        Msg("! Failed to serialize spawn '%s'", GetName());
        SetValid(false);
    }
}

void CSpawnPoint::Construct(LPVOID data)
{
    FClassID         = OBJCLASS_SPAWNPOINT;
    m_AttachedObject = nullptr;

    if (!data)
    {
        SetValid(false);
        return;
    }

    if (!strcmp(LPSTR(data), RPOINT_CHOOSE_NAME))
    {
        m_Type    = ptRPoint;
        m_RP_Type = rptActorSpawn;

        if (xrGameManager::GetGame() == EGame::SHOC)
        {
            m_GameType.m_GameType.assign(0);
            m_RP_TeamID = 0;
        }
        else
        {
            m_GameType.SetDefaults();
            m_RP_TeamID = 1;
        }
    }
    else if (!strcmp(LPSTR(data), ENVMOD_CHOOSE_NAME))
    {
        m_Type            = ptEnvMod;
        m_EM_Radius       = 10.f;
        m_EM_Power        = 1.f;
        m_EM_ViewDist     = 300.f;
        m_EM_FogColor     = 0x00808080;
        m_EM_FogDensity   = 1.f;
        m_EM_AmbientColor = 0x00000000;
        m_EM_SkyColor     = 0x00FFFFFF;
        m_EM_HemiColor    = 0x00FFFFFF;
    }
    else
    {
        CreateSpawnData(LPCSTR(data));

        if (!m_SpawnData.Valid())
            SetValid(false);
        else
            m_Type = ptSpawnPoint;
    }
}

void CSpawnPoint::OnSceneRemove()
{
    DeletePhysicsShell();
    inherited::OnSceneRemove();
}
CSpawnPoint::~CSpawnPoint()
{
    xr_delete(m_AttachedObject);
    OnDeviceDestroy();
}

void CSpawnPoint::Select(int flag)
{
    inherited::Select(flag);
    if (m_AttachedObject)
        m_AttachedObject->Select(flag);
}

void CSpawnPoint::Move(Fvector& amount)
{
    inherited::Move(amount);
    const float f_drag_factor = 200.f;
    if (m_physics_shell)
        ApplyDragForce(Fvector().mul(amount, f_drag_factor));
}

void CSpawnPoint::SetPosition(const Fvector& pos)
{
    if (m_physics_shell)
        return;
    inherited::SetPosition(pos);
    if (m_AttachedObject)
        m_AttachedObject->SetPosition(pos);
}
void CSpawnPoint::SetRotation(const Fvector& rot)
{
    if (m_physics_shell)
        return;
    inherited::SetRotation(rot);
    if (m_AttachedObject)
        m_AttachedObject->SetRotation(rot);
}
void CSpawnPoint::SetScale(const Fvector& scale)
{
    if (m_physics_shell)
        return;
    inherited::SetScale(scale);
    if (m_AttachedObject)
        m_AttachedObject->SetScale(scale);
}

bool CSpawnPoint::AttachObject(CCustomObject* obj)
{
    bool bAllowed = false;
    //
    if (m_SpawnData.Valid())
    {
        switch (obj->FClassID)
        {
            case OBJCLASS_SHAPE:
                bAllowed = m_SpawnData.m_Data.HasShape();
            break;
            // case OBJCLASS_SCENEOBJECT:
            //     bAllowed = !!dynamic_cast<xrSE_Visualed*>(m_SpawnData.m_Data);
            // break;
        }
    }
    //
    if (bAllowed)
    {
        DetachObject();
        OnAppendObject(obj);
        m_AttachedObject->OnAttach(this);
        SetPosition(m_AttachedObject->GetPosition());
        FRotation = m_AttachedObject->GetRotation();
        SetScale(m_AttachedObject->GetScale());
    }
    return bAllowed;
}

void CSpawnPoint::DetachObject()
{
    if (m_AttachedObject)
    {
        m_AttachedObject->OnDetach();
        LUI->Scene.AppendObject(m_AttachedObject, false);
        m_AttachedObject = 0;
    }
}

bool CSpawnPoint::RefCompare(LPCSTR ref)
{
    return ref && ref[0] && m_SpawnData.Valid() ? (strcmp(ref, m_SpawnData.Section.c_str()) == 0) : false;
}

LPCSTR CSpawnPoint::RefName()
{
    return m_SpawnData.Valid() ? m_SpawnData.Section.c_str() : 0;
}

bool CSpawnPoint::CreateSpawnData(LPCSTR entity_ref)
{
    R_ASSERT(entity_ref && entity_ref[0]);
    m_SpawnData.Destroy();
    m_SpawnData.Create(entity_ref);
    if (m_SpawnData.Valid())
        m_Type = ptSpawnPoint;
    return m_SpawnData.Valid();
}
//----------------------------------------------------

bool CSpawnPoint::GetBox(Fbox& box)
{
    switch (m_Type)
    {
        case ptRPoint:
            box.set(GetPosition(), GetPosition());
            box.min.x -= RPOINT_SIZE;
            box.min.y -= 0;
            box.min.z -= RPOINT_SIZE;
            box.max.x += RPOINT_SIZE;
            box.max.y += RPOINT_SIZE * 2.f;
            box.max.z += RPOINT_SIZE;
            break;
        case ptEnvMod:
            box.set(GetPosition(), GetPosition());
            box.grow(Selected() ? m_EM_Radius : ENVMOD_SIZE);
        break;
        case ptSpawnPoint:
            if (m_SpawnData.Valid())
            {
                if (m_SpawnData.m_Visual && m_SpawnData.m_Visual->visual)
                {
                    box.set(m_SpawnData.m_Visual->visual->getVisData().box);
                    Fmatrix transform = FTransformRP;
                    if (m_physics_shell)
                        UpdateObjectXform(transform);

                    box.xform(transform);
                }
                else
                {
                    CEditShape* shape = dynamic_cast<CEditShape*>(m_AttachedObject);
                    if (shape && !shape->GetShapes().empty())
                    {
                        CShapeData::ShapeVec& SV = shape->GetShapes();
                        box.invalidate();
                        Fvector p;
                        for (CShapeData::ShapeIt it = SV.begin(); it != SV.end(); it++)
                        {
                            switch (it->type)
                            {
                                case CShapeData::cfSphere:
                                    p.add(it->data.sphere.P, it->data.sphere.R);
                                    shape->_Transform().transform_tiny(p);
                                    box.modify(p);
                                    p.sub(it->data.sphere.P, it->data.sphere.R);
                                    shape->_Transform().transform_tiny(p);
                                    box.modify(p);
                                    break;
                                case CShapeData::cfBox:
                                    p.set(0.5f, 0.5f, 0.5f);
                                    it->data.box.transform_tiny(p);
                                    shape->_Transform().transform_tiny(p);
                                    box.modify(p);
                                    p.set(-0.5f, -0.5f, -0.5f);
                                    it->data.box.transform_tiny(p);
                                    shape->_Transform().transform_tiny(p);
                                    box.modify(p);
                                    break;
                            }
                        }
                    }
                    else
                    {
                        box.set(GetPosition(), GetPosition());
                        box.min.x -= RPOINT_SIZE;
                        box.min.y -= 0;
                        box.min.z -= RPOINT_SIZE;
                        box.max.x += RPOINT_SIZE;
                        box.max.y += RPOINT_SIZE * 2.f;
                        box.max.z += RPOINT_SIZE;
                    }
                }
            }
            else
            {
                box.set(GetPosition(), GetPosition());
                box.min.x -= RPOINT_SIZE;
                box.min.y -= 0;
                box.min.z -= RPOINT_SIZE;
                box.max.x += RPOINT_SIZE;
                box.max.y += RPOINT_SIZE * 2.f;
                box.max.z += RPOINT_SIZE;
            }
        break;
        default:
            NODEFAULT;
    }
    if (m_AttachedObject)
    {
        Fbox bb;
        m_AttachedObject->GetBox(bb);
        box.merge(bb);
    }
    return true;
}

void CSpawnPoint::OnFrame()
{
    inherited::OnFrame();
    if (m_AttachedObject)
        m_AttachedObject->OnFrame();
    if (m_SpawnData.Valid())
    {
        if (m_physics_shell && (m_SpawnData.VisualChanged || m_SpawnData.AnimationChanged))
        {
            DeletePhysicsShell();
            m_SpawnData.OnFrame();
            CreatePhysicsShell(&FTransform);
        }
        else
            m_SpawnData.OnFrame();
    }
}
void CSpawnPoint::RenderSimBox()
{
    Fbox box;
    GetBox(box);

    Fvector c, s;

    box.get_CD(c, s);
    Fmatrix m;
    m.scale(Fvector().mul(s, 2));
    m.c.set(c);

    // B.mulA_43(_Transform());
    DRender->CacheSetXformWorld(m);
    u32 clr = 0x06005000;
    DU->DrawIdentBox(true, false, clr, clr);
}
void CSpawnPoint::Render(int priority, bool strictB2F)
{
    Fmatrix SaveTransform = FTransformRP;

    if (m_physics_shell)
    {
        UpdateObjectXform(FTransformRP);
        RenderSimBox();
    }
    inherited::Render(priority, strictB2F);


    // render attached object
    if (m_AttachedObject)
        m_AttachedObject->Render(priority, strictB2F);
    if (m_SpawnData.Valid())
        m_SpawnData.Render(Selected(), FTransformRP, priority, strictB2F);
    // render spawn point
    if (1 == priority)
    {
        if (strictB2F)
        {
            DRender->CacheSetXformWorld(FTransformRP);
            if (m_SpawnData.Valid())
            {
                // render icon
                ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
                VERIFY(st);
                IUIShader* Icon = st->GetIcon(m_SpawnData.Section.c_str());
                if (Icon && Icon->inited())
                {
                    UIRender->CacheSetXformWorld(Fidentity);
                    CGlow::RenderSprite(GetPosition(), 0.018f, true, Icon);
                }
                else
                    DU->DrawCross(Fvector().set(0, 0, 0), RPOINT_SIZE, 0xffffffff, true);
            }
            else
            {
                switch (m_Type)
                {
                    case ptRPoint:
                    {
                        ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
                        VERIFY(st);

                        if (!st->get_draw_visual(m_RP_TeamID, m_RP_Type, m_GameType))
                        {
                            Fcolor c;
                            c.set(RP_COLORS[m_RP_TeamID % MAX_TEAM]);
                            DU->DrawCross(Fvector().set(0, 0, 0), RPOINT_SIZE, c.get(), true);
                        }
                    }
                    break;
                    case ptEnvMod:
                    {
                        Fvector pos = {0, 0, 0};
                        DU->DrawCross(pos, 0.25f, 0x20FFAE00, true);
                        if (Selected())
                            DU->DrawSphere(Fidentity, GetPosition(), m_EM_Radius, 0x30FFAE00, 0x00FFAE00, true, true);
                    }
                    break;

                    default:
                        Msg("! CSpawnPoint: Unknown type");
                }
            }
        }
        else
        {
            ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
            VERIFY(st);
            if (st->m_Flags.is(ESceneSpawnTool::flShowSpawnType))
            {
                string256 s_name = {};
                if (m_SpawnData.Valid())
                {
                    xr_strcpy(s_name, m_SpawnData.Section.c_str());
                }
                else
                {
                    switch (m_Type)
                    {
                        case ptRPoint:
                            xr_sprintf(s_name, "RPoint T:%d", m_RP_TeamID);
                            break;
                        case ptEnvMod:
                            xr_sprintf(s_name, "EnvMod V:%3.2f, F:%3.2f", m_EM_ViewDist, m_EM_FogDensity);
                            break;
                        default:
                            Msg("! CSpawnPoint: Unknown type");
                    }
                }

                Fvector D;
                D.sub(Device.vCameraPosition, GetPosition());
                float dist = D.normalize_magn();
                if (!st->m_Flags.is(ESceneSpawnTool::flPickSpawnType) || !LUI->Scene.RayPickObject(dist, GetPosition(), D, OBJCLASS_SCENEOBJECT, 0, 0))
                    DU->OutText(GetPosition(), s_name, 0xffffffff, 0xff000000);
            }
            if (Selected())
            {
                DRender->CacheSetXformWorld(Fidentity);
                Fbox bb;
                GetBox(bb);
                u32 clr = 0xFFFFFFFF;
                DU->DrawSelectionBoxB(bb, &clr);
            }
        }
    }

    if (m_Type == ptRPoint && priority == 1 && !strictB2F)
    {
        ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
        VERIFY(st);
        CEditableObject* v = st->get_draw_visual(m_RP_TeamID, m_RP_Type, m_GameType);
        if (v)
            LTools->RenderRespawn(*v, FTransformRP);
    }
    FTransformRP = SaveTransform;
}

bool CSpawnPoint::FrustumPick(const CFrustum& frustum)
{
    if (m_AttachedObject && m_AttachedObject->FrustumPick(frustum))
        return true;
    Fbox bb;
    GetBox(bb);
    u32 mask = 0xff;
    return (frustum.testAABB(bb.data(), mask));
}

bool CSpawnPoint::RayPick(float& distance, const Fvector& start, const Fvector& direction, SRayPickInfo* pinf)
{
    bool bPick = false;
    if (m_AttachedObject)
    {
        bPick = m_AttachedObject->RayPick(distance, start, direction, pinf);
        return bPick;
    }

    Fbox    bb;
    Fvector pos;
    float   radius;
    GetBox(bb);
    bb.getsphere(pos, radius);

    Fvector ray2;
    ray2.sub(pos, start);

    float d = ray2.dotproduct(direction);
    if (d > 0)
    {
        float d2 = ray2.magnitude();
        if (((d2 * d2 - d * d) < (radius * radius)) && (d > radius))
        {
            Fvector pt;
            if (Fbox::rpOriginOutside == bb.Pick2(start, direction, pt))
            {
                d = start.distance_to(pt);
                if (d < distance)
                {
                    distance = d;
                    bPick    = true;
                    if (pinf && m_SpawnData.m_Visual && m_SpawnData.m_Visual->visual)
                    {
                        IKinematics* K    = m_SpawnData.m_Visual->visual->dcast_PKinematics();
                        u16          b_id = u16(-1);
                        Fvector      norm;
                        if (K)
                        {
                            bPick = ETOOLS::intersect(FTransformRP, *K, start, direction, b_id, distance, norm);
                            if (bPick)
                            {
                                pinf->visual_inf.K      = K;
                                pinf->visual_inf.normal = norm;
                                pt.mad(start, direction, distance);
                            }
                        }

                        pinf->Object    = this;
                        pinf->visual_inf.bone_id = b_id;
                        pinf->s_obj     = nullptr;
                        pinf->e_obj     = 0;
                        pinf->e_mesh    = 0;
                        pinf->pt        = pt;
                        pinf->inf.range = distance;
                    }
                }
            }
        }
    }

    return bPick;
}

bool CSpawnPoint::OnAppendObject(CCustomObject* object)
{
    R_ASSERT(!m_AttachedObject);
    if (object->FClassID != OBJCLASS_SHAPE)
        return false;
    // all right
    m_AttachedObject       = object;
    object->m_pOwnerObject = this;
    LUI->Scene.RemoveObject(object, false, false);

    CEditShape* sh = dynamic_cast<CEditShape*>(m_AttachedObject);
    if (m_SpawnData.Valid())
    {
        if (pSettings->line_exist(m_SpawnData.Section.c_str(), "shape_transp_color"))
        {
            sh->m_DrawTranspColor = pSettings->r_color(m_SpawnData.Section.c_str(), "shape_transp_color");
            sh->m_DrawEdgeColor   = pSettings->r_color(m_SpawnData.Section.c_str(), "shape_edge_color");
        }
    }

    return true;
}

bool CSpawnPoint::LoadLTX(CInifile& ini, LPCSTR sect_name)
{
    u32 version = ini.r_u32(sect_name, "version");

    if (version < 0x0014)
    {
        Msg("& SPAWNPOINT: Unsupported version.");
        return false;
    }

    if (!CCustomObject::LoadLTX(ini, sect_name))
        return false;
    m_Type = (EPointType)ini.r_u32(sect_name, "type");

    if (m_Type >= ptMaxType)
    {
        Msg("& SPAWNPOINT: Unsupported spawn version.");
        return false;
    }

    switch (m_Type)
    {
        case ptSpawnPoint:
        {
            string128 buff;
            strconcat(sizeof(buff), buff, sect_name, "_spawndata");
            if (!m_SpawnData.LoadLTX(ini, buff))
            {
                Msg("! SPAWNPOINT: Can't load Spawn Data.");
                return false;
            }
            SetValid(true);
        }
        break;
        case ptRPoint:
        {
            if (version >= 0x0017)
                m_rpProfile = ini.r_string(sect_name, "rp_profile");

            m_RP_TeamID = ini.r_u8(sect_name, "team_id");
            m_RP_Type   = ini.r_u8(sect_name, "rp_type");
            if (version == 0x14)
            {
                // Convert the old single game type as in GameTypeChooser::LoadLTX.
                const u16 GameTypes[] = {0xffff, eGameIDDeathmatch, eGameIDTeamDeathmatch,
                    eGameIDArtefactHunt, eGameIDCaptureTheArtefact};
                const u8 Type = ini.r_u8(sect_name, "game_type");
                if (Type >= std::size(GameTypes))
                    return false;
                m_GameType.m_GameType.assign(GameTypes[Type]);
            }
            else
                m_GameType.m_GameType.assign(ini.r_u16(sect_name, "game_type"));
        }
        break;
        case ptEnvMod:
        {
            m_EM_Radius       = ini.r_float(sect_name, "em_radius");
            m_EM_Power        = ini.r_float(sect_name, "em_power");
            m_EM_ViewDist     = ini.r_float(sect_name, "view_dist");
            m_EM_FogColor     = ini.r_u32(sect_name, "fog_color");
            m_EM_FogDensity   = ini.r_float(sect_name, "fog_density");
            m_EM_AmbientColor = ini.r_u32(sect_name, "ambient_color");
            m_EM_SkyColor     = ini.r_u32(sect_name, "sky_color");
            m_EM_HemiColor    = ini.r_u32(sect_name, "hemi_color");
            if (version >= 0x0016)
                m_EM_Flags.assign(ini.r_u16(sect_name, "em_flags"));
        }
        break;
        default:
            return false;
    }

    // objects
    if (ini.line_exist(sect_name, "attached_count") &&
        !LUI->Scene.ReadObjectsLTX(ini, sect_name, "attached", EScene::TAppendObject(this, &CSpawnPoint::OnAppendObject), 0))
        return false;
    SetValid(true);

    UpdateTransform();

    // BUG fix
    CEditShape* shape = dynamic_cast<CEditShape*>(m_AttachedObject);
    if (shape)
        SetScale(shape->GetScale());

    return true;
}

void CSpawnPoint::SaveLTX(CInifile& ini, LPCSTR sect_name)
{
    if (Unresolved && !m_SpawnData.Valid())
    {
        CSpawnPointData Data;
        Capture(Data);
        Data.SaveLTX(ini, sect_name);
        return;
    }
    CCustomObject::SaveLTX(ini, sect_name);
    ini.w_u32(sect_name, "version", SPAWNPOINT_VERSION);

    // save attachment
    if (m_AttachedObject)
    {
        ObjectList lst;
        lst.push_back(m_AttachedObject);
        LUI->Scene.SaveObjectsLTX(lst, sect_name, "attached", ini);
    }

    ini.w_u32(sect_name, "type", m_Type);

    switch (m_Type)
    {
        case ptSpawnPoint:
        {
            string128 buff;
            m_SpawnData.SaveLTX(ini, strconcat(sizeof(buff), buff, sect_name, "_spawndata"));
        }
        break;
        case ptRPoint:
        {
            ini.w_u8(sect_name, "team_id", m_RP_TeamID);
            ini.w_string(sect_name, "rp_profile", m_rpProfile.c_str());
            ini.w_u8(sect_name, "rp_type", m_RP_Type);
            ini.w_u16(sect_name, "game_type", m_GameType.m_GameType.get());
        }
        break;
        case ptEnvMod:
        {
            ini.w_float(sect_name, "em_radius", m_EM_Radius);
            ini.w_float(sect_name, "em_power", m_EM_Power);
            ini.w_float(sect_name, "view_dist", m_EM_ViewDist);
            ini.w_u32(sect_name, "fog_color", m_EM_FogColor);
            ini.w_float(sect_name, "fog_density", m_EM_FogDensity);
            ini.w_u32(sect_name, "ambient_color", m_EM_AmbientColor);
            ini.w_u32(sect_name, "sky_color", m_EM_SkyColor);
            ini.w_u32(sect_name, "hemi_color", m_EM_HemiColor);
            ini.w_u16(sect_name, "em_flags", m_EM_Flags.get());
        }
        break;

        default:
            return;
    }
}

bool CSpawnPoint::LoadStream(IReader& F)
{
    u16 version = 0;
    if (!F.r_chunk(SPAWNPOINT_CHUNK_VERSION, &version))
        return false;

    if (version < 0x0014)
    {
        Msg("& SPAWNPOINT: Unsupported version.");
        return false;
    }

    CCustomObject::LoadStream(F);

    // new generation
    if (F.find_chunk(SPAWNPOINT_CHUNK_ENTITYREF))
    {
        if (!m_SpawnData.LoadStream(F))
        {
            Msg("! SPAWNPOINT: Can't load Spawn Data.");
            return false;
        }
        SetValid(true);
        m_Type = ptSpawnPoint;
    }
    else
    {
        if (F.find_chunk(SPAWNPOINT_CHUNK_TYPE))
            m_Type = (EPointType)F.r_u32();
        if (m_Type >= ptMaxType)
        {
            Msg("& SPAWNPOINT: Unsupported spawn version.");
            return false;
        }
        switch (m_Type)
        {
            case ptRPoint:
                if (F.find_chunk(SPAWNPOINT_CHUNK_RPOINT))
                {
                    m_RP_TeamID = F.r_u8();
                    m_RP_Type   = F.r_u8();
                    m_GameType.m_GameType.assign(F.r_u16());
                    if (version >= 0x0017)
                        F.r_stringZ(m_rpProfile);
                }
                break;
            case ptEnvMod:
                if (F.find_chunk(SPAWNPOINT_CHUNK_ENVMOD))
                {
                    m_EM_Radius       = F.r_float();
                    m_EM_Power        = F.r_float();
                    m_EM_ViewDist     = F.r_float();
                    m_EM_FogColor     = F.r_u32();
                    m_EM_FogDensity   = F.r_float();
                    m_EM_AmbientColor = F.r_u32();
                    m_EM_SkyColor     = F.r_u32();
                    if (F.find_chunk(SPAWNPOINT_CHUNK_ENVMOD2))
                        m_EM_HemiColor = F.r_u32();
                    if (F.find_chunk(SPAWNPOINT_CHUNK_ENVMOD3))
                        m_EM_Flags.assign(F.r_u16());
                }
                break;
            default:
                return false;
        }
    }

    // objects
    LUI->Scene.ReadObjectsStream(F, SPAWNPOINT_CHUNK_ATTACHED_OBJ, EScene::TAppendObject(this, &CSpawnPoint::OnAppendObject), 0);

    UpdateTransform();

    // BUG fix
    CEditShape* shape = dynamic_cast<CEditShape*>(m_AttachedObject);
    if (shape)
        SetScale(shape->GetScale());

    return true;
}

void CSpawnPoint::SaveStream(IWriter& F)
{
    CCustomObject::SaveStream(F);
    F.open_chunk(SPAWNPOINT_CHUNK_VERSION);

    if (xrGameManager::GetGame() != EGame::SHOC)
        F.w_u16(SPAWNPOINT_VERSION);
    else
        F.w_u16(SPAWNPOINT_VERSION - 3);

    F.close_chunk();

    // save attachment
    if (m_AttachedObject)
    {
        ObjectList lst;
        lst.push_back(m_AttachedObject);
        LUI->Scene.SaveObjectsStream(lst, SPAWNPOINT_CHUNK_ATTACHED_OBJ, F);
    }

    if (m_SpawnData.Valid())
    {
        m_SpawnData.SaveStream(F);
        return;
    }

    F.w_chunk(SPAWNPOINT_CHUNK_TYPE, &m_Type, sizeof(u32));

    switch (m_Type)
    {
        case ptRPoint:
            F.open_chunk(SPAWNPOINT_CHUNK_RPOINT);
            F.w_u8(m_RP_TeamID);
            F.w_u8(m_RP_Type);

            if (xrGameManager::GetGame() == EGame::SHOC)
            {
                F.w_u8(m_GameType.m_GameType.get());
                F.w_u8(0);
            }
            else
            {
                F.w_u16(m_GameType.m_GameType.get());
                F.w_stringZ(m_rpProfile);
            }
            F.close_chunk();
            break;
        case ptEnvMod:
            F.open_chunk(SPAWNPOINT_CHUNK_ENVMOD);
            F.w_float(m_EM_Radius);
            F.w_float(m_EM_Power);
            F.w_float(m_EM_ViewDist);
            F.w_u32(m_EM_FogColor);
            F.w_float(m_EM_FogDensity);
            F.w_u32(m_EM_AmbientColor);
            F.w_u32(m_EM_SkyColor);
            F.close_chunk();

            F.open_chunk(SPAWNPOINT_CHUNK_ENVMOD2);
            F.w_u32(m_EM_HemiColor);
            F.close_chunk();

            if (xrGameManager::GetGame() != EGame::SHOC)
            {
                F.open_chunk(SPAWNPOINT_CHUNK_ENVMOD3);
                F.w_u16(m_EM_Flags.get());
                F.close_chunk();
            }
            break;
        default:
            return;
    }
}

Fvector3 u32_3f(u32 clr)
{
    Fvector tmp;
    float   f = 1.f / 255.f;
    tmp.x     = f * float((clr >> 16) & 0xff);
    tmp.y     = f * float((clr >> 8) & 0xff);
    tmp.z     = f * float((clr >> 0) & 0xff);
    return tmp;
}

bool CSpawnPoint::ExportGame(SExportStreams* F)
{
    // spawn
    if (m_SpawnData.Valid())
    {
        if (m_SpawnData.m_Data.Validate())
            m_SpawnData.ExportGame(F, this);
        else
        {
            Log("! Invalid spawn data:", GetName());
            return false;
        }
    }
    else
    {
        // game
        switch (m_Type)
        {
            case ptRPoint:
                F->rpoint.stream.open_chunk(F->rpoint.chunk++);
                F->rpoint.stream.w_fvector3(GetPosition());
                F->rpoint.stream.w_fvector3(GetRotation());
                F->rpoint.stream.w_u8(m_RP_TeamID);
                F->rpoint.stream.w_u8(m_RP_Type);

                if (xrGameManager::GetGame() == EGame::SHOC)
                {
                    F->rpoint.stream.w_u8(static_cast<u8>(m_GameType.m_GameType.get()));
                    F->rpoint.stream.w_u8(0);
                }
                else
                    F->rpoint.stream.w_u16(m_GameType.m_GameType.get());

                F->rpoint.stream.w_stringZ(m_rpProfile);
                F->rpoint.stream.close_chunk();
                break;
            case ptEnvMod:
                Fcolor tmp;
                F->envmodif.stream.open_chunk(F->envmodif.chunk++);
                F->envmodif.stream.w_fvector3(GetPosition());
                F->envmodif.stream.w_float(m_EM_Radius);
                F->envmodif.stream.w_float(m_EM_Power);
                F->envmodif.stream.w_float(m_EM_ViewDist);
                F->envmodif.stream.w_fvector3(u32_3f(m_EM_FogColor));
                F->envmodif.stream.w_float(m_EM_FogDensity);
                F->envmodif.stream.w_fvector3(u32_3f(m_EM_AmbientColor));
                F->envmodif.stream.w_fvector3(u32_3f(m_EM_SkyColor));
                F->envmodif.stream.w_fvector3(u32_3f(m_EM_HemiColor));
                F->envmodif.stream.w_u16(m_EM_Flags.get());
                F->envmodif.stream.close_chunk();
                break;
            default:
                return false;
        }
    }
    return true;
}

void CSpawnPoint::OnFillRespawnItemProfile(ChooseValue* val)
{
    val->m_Items->clear();
    string_path fn;
    FS.update_path(fn, "$game_config$", "mp\\respawn_items.ltx");
    CInifile         ini(fn);
    CInifile::RootIt it   = ini.sections().begin();
    CInifile::RootIt it_e = ini.sections().end();

    for (; it != it_e; ++it)
    {
        shared_str name = (*it)->Name;
        shared_str hint;
        if (ini.line_exist(name, "description"))
            hint = ini.r_string(name, "description");
        else
            hint = "<empty>";

        val->m_Items->push_back(SChooseItem(name.c_str(), hint.c_str()));
    }
}

void CSpawnPoint::OnFillChooseItems(ChooseValue* val)
{
    ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
    VERIFY(st);
    CLASS_ID                         cls_id = m_SpawnData.m_ClassID;
    ESceneSpawnTool::ClassSpawnMapIt cls_it = st->m_Classes.find(cls_id);
    VERIFY(cls_it != st->m_Classes.end());
    *val->m_Items = cls_it->second;
}

shared_str CSpawnPoint::SectionToEditor(shared_str nm)
{
    ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
    VERIFY(st);
    ESceneSpawnTool::ClassSpawnMapIt cls_it = st->m_Classes.find(m_SpawnData.m_ClassID);
    VERIFY(cls_it != st->m_Classes.end());
    for (ESceneSpawnTool::SSVecIt ss_it = cls_it->second.begin(); ss_it != cls_it->second.end(); ++ss_it)
        if (nm.equal(ss_it->hint))
            return ss_it->name;
    return 0;
}

shared_str CSpawnPoint::EditorToSection(shared_str nm)
{
    ESceneSpawnTool* st = dynamic_cast<ESceneSpawnTool*>(FParentTools);
    VERIFY(st);
    ESceneSpawnTool::ClassSpawnMapIt cls_it = st->m_Classes.find(m_SpawnData.m_ClassID);
    VERIFY(cls_it != st->m_Classes.end());
    for (ESceneSpawnTool::SSVecIt ss_it = cls_it->second.begin(); ss_it != cls_it->second.end(); ++ss_it)
        if (nm.equal(ss_it->name))
            return ss_it->hint;
    return 0;
}

void CSpawnPoint::OnRPointTypeChange(PropValue* prop)
{
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}

void CSpawnPoint::OnProfileChange(PropValue*)
{
    if (m_SpawnData.m_Profile.size())
    {
        shared_str Name = EditorToSection(m_SpawnData.m_Profile);
        if (Name.size() && Name != m_SpawnData.Section && m_SpawnData.Create(*Name))
            ExecCommand(COMMAND_UPDATE_PROPERTIES);
    }
    m_SpawnData.m_Profile = SectionToEditor(m_SpawnData.Section);
}

void CSpawnPoint::FillProp(LPCSTR pref, PropItemVec& items)
{
    inherited::FillProp(pref, items);

    if (m_SpawnData.Valid())
    {
        shared_str pref1      = PrepareKey(pref, m_SpawnData.Section.c_str());
        m_SpawnData.m_Profile = SectionToEditor(m_SpawnData.Section.c_str());
        ChooseValue* C        = PHelper().CreateChoose(items, PrepareKey(pref1.c_str(), "Profile (spawn section)"), &m_SpawnData.m_Profile, smCustom, 0, 0, 1, cfFullExpand);
        C->OnChooseFillEvent.bind(this, &CSpawnPoint::OnFillChooseItems);
        C->OnChangeEvent.bind(this, &CSpawnPoint::OnProfileChange);
        m_SpawnData.FillProp(pref, items);
    }
    else
    {
        switch (m_Type)
        {
            case ptRPoint:
            {
                if (m_RP_Type == rptItemSpawn && xrGameManager::GetGame() != EGame::SHOC)
                {
                    ChooseValue* C = PHelper().CreateChoose(items, PrepareKey(pref, "Respawn Point\\Profile"), &m_rpProfile, smCustom, 0, 0, 10, cfMultiSelect);
                    C->OnChooseFillEvent.bind(this, &CSpawnPoint::OnFillRespawnItemProfile);
                }
                else
                    PHelper().CreateU8(items, PrepareKey(pref, "Respawn Point\\Team"), &m_RP_TeamID, 0, MAX_TEAM - 1);

                Token8Value* TV;

                if (xrGameManager::GetGame() == EGame::SHOC)
                    TV = PHelper().CreateToken8(items, PrepareKey(pref, "Respawn Point\\Spawn Type"), &m_RP_Type, rpoint_type_soc);
                else
                    TV = PHelper().CreateToken8(items, PrepareKey(pref, "Respawn Point\\Spawn Type"), &m_RP_Type, rpoint_type);

                TV->OnChangeEvent.bind(this, &CSpawnPoint::OnRPointTypeChange);

                CreatePropsForGameTypeChooser(&m_GameType, pref, items);
            }
            break;
            case ptEnvMod:
            {
                PHelper().CreateFloat(items, PrepareKey(pref, "Environment Modificator\\Radius"), &m_EM_Radius, EPS_L, 10000.f);
                PHelper().CreateFloat(items, PrepareKey(pref, "Environment Modificator\\Power"), &m_EM_Power, EPS, 1000.f);

                Flag16Value* FV = NULL;

                FV              = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\View Distance"), &m_EM_Flags, eViewDist);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eViewDist))
                    PHelper().CreateFloat(items, PrepareKey(pref, "Environment Modificator\\View Distance\\ "), &m_EM_ViewDist, EPS_L, 10000.f);

                FV = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\Fog Color"), &m_EM_Flags, eFogColor);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eFogColor))
                    PHelper().CreateColor(items, PrepareKey(pref, "Environment Modificator\\Fog Color\\ "), &m_EM_FogColor);

                FV = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\Fog Density"), &m_EM_Flags, eFogDensity);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eFogDensity))
                    PHelper().CreateFloat(items, PrepareKey(pref, "Environment Modificator\\Fog Density\\ "), &m_EM_FogDensity, 0.f, 10000.f);

                FV = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\Ambient Color"), &m_EM_Flags, eAmbientColor);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eAmbientColor))
                    PHelper().CreateColor(items, PrepareKey(pref, "Environment Modificator\\Ambient Color\\ "), &m_EM_AmbientColor);

                FV = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\Sky Color"), &m_EM_Flags, eSkyColor);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eSkyColor))
                    PHelper().CreateColor(items, PrepareKey(pref, "Environment Modificator\\Sky Color\\ "), &m_EM_SkyColor);

                FV = PHelper().CreateFlag16(items, PrepareKey(pref, "Environment Modificator\\Hemi Color"), &m_EM_Flags, eHemiColor);
                FV->OnChangeEvent.bind(this, &CSpawnPoint::OnEnvModFlagChange);
                if (m_EM_Flags.test(eHemiColor))
                    PHelper().CreateColor(items, PrepareKey(pref, "Environment Modificator\\Hemi Color\\ "), &m_EM_HemiColor);
            }
            break;
            default:
                return;
        }
    }
}

void CSpawnPoint::OnEnvModFlagChange(PropValue* prop)
{
    LTools->UpdateProperties(FALSE);
}

bool CSpawnPoint::OnChooseQuery(LPCSTR specific)
{
    return (m_SpawnData.Valid() && (0 == strcmp(m_SpawnData.Section.c_str(), specific)));
}

void CSpawnPoint::UseSimulatePose()
{
    if (m_physics_shell)
    {
        Fmatrix m;
        UpdateObjectXform(m);
        FPosition.set(m.c);
        m.getXYZ(FRotation);
        UpdateTransform();
    }
}

void CSpawnPoint::ExportSpawn(xr_vector<NET_Packet>& Ps)
{
    m_SpawnData.ExportSpawn(Ps, this);
}

void CSpawnPoint::PreExportSpawn()
{
    m_SpawnData.PreExportSpawn(this);
}

bool CSpawnPoint::IsGraphPoint() const
{
    return m_SpawnData.Valid() && m_SpawnData.m_ClassID == CLSID_AI_GRAPH;
}

void CSpawnPoint::OnUpdateTransform()
{
    inherited::OnUpdateTransform();
}

