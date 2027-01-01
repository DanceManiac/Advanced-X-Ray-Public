#include "../../xrSound/stdafx.h"
#include "../../xrSound/SoundRender.h"
#include "../ShaderEditor/SHSoundEnvTools.h"
#include "../ShaderEditor/SHGameMtlTools.h"
#include "../xrECore/Editor/UIEditLightAnim.h"
#include "../../Layers/xrAPI/xrGameManager.h"
#include "../xrECore/SDKProject.h"
#include "../../xrCore/FileDialogFilter.h"
#include "../LevelEditor/Scene/DetailPart.h"
#include "../LevelEditor/Editor/Tools/AIMap/AIMapPart.h"
#include "../LevelEditor/Editor/Tools/ESceneClassList.h"
#include "../ShaderEditor/SHCompilerTools.h"
#include "../ShaderEditor/EditorBlender.h"
#include "../LevelEditor/Editor/Utils/xrSEFactoryManager.h"

XRAPI_API extern EGamePath GCurrentGame;

// GetTempFileName reserves a unique file beside the test executable.
// Never write into the selected game's data tree.
template <class T>
static bool CheckSave(T& Tool, LPCSTR Selection)
{
    string_path Filename;
    if (!GetTempFileNameA(Core.ApplicationPath, "sdk", 0, Filename))
        return false;
    CMemoryWriter Before;
    Tool.WriteHistory(Before);
    T Reopened(8);
    bool Valid = Tool.Save(Filename) && !Tool.IsModified() && Reopened.Load(Filename) &&
        Reopened.SetCurrentItem(Selection) && !Reopened.IsModified() && !Reopened.CanStep(false);
    if (Valid)
    {
        CMemoryWriter After;
        Reopened.WriteHistory(After);
        Valid = Before.size() == After.size() && !memcmp(Before.pointer(), After.pointer(), Before.size());
    }
    if (!Valid)
        printf("Save and reload failed for %s\n", Selection);
    return DeleteFileA(Filename) && Valid;
}

bool CheckObjectThumbnail();
bool CheckSoundEncoding();
bool CheckCompilerErrors();

// No game, scene, swap chain or scripting VM is started.
static bool CheckSources(LPCSTR Directory, LPCSTR Level, bool ExpectComplete)
{
    xrSEFactoryManager Factory;
    if (SDKProject::Mount(Directory) || Factory.CreateEntity("actor"))
        return false;

    GCurrentGame = !Level ? EGamePath::CS_1510 : ExpectComplete ? EGamePath::COP_1602 : EGamePath::SHOC_10006;
    const xr_string Config = FS.get_path("$game_config$")->m_Path;
    const xr_string Textures = FS.get_path("$game_textures$")->m_Path;
    if (!SDKProject::Mount(Directory) || !SDKProject::Mount(Directory) ||
        !stricmp(FS.get_path("$local_root$")->m_Path, FS.get_path("$sdk_root$")->m_Path) ||
        !strstr(FS.get_path("$local_root$")->m_Path, "sdk\\gamedata") ||
        Config != FS.get_path("$game_config$")->m_Path ||
        Textures != FS.get_path("$game_textures$")->m_Path ||
        Textures == FS.get_path("$sdk_textures$")->m_Path ||
        Factory.CreateEntity("actor"))
        return false;

    if (!FS.path_exist("$import$") || !FS.path_exist("$maps$") ||
        !FS.get_path("$maps$")->m_FilterCaption || strcmp(FS.get_path("$maps$")->m_FilterCaption, "XRay levels"))
        return false;
    const auto Import = FS.get_path("$import$");
    std::string Filter, Ext;
    if (MakeFilter(Filter, Ext, Import->m_FilterCaption, Import->m_DefExt, 5) != 7 || Ext != "obj" ||
        MakeFilter(Filter, Ext, Import->m_FilterCaption, Import->m_DefExt, 6) != 8 || Ext != "ltx")
        return false;
    printf("SDK import filters for OBJ and LTX PASS\n");
    if (!Level)
    {
        if (!strstr(FS.get_path("$objects$")->m_Path, "rawdata_cs\\objects\\") ||
            !strstr(FS.get_path("$maps$")->m_Path, "rawdata_cs\\levels\\") ||
            !strstr(FS.get_path("$sdk_library$")->m_Path, "gamedata_cs\\") ||
            !strstr(FS.get_path("$local_root$")->m_Path, "sdk\\gamedata_cs\\"))
            return false;
        printf("Clear Sky library and isolated source paths PASS\n");
        return true;
    }
    string_path MapName;
    if (!FS.exist(MapName, "$maps$", Level))
        return false;
    SDKSourceReport Report;
    const bool Complete = SDKProject::CheckLevelSources(MapName, Report);
    printf("%s (%s), instances %u, references %u, missing %u\n",
        MapName, Report.IsLtx ? "LTX" : "binary", Report.Instances, Report.References, Report.Missing);
    if (ExpectComplete)
        return Complete && CheckObjectThumbnail() && Report.IsLtx && Report.Instances == 25 && Report.References == 9 && !Report.Missing;
    CBinaryScenePart Details;
    string_path Part;
    if (!FS.exist(Part, "$maps$", "l01_escape\\detail_object.part"))
        return false;
    IReader* Map = FS.r_open(MapName);
    if (!Map)
        return false;
    u64 Guid[2] = {};
    const bool Loaded = Details.Load(Part, *Map, OBJCLASS_DO, ValidateDetailPart) && Map->r_chunk(0x7000, Guid);
    FS.r_close(Map);
    if (!Loaded || !Details.Restore([](IReader& Payload)
        {
            if (Payload.find_chunk(2) < sizeof(u32))
                return false;
            const u32 Count = Payload.r_u32();
            u32 Populated = 0;
            for (u32 i = 0; i < Count; ++i)
            {
                DetailSlot Slot;
                Payload.r(&Slot, sizeof(Slot));
                for (u32 Index = 0; Index < 4; ++Index)
                {
                    const auto& Palette = Slot.palette[Index];
                    if (Slot.r_id(Index) != DetailSlot::ID_Empty && (Palette.a0 || Palette.a1 || Palette.a2 || Palette.a3))
                    {
                        ++Populated;
                        break;
                    }
                }
            }
            printf("Details: l01_escape %u slots, %u with nonzero density, binary GUID PASS\n", Count, Populated);
            return Count == 523452 && Populated > 0;
        }))
        return false;
    CAIMapPart Navigation;
    if (!FS.exist(Part, "$maps$", "l01_escape\\ai_map.part"))
        return false;
    Guid[1] ^= 1;
    if (Navigation.Load(Part, nullptr, Guid) || Navigation.Available())
        return false;
    Guid[1] ^= 1;
    if (!Navigation.Load(Part, nullptr, Guid) || Navigation.Items().size() != 595499 || Navigation.IsModified())
        return false;
    printf("AI map: l01_escape %zu nodes, binary GUID match and mismatch PASS\n", Navigation.Items().size());
    return !Complete && !Report.IsLtx && Report.Instances == 2420 && Report.References == 316 && Report.Missing == 316;
}

