// Derived from HybridXRay LevelEditor/Editor/Scene/SceneIO.cpp,
// EScene::Save, SaveLTX and SaveToolLTX. Use the original tool writers.
#include "UI_LevelMain.h"
#include "UI_LevelTools.h"
#include "Tools/Base/ESceneCustomOTools.h"
#include "Entry/CustomObject.h"
#include "../Scene/Scene.h"
#include "../Scene/LevelSave.h"
#include "../../../Layers/xrAPI/xrGameManager.h"
#include <objbase.h>
#include <ctime>
#pragma comment(lib, "ole32.lib")

static constexpr u32 CHUNK_TOOLS_GUID = 0x7000;
static constexpr u32 CHUNK_TOOLS_DATA = 0x8000;

static int LevelPartCount(ESceneToolBase& Tool)
{
    int Count = Tool.SaveFileCount();
    if (auto Objects = dynamic_cast<ESceneCustomOTool*>(&Tool))
        for (const auto Object : Objects->GetObjects())
            Count = _max(Count, Object->save_id + 1);
    return Count;
}

static void SaveToolLTX(CLevelSave& Save, ESceneToolBase& Tool, const SLevelDocument& Header,
    const xr_string& Part, int Count)
{
    for (int Index = 0; Index < Count; ++Index)
    {
        string32 Suffix = {};
        if (Index)
            xr_sprintf(Suffix, "%d", Index);
        CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
        Tool.SaveLTX(Ini, Index);
        Header.SaveGuid(Ini);
        Ini.save_as(Save.Add(Part + Suffix));
    }
}

bool CLevelTool::Save(LPCSTR Name, bool Internal)
{
    return SaveDocument(Name, Internal, xrGameManager::GetGame() == EGame::SHOC);
}

