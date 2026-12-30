// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Spawn/ESceneSpawnTools.cpp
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

static CEditableObject* LoadRespawnModel(LPCSTR Name)
{
    const xr_string Filename = xr_string(Name) + ".object";
    string_path Path;
    if (!FS.exist(Path, "$objects$", Filename.c_str()))
        return nullptr;
    auto Model = xr_new<CEditableObject>(std::ref(LUI->Scene.GetMaterials()));
    if (!Model->Load(Path))
        xr_delete(Model);
    return Model;
}

CEditableObject* ESceneSpawnTool::get_draw_visual(u8 _RP_TeamID, u8 _RP_Type, const GameTypeChooser& _GameType)
{
    if (xrGameManager::GetGame() == EGame::SHOC)
        return nullptr;

    CEditableObject* ret = nullptr;

    if (m_draw_RP_visuals.empty())
    {
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\artefakt_ah"));          // 0
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\artefakt_cta_blue"));    //1
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\artefakt_cta_green"));   //2
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\telo_ah_cta_blue"));     //3
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\telo_ah_cta_green"));    //4
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\telo_dm"));              //5
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\telo_tdm_blue"));        //6
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\telo_tdm_green"));       // 7
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\spectator"));            // 8
        m_draw_RP_visuals.push_back(LoadRespawnModel("editor\\item_spawn"));           // 9
    }

    switch (_RP_Type)
    {
        case rptActorSpawn:   // actor spawn
        {
            if (_GameType.MatchType(eGameIDDeathmatch))
            {
                if (_RP_TeamID == 0)
                    ret = m_draw_RP_visuals[5];
            }

            if (_GameType.MatchType(eGameIDTeamDeathmatch))
            {
                if (_RP_TeamID == 2)
                    ret = m_draw_RP_visuals[7];
                else if (_RP_TeamID == 1)
                    ret = m_draw_RP_visuals[6];
            }

            if (_GameType.MatchType(eGameIDCaptureTheArtefact))
            {
                if (!_RP_TeamID)
                    Msg("! incorrect ActorRP teamID [%d] for CTA", _RP_TeamID);
                else if (_RP_TeamID == 1)
                    ret = m_draw_RP_visuals[4];
                else if (_RP_TeamID == 2)
                    ret = m_draw_RP_visuals[3];
            }

            if (_GameType.MatchType(eGameIDArtefactHunt))
            {
                if (!_RP_TeamID)
                    ret = m_draw_RP_visuals[8];   // spactator
                else if (_RP_TeamID == 1)
                    ret = m_draw_RP_visuals[4];
                else if (_RP_TeamID == 2)
                    ret = m_draw_RP_visuals[3];
            }
        }
        break;

        case rptArtefactSpawn:   // AF spawn
        {
            if (_GameType.MatchType(eGameIDCaptureTheArtefact))
            {
                if (_RP_TeamID == 1)
                    ret = m_draw_RP_visuals[2];
                else if (_RP_TeamID == 2)
                    ret = m_draw_RP_visuals[1];
                else
                    Msg("! incorrect AF teamID [%d] for CTA", _RP_TeamID);
            }
            else if (_GameType.MatchType(eGameIDArtefactHunt))
                ret = m_draw_RP_visuals[0];
        }
        break;

        case rptItemSpawn:
        {
            ret = m_draw_RP_visuals[9];
        }
        break;
    }

    return ret;
}

void FillSpawnItems(ChooseItemVec& lst, void* param)
{
    LPCSTR     gcs = (LPCSTR)param;
    ObjectList objects;
    LUI->Scene.GetQueryObjects(objects, OBJCLASS_SPAWNPOINT, -1, -1, -1);

    xr_string itm;
    int       cnt = _GetItemCount(gcs);
    for (int k = 0; k < cnt; k++)
    {
        _GetItem(gcs, k, itm);
        for (ObjectIt it = objects.begin(); it != objects.end(); it++)
            if ((*it)->OnChooseQuery(itm.c_str()))
                lst.push_back(SChooseItem((*it)->GetName(), ""));
    }
}