bool CheckEditorForms(CSHCompilerTools& Tool);

static bool CheckShaderRecords()
{
    IReader* File = FS.r_open("$shader_test$", "shaders.xr");
    if (!File)
        return false;
    IReader* Records = File->open_chunk(2);
    IReader* Names = File->open_chunk(3);
    u32 Count = Names && Names->elapsed() >= 4 ? Names->r_u32() : 0;
    bool OK = Count && Records;
    for (u32 Index = 0; OK && Index < Count; ++Index)
    {
        IReader* Record = Records->open_chunk(Index);
        if (!Record)
        {
            OK = false;
            break;
        }
        CEditorBlender Shader;
        shared_str Name;
        Names->r_stringZ(Name);
        OK = Shader.Read(*Record) && Name == Shader.getName();
        CMemoryWriter Saved;
        Shader.Save(Saved);
        Record->seek(0);
        OK = OK && Saved.size() == Record->length() && !memcmp(Record->pointer(), Saved.pointer(), Saved.size());
        if (OK)
        {
            IReader Truncated(Saved.pointer(), Saved.size() - 1);
            OK = !Shader.Read(Truncated) && Name == Shader.getName();
        }
        if (!OK)
            printf("Shader record %u failed: %s (%s)\n", Index, *Name, Shader.getName());
        Record->close();
    }
    if (Records)
        Records->close();
    if (Names)
        Names->close();
    FS.r_close(File);
    if (OK)
        printf("shaders.xr: %u identical records, truncated reads rejected\n", Count);
    return OK;
}