bool CLevelTool::SaveDocument(LPCSTR Name, bool Internal, bool Binary)
{
    if (Scene.locked() || !Name || !*Name)
        return false;
    string_path Absolute;
    if (!_fullpath(Absolute, Name, sizeof(Absolute)) || xr_strlen(Absolute) + 64 >= sizeof(Absolute))
        return false;
    xr_strlwr(Absolute);
    xr_string Level = Absolute;
    if (!strext(Absolute))
        Level += ".level";
    else if (stricmp(strext(Absolute), ".level"))
        return false;
    const auto Folder = Level.substr(0, Level.size() - 6);
    const auto Root = Level.substr(0, Level.find_last_of('\\') + 1);
    const bool SameFile = !stricmp(Level.c_str(), Scene.FileName.c_str());
    if (Binary && !Scene.FileName.empty())
    {
        // Preserve opaque tool blocks in imported binary projects. AXR must
        // never silently replace a layer it couldn't deserialize.
        auto Input = FS.r_open(Scene.FileName.c_str());
        if (!Input)
            return false;
        bool Unsupported = false;
        const bool Text = Input->elapsed() && *static_cast<const char*>(Input->pointer()) == '[';
        while (!Text && Input->elapsed())
        {
            if (Input->elapsed() < 8)
            {
                Unsupported = true;
                break;
            }
            const u32 Chunk = Input->r_u32();
            const u32 Size = Input->r_u32();
            const bool Header = Chunk == 0x9df3 || Chunk == 0x7711 || Chunk == CHUNK_TOOLS_GUID ||
                Chunk == 0x7777 || Chunk == 0x7709 || Chunk == 0x7710;
            if (Size > u32(Input->elapsed()) || (!Header && (Chunk < CHUNK_TOOLS_DATA ||
                Chunk >= CHUNK_TOOLS_DATA + OBJCLASS_COUNT || !Scene.GetTool(Chunk - CHUNK_TOOLS_DATA))))
            {
                Unsupported = true;
                break;
            }
            Input->advance(Size);
        }
        FS.r_close(Input);
        if (Unsupported)
        {
            ELog.Msg(mtError, "! Cannot overwrite binary level with unbound tool layers");
            return false;
        }
    }
    SLevelDocument Header = Scene.Document;
    if (!Header.Guid[0] && !Header.Guid[1])
    {
        GUID Id;
        if (FAILED(CoCreateGuid(&Id)))
            return false;
        static_assert(sizeof(Id) == sizeof(Header.Guid));
        memcpy(Header.Guid, &Id, sizeof(Id));
        Header.Owner = xr_string("\\\\") + Core.CompName + "\\" + Core.UserName;
        Header.Created = u64(time(nullptr));
    }
    Header.HasCamera = true;
    Header.HPB = UI->Camera.GetHPB();
    Header.Position = UI->Camera.GetPosition();
    Header.SnapObjects.clear();
    for (auto Object : Scene.m_ESO_SnapObjects)
        Header.SnapObjects.emplace_back(Object->GetName());

    Scene.UndoSave();
    CLevelSave Save;
    CMemoryWriter Main;
    if (Binary)
        Header.Save(Main, Scene.m_LevelOp);
    else
    {
        CInifile Project(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
        Header.SaveLTX(Project, Scene.m_LevelOp);
        Project.save_as(Main);
    }

    const auto Prefix = Folder + "\\";
    for (auto It = Scene.FirstTool(); It != Scene.LastTool(); ++It)
    {
        auto Tool = It->second;
        if (It->first == OBJCLASS_DUMMY || !Tool)
            continue;
        if (!Tool->IsEnabled() || !Tool->IsEditable())
        {
            if (!SameFile || Binary || Tool->IsChanged())
            {
                ELog.Msg(mtError, "! Cannot save unavailable layer: %s", Tool->ClassName());
                return false;
            }
            continue;
        }
        if (Binary)
        {
            // An empty inline layer masks an older external part after deletion.
            if (Tool->IsNeedSave() || FS.exist((Prefix + Tool->ClassName() + ".part").c_str()))
            {
                Main.open_chunk(CHUNK_TOOLS_DATA + It->first);
                Tool->SaveStream(Main);
                Main.close_chunk();
            }
            continue;
        }
        const auto Part = Prefix + Tool->ClassName() + ".part";
        if (Tool->can_use_inifile())
        {
            int Count = LevelPartCount(*Tool);
            // Preserve source fragments even when their last object was deleted.
            if (!Scene.FileName.empty())
            {
                const auto Base = Scene.FileName.substr(0, Scene.FileName.find_last_of('.')) + "\\" + Tool->ClassName() + ".part";
                string32 Suffix;
                for (int Index = 1; ; ++Index)
                {
                    xr_sprintf(Suffix, "%d", Index);
                    if (!FS.exist((Base + Suffix).c_str()))
                        break;
                    Count = _max(Count, Index + 1);
                }
            }
            SaveToolLTX(Save, *Tool, Header, Part, Count);
        }
        else
        {
            auto& File = Save.Add(Part);
            File.open_chunk(CHUNK_TOOLS_GUID);
            File.w(Header.Guid, sizeof(Header.Guid));
            File.close_chunk();
            File.open_chunk(CHUNK_TOOLS_DATA + It->first);
            Tool->SaveStream(File);
            File.close_chunk();
        }
    }

    // Add the main file last so the layer files are flushed before it.
    Save.Add(Level).w(Main.pointer(), Main.size());
    const bool Created = !Binary && CreateDirectoryA(Folder.c_str(), nullptr);
    if (!Binary && !Created && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    if (!Save.Commit())
    {
        if (Created)
            RemoveDirectoryA(Folder.c_str());
        return false;
    }
    FS.rescan_path(Root.c_str(), FALSE);
    if (!Binary)
        FS.rescan_path(Prefix.c_str(), FALSE);
    if (Internal)
        return true;
    Scene.Document = std::move(Header);
    Scene.FileName = m_LastFileName = Level;
    Scene.SavedOptions = Scene.m_LevelOp;
    Scene.History.MarkSaved();
    Scene.VisitHistoryLayers([](auto& Layer) { Layer.MarkSaved(); return true; });
    for (const auto& Part : Scene.SavedParts)
        Scene.MarkPartSaved(Part.first.c_str());
    Scene.UpdateDirty();
    for (auto It = Scene.FirstTool(); It != Scene.LastTool(); ++It)
        if (It->second)
            It->second->SetChanged(FALSE);
    return true;
}