ESceneSpawnTool::ESceneSpawnTool(): ESceneCustomOTool(OBJCLASS_SPAWNPOINT)
{
    m_Flags.zero();
    UIChooseForm::AppendEvents(smSpawnItem, "Select Spawn Item", FillSpawnItems, 0, 0, 0, 0);
    ReloadConfigs();
}

extern ENGINE_API CInifile* pGameIni;

void ESceneSpawnTool::ReloadConfigs()
{
    // Same configuration and labels as AXR CSE_ALifeObject / CSE_ALifeGraphPoint::FillProps.
    const auto LoadTokens = [](LPCSTR Section, xr_vector<xr_rtoken>& Tokens, LPCSTR Empty = nullptr)
    {
        Tokens.clear();
        if (pGameIni && pGameIni->section_exist(Section))
        {
            LPCSTR Key, Value;
            for (u32 I = 0; pGameIni->r_line(Section, I, &Key, &Value); ++I)
                if (Value && *Value)
                    Tokens.emplace_back(Value, atoi(Key));
        }
        if (Empty)
        {
            std::sort(Tokens.begin(), Tokens.end(), [](const xr_rtoken& A, const xr_rtoken& B)
                { return stricmp(*A.name, *B.name) < 0; });
            Tokens.insert(Tokens.begin(), xr_rtoken(Empty, -1));
        }
    };
    LoadTokens("story_ids", StoryIDs, "NO STORY ID");
    LoadTokens("spawn_story_ids", SpawnStoryIDs, "NO SPAWN STORY ID");
    for (u32 I = 0; I < 4; ++I)
    {
        string32 Section;
        xr_sprintf(Section, "location_%u", I);
        LoadTokens(Section, Locations[I]);
    }
    ConnectionLevels.clear();
    ConnectionLevels.emplace_back("");
    if (pGameIni && pGameIni->section_exist("levels"))
    {
        LPCSTR Key, Value;
        for (u32 I = 0; pGameIni->r_line("levels", I, &Key, &Value); ++I)
            if (pGameIni->line_exist(Key, "caption"))
                ConnectionLevels.push_back(pGameIni->r_string_wb(Key, "caption"));
    }
    for (auto& Icon : m_Icons)
        if (Icon.second)
            RenderFactory->DestroyUIShader(Icon.second);
    m_Icons.clear();
    m_Classes.clear();
    CInifile::Root const& data = pSettings->sections();
    for (CInifile::RootCIt it = data.begin(); it != data.end(); it++)
    {
        LPCSTR val;
        if ((*it)->line_exist("$spawn", &val) && pSettings->line_exist((*it)->Name, "class"))
        {
            CLASS_ID   cls_id = pSettings->r_clsid((*it)->Name, "class");
            shared_str v      = pSettings->r_string_wb((*it)->Name, "$spawn");
            if (!v.equal(""))
                m_Classes[cls_id].push_back(SChooseItem(*v, *(*it)->Name));
        }
    }
    if (pForm)
        static_cast<UISpawnTool*>(pForm)->RefreshList();
}

ESceneSpawnTool::~ESceneSpawnTool()
{
    for (auto& Icon : m_Icons)
        if (Icon.second)
            RenderFactory->DestroyUIShader(Icon.second);
    m_Icons.clear();

    xr_vector<CEditableObject*>::iterator it   = m_draw_RP_visuals.begin();
    xr_vector<CEditableObject*>::iterator it_e = m_draw_RP_visuals.end();
    for (; it != it_e; ++it)
    {
        xr_delete(*it);
    }
    m_draw_RP_visuals.clear();
}

void ESceneSpawnTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    AddControl(xr_new<TUI_ControlSpawnAdd>(estDefault, etaAdd, this));
    // frame

    pForm = xr_new<UISpawnTool>();
}
//----------------------------------------------------