static bool CheckShaders(LPCSTR Directory, LPCSTR GameFolder)
{
    string_path Folder;
    strconcat(sizeof(Folder), Folder, Directory, "\\", GameFolder, "\\");
    FS.append_path("$shader_test$", Folder, "", FALSE);
    string_path Filename;
    if (!CheckShaderRecords())
        return false;
    CSHCompilerTools Tool(12);
    if (!FS.exist(Filename, "$shader_test$", "shaders_xrlc.xr") || !Tool.Load(Filename))
        return false;
    const auto Count = Tool.Items().size();
    CMemoryWriter Original;
    Tool.WriteHistory(Original);
    printf("%s: %u compiler shaders, %u bytes\n", GameFolder, Count, Original.size());
    if (!Count || !CheckEditorForms(Tool) || Tool.IsModified() || Tool.CanStep(false) ||
        !Tool.AppendItem("sdk_clone", Tool.Current()->Name) ||
        Tool.AppendItem("sdk_clone") || !Tool.IsModified() ||
        !Tool.OnRenameItem("sdk_clone", "sdk_renamed"))
        return false;
    Tool.Current()->flags.bLIGHT_CastShadow ^= 1;
    Tool.Current()->lm_density = 2.f;
    Tool.Modified();
    if (!Tool.OnRemoveItem("sdk_renamed") || !Tool.StepHistory(false) ||
        !Tool.SetCurrentItem("sdk_renamed") || Tool.Current()->lm_density != 2.f ||
        !Tool.StepHistory(true) || Tool.Items().size() != Count)
        return false;
    for (int I = 0; I < 4; ++I)
        if (!Tool.StepHistory(false))
            return false;
    CMemoryWriter Restored;
    Tool.WriteHistory(Restored);
    if (Tool.IsModified() || Tool.CanStep(false) || !Tool.CanStep(true) ||
        Original.size() != Restored.size() || memcmp(Original.pointer(), Restored.pointer(), Restored.size()))
        return false;
    if (!Tool.AppendItem("sdk_branch") || Tool.CanStep(true) || !Tool.Load(Filename))
        return false;
    return Tool.Items().size() == Count && !Tool.IsModified() && !Tool.CanStep(false) &&
        Tool.AppendItem("sdk_compiler") && CheckSave(Tool, "sdk_compiler");
}

static bool CheckEnvironments()
{
    string_path Filename;
    CSHSoundEnvTools Tool(8);
    if (!FS.exist(Filename, "$shader_test$", "senvironment.xr") || !Tool.Load(Filename))
        return false;
    CMemoryWriter Original;
    Tool.WriteHistory(Original);
    printf("Sound environments: %u, source version %u, AXR version %u\n",
        Tool.Items().size(), Tool.Current()->version, sdef_env_version);
    if (!Tool.AppendItem("sdk_room", *Tool.Current()->name) ||
        !Tool.OnRenameItem("sdk_room", "sdk_hall"))
        return false;
    for (u32 Index = 0; Index < 26; ++Index)
    {
        auto& Environment = *Tool.Current();
        if (!Tool.ApplyPreset(Environment, Index) || Environment.Environment != Index ||
            Environment.Room < 0.f || Environment.Room > 1.f || Environment.name != "sdk_hall")
            return false;
    }
    if (Tool.ApplyPreset(*Tool.Current(), 26))
        return false;
    const CSoundRender_Environment OriginalRoom = *Tool.Current();
    Tool.ResizeEnvironment(*Tool.Current(), OriginalRoom);
    if (Tool.Current()->DecayTime != OriginalRoom.DecayTime)
        return false;
    Tool.Current()->DecayTime = 2.25f;
    Tool.Modified();
    if (!Tool.OnRemoveItem("sdk_hall") || !Tool.StepHistory(false) ||
        !Tool.SetCurrentItem("sdk_hall") || Tool.Current()->DecayTime != 2.25f ||
        !Tool.StepHistory(true))
        return false;
    for (int I = 0; I < 4; ++I)
        if (!Tool.StepHistory(false))
            return false;
    CMemoryWriter Restored;
    Tool.WriteHistory(Restored);
    return !Tool.IsModified() && Original.size() == Restored.size() &&
        !memcmp(Original.pointer(), Restored.pointer(), Restored.size()) &&
        Tool.AppendItem("sdk_environment") && CheckSave(Tool, "sdk_environment");
}

static bool CheckMaterials()
{
    string_path Filename;
    CSHGameMtlTools Tool(10);
    if (!FS.exist(Filename, "$shader_test$", "gamemtl.xr") || !Tool.Load(Filename))
        return false;
    auto& Library = Tool.Materials();
    const u32 Count = Library.CountMaterial();
    const auto Pairs = Library.LastMaterialPair() - Library.FirstMaterialPair();
    printf("Materials: %u, pairs: %td\n", Count, Pairs);
    if (!Count || !Pairs || !Tool.Current())
        return false;
    CMemoryWriter Original;
    Tool.WriteHistory(Original);
    const int ParentId = (*Library.FirstMaterialPair())->GetID();
    if (!Tool.AppendItem("sdk_material", true, nullptr) ||
        !Tool.OnRenameItem("sdk_material", "sdk_dynamic") || !Tool.Current() ||
        Library.LastMaterialPair() - Library.FirstMaterialPair() != Pairs + Count + 1)
        return false;
    Tool.Current()->fPHFriction = 0.375f;
    const int PairId = (*(Library.LastMaterialPair() - 1))->GetID();
    auto Pair = Library.GetMaterialPair(PairId);
    if (!Pair || Pair->SetParent(PairId) || !Pair->SetParent(ParentId) ||
        Library.GetMaterialPair(ParentId)->SetParent(PairId))
        return false;
    Pair->StepSounds = "sdk_step";
    Pair->OwnProps.set(SDKMaterialPair::flStepSounds, TRUE);
    Tool.Modified();
    if (!Tool.AppendItem("sdk_clone", "sdk_dynamic") ||
        Tool.Current()->fPHFriction != 0.375f || !Tool.OnRemoveItem("sdk_clone") ||
        !Tool.OnRemoveItem("sdk_dynamic") || Library.GetMaterialPair(PairId) ||
        !Tool.StepHistory(false) || !Tool.SetCurrentItem("sdk_dynamic") ||
        Tool.Current()->fPHFriction != 0.375f)
        return false;
    Pair = Library.GetMaterialPair(PairId);
    if (!Pair || Pair->GetParent() != ParentId || xr_strcmp(*Pair->StepSounds, "sdk_step") ||
        !Tool.StepHistory(true))
        return false;
    for (int I = 0; I < 6; ++I)
        if (!Tool.StepHistory(false))
            return false;
    CMemoryWriter Restored;
    Tool.WriteHistory(Restored);
    return !Tool.IsModified() && Original.size() == Restored.size() &&
        !memcmp(Original.pointer(), Restored.pointer(), Restored.size()) &&
        Tool.AppendItem("sdk_dynamic", true, nullptr) && CheckSave(Tool, "sdk_dynamic");
}

static bool CheckLightAnimations()
{
    UIEditLightAnim Tool(8);
    string_path Filename;
    if (!FS.exist(Filename, "$shader_test$", "lanims.xr") || !Tool.Load(Filename))
        return false;
    printf("Light animations: %u\n", Tool.Items().size());
    if (!Tool.AppendItem("sdk_light", *Tool.Current()->cName) ||
        !Tool.OnRenameItem("sdk_light", "sdk_color"))
        return false;
    auto Item = Tool.Current();
    if (!Item || Item->PrevKeyFrame(Item->FirstKeyFrame()) != Item->FirstKeyFrame() ||
        Item->NextKeyFrame(Item->LastKeyFrame()) != Item->LastKeyFrame())
        return false;
    Item->Resize(12);
    Item->InsertKey(8, 0xff8bace0);
    Item->MoveKey(8, 10);
    Tool.Modified();
    if (!Tool.OnRemoveItem("sdk_color") || !Tool.StepHistory(false) ||
        !Tool.SetCurrentItem("sdk_color") || Tool.Current()->IsKey(8) ||
        Tool.Current()->InterpolateRGB(10) != 0xff8bace0 || !Tool.StepHistory(true) ||
        !Tool.StepHistory(false))
        return false;
    return CheckSave(Tool, "sdk_color");
}

bool CheckParticles(bool SOC);
bool CheckCompilerJobs();
bool CheckEditorMotions(LPCSTR RelativePath, bool CheckObject);

int main(int argc, char** argv)
{
    if (argc > 1 && !stricmp(argv[argc - 1], "-sdk"))
        --argc;
    if (argc != 4 || (stricmp(argv[3], "map_test.level") && stricmp(argv[3], "l01_escape.level") && stricmp(argv[3], "cs")))
        return 2;
    Debug._initialize(false);
    Core._initialize("SDKSourceChecks", nullptr, TRUE, argv[1]);
    const bool CS = !stricmp(argv[3], "cs");
    const bool COP = !stricmp(argv[3], "map_test.level");
    const bool Sources = CheckSources(argv[2], CS ? nullptr : argv[3], COP);
    const bool Passed = Sources && CheckShaders(argv[2], CS ? "gamedata_cs" : COP ? "gamedata" : "gamedata_soc")
        && CheckEnvironments() && CheckMaterials() && CheckLightAnimations() && CheckParticles(!COP && !CS) &&
        CheckEditorMotions(CS ? "gen_torrid_dust_l1.anm" :
            COP ? "artefact_test_fireball_1_cam.anm" : "test.anm", COP) &&
        (!COP || (CheckSoundEncoding() && CheckCompilerErrors() && CheckCompilerJobs()));
    printf("SDK source checks: %s\n", Passed ? "PASS" : "FAIL");
    Core._destroy();
    return Passed ? 0 : 1;
}