void ESceneSpawnTool::RemoveControls()
{
    inherited::RemoveControls();
}
//----------------------------------------------------

void ESceneSpawnTool::FillProp(LPCSTR pref, PropItemVec& items)
{
    //.	PHelper().CreateFlag32(items, PrepareKey(pref,"Common\\Show Spawn Type"),	&m_Flags,		flShowSpawnType);
    //.	PHelper().CreateFlag32(items, PrepareKey(pref,"Common\\Trace Visibility"),	&m_Flags,		flPickSpawnType);
    inherited::FillProp(pref, items);
}
//------------------------------------------------------------------------------

IUIShader* ESceneSpawnTool::CreateIcon(shared_str name)
{
    IUIShader* S;
    if (pSettings->line_exist(name, "$ed_icon"))
    {
        LPCSTR tex_name = pSettings->r_string(name, "$ed_icon");
        S = RenderFactory->CreateUIShader();
        S->create("editor\\spawn_icon", tex_name, true);
        m_Icons[name] = S;
    }
    else
    {
        S = 0;
    }
    return S;
}

IUIShader* ESceneSpawnTool::GetIcon(shared_str name)
{
    ShaderPairIt it = m_Icons.find(name);
    if (it == m_Icons.end())
        return CreateIcon(name);
    else
        return it->second;
}

CCustomObject* ESceneSpawnTool::CreateObject(LPVOID data, LPCSTR name)
{
    CSpawnPoint* O  = xr_new<CSpawnPoint>(data, name);
    O->FParentTools = this;

    if (data && name)
    {
        if (pSettings->line_exist((LPCSTR)data, "$def_sphere"))
        {
            float          size  = pSettings->r_float((LPCSTR)data, "$def_sphere");

            CCustomObject* S     = LUI->Scene.GetOTool(OBJCLASS_SHAPE)->CreateObject(0, 0);
            CEditShape*    shape = dynamic_cast<CEditShape*>(S);
            R_ASSERT(shape);

            Fsphere Sph;
            Sph.identity();
            Sph.R = size;
            shape->add_sphere(Sph);
            O->AttachObject(S);
        }
    }
    return O;
}
//----------------------------------------------------

int ESceneSpawnTool::MultiRenameObjects()
{
    int cnt = 0;
    for (ObjectIt o_it = m_Objects.begin(); o_it != m_Objects.end(); o_it++)
    {
        CCustomObject* obj = *o_it;
        if (obj->Selected())
        {
            string256 pref;
            strconcat(sizeof(pref), pref, LUI->Scene.m_LevelOp.m_LevelPrefix.c_str(), "_", obj->RefName());
            string256 buf;
            LUI->Scene.GenObjectName(obj->FClassID, buf, pref);
            if (xr_strcmp(obj->GetName(), buf) != 0)
            {
                obj->SetName(buf);
                cnt++;
            }
        }
    }
    return cnt;
}
/*
void ESceneSpawnTool::GetStaticDesc(int& v_cnt, int& f_cnt, bool b_selected_only)
{
    for (ObjectIt it=m_Objects.begin(); it!=m_Objects.end(); it++){
        CSceneObject* obj = (CSceneObject*)(*it);

        if(b_selected_only && !obj->Selected())
            continue;

        CSpawnPoint* sp = dynamic_cast<CSpawnPoint*>(obj);
        if(!sp){
            Msg("! ghm/ not a spawn object");
            continue;
        }
        if(sp->m_SpawnData.Valid())
        {
            f_cnt	+= obj->GetFaceCount();
            v_cnt	+= obj->GetVertexCount();
        }
    }
}

bool ESceneSpawnTool::ExportStatic(SceneBuilder* B, bool b_selected_only)
{
    return B->ParseStaticObjects(m_Objects, NULL, b_selected_only);
}
*/
