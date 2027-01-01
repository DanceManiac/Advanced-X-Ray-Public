// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/SceneIO.cpp and scene.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Tools/Base/ESceneCustomOTools.h"
#include "../Editor/Entry/CustomObject.h"
#include "../../../xrEngine/device.h"
#include "Scene.h"

static constexpr u32 CURRENT_FILE_VERSION = 5;
static constexpr u32 CHUNK_VERSION = 0x9df3;
static constexpr u32 CHUNK_OBJECT_LIST = 0x7708;
static constexpr u32 CHUNK_TOOLS_DATA = 0x8000;

int EScene::MultiRenameObjects()
{
    int cnt = 0;

    if (LTools->GetTarget() == OBJCLASS_DUMMY)
    {
        SceneToolsMapPairIt t_it  = m_SceneTools.begin();
        SceneToolsMapPairIt t_end = m_SceneTools.end();
        for (; t_it != t_end; t_it++)
        {
            ESceneCustomOTool* ot = dynamic_cast<ESceneCustomOTool*>(t_it->second);
            if (ot && ot->IsEditable() && (t_it->first != OBJCLASS_DUMMY))
                cnt += ot->MultiRenameObjects();
        }
    }
    else
    {
        ESceneCustomOTool* ot = GetOTool(LTools->GetTarget());
        if (ot && ot->IsEditable())
            cnt += ot->MultiRenameObjects();
    }
    return cnt;
}

bool EScene::SaveSelection(ObjClassID ClassFilter, IWriter& File)
{
    File.open_chunk(CHUNK_VERSION);
    File.w_u32(CURRENT_FILE_VERSION);
    File.close_chunk();

    CMemoryWriter Cache;
    bool Saved = false;
    for (auto& Entry : m_SceneTools)
    {
        ESceneToolBase* Tool = Entry.second;
        if (!Tool || !Tool->IsEnabled() || !Tool->IsNeedSave())
            continue;
        if (ClassFilter != OBJCLASS_DUMMY && ClassFilter != Entry.first)
            continue;
        // Non-object tools serialize a whole layer. Never include an unrelated layer.
        if (!Tool->SelectionCount(true))
            continue;
        Tool->SaveSelection(Cache);
        if (!Cache.size())
            return false;
        File.w_chunk(CHUNK_TOOLS_DATA + Entry.first, Cache.pointer(), Cache.size());
        Cache.clear();
        Saved = true;
    }
    return Saved;
}

bool EScene::SaveSelection(ObjClassID ClassFilter, LPCSTR Name)
{
    CMemoryWriter Data;
    if (!SaveSelection(ClassFilter, Data))
        return false;
    IWriter* File = FS.w_open(Name);
    if (!File)
        return false;
    File->w(Data.pointer(), Data.size());
    const bool Saved = File->valid();
    FS.w_close(File);
    return Saved;
}

bool EScene::OnLoadSelectionAppendObject(CCustomObject* obj)
{
    string256 buf;
    GenObjectName(obj->FClassID, buf, obj->GetName());
    obj->SetName(buf);
    AppendObject(obj, false);
    obj->Select(true);
    return true;
}

bool EScene::LoadSelection(IReader& File)
{
    if (locked() || File.find_chunk(CHUNK_VERSION) != sizeof(u32) || File.r_u32() != CURRENT_FILE_VERSION)
        return false;

    bool Loaded = false;
    bool Success = true;
    if (File.find_chunk(CHUNK_OBJECT_LIST))
    {
        SelectObjects(false, OBJCLASS_DUMMY);
        Loaded = true;
        Success = ReadObjectsStream(File, CHUNK_OBJECT_LIST, TAppendObject(this, &EScene::OnLoadSelectionAppendObject), nullptr);
    }

    for (auto& Entry : m_SceneTools)
    {
        ESceneToolBase* Tool = Entry.second;
        if (!Tool || !Tool->IsEnabled() || !Tool->IsEditable())
            continue;
        if (IReader* Part = File.open_chunk(CHUNK_TOOLS_DATA + Entry.first))
        {
            if (!Loaded)
                SelectObjects(false, OBJCLASS_DUMMY);
            Loaded = true;
            if (!Tool->LoadSelection(*Part))
                Success = false;
            Part->close();
        }
    }
    if (Loaded)
    {
        SynchronizeObjects();
        UndoSave();
    }
    return Loaded && Success;
}

bool EScene::LoadSelection(LPCSTR Name)
{
    string_path Path;
    xr_strcpy(Path, Name);
    IReader* File = FS.r_open(xr_strlwr(Path));
    if (!File)
        return false;
    const bool Loaded = LoadSelection(*File);
    FS.r_close(File);
    return Loaded;
}

bool EScene::DuplicateSelection(ObjClassID ClassFilter)
{
    CMemoryWriter Data;
    if (!SaveSelection(ClassFilter, Data))
        return false;
    IReader Reader(Data.pointer(), Data.size());
    return LoadSelection(Reader);
}

// The donor clipboard stored a temporary filename. Transfer the same selection
// stream directly, prefixed with its byte count (GlobalSize includes padding).
static UINT SceneClipFormat()
{
    return RegisterClipboardFormatA("CF_XRAY_CLASS_LIST_STREAM");
}

bool EScene::CopySelection(ObjClassID ClassFilter)
{
    CMemoryWriter Data;
    const UINT Format = SceneClipFormat();
    if (!Format || !SaveSelection(ClassFilter, Data))
        return false;
    const u32 Size = Data.size();
    HGLOBAL Memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(Size) + Size);
    if (!Memory)
        return false;
    if (u32* Header = static_cast<u32*>(GlobalLock(Memory)))
    {
        *Header = Size;
        CopyMemory(Header + 1, Data.pointer(), Size);
        GlobalUnlock(Memory);
        if (OpenClipboard(Device.m_hWnd))
        {
            const bool Copied = EmptyClipboard() && SetClipboardData(Format, Memory);
            CloseClipboard();
            if (Copied)
                return true;
        }
    }
    GlobalFree(Memory);
    ELog.DlgMsg(mtError, "! Failed to copy selection");
    return false;
}

bool EScene::PasteSelection()
{
    const UINT Format = SceneClipFormat();
    if (!Format || !OpenClipboard(Device.m_hWnd))
        return false;

    CMemoryWriter Data;
    if (HGLOBAL Memory = GetClipboardData(Format))
    {
        const SIZE_T Capacity = GlobalSize(Memory);
        if (const u32* Header = static_cast<const u32*>(GlobalLock(Memory)))
        {
            if (Capacity >= sizeof(u32) && *Header <= Capacity - sizeof(u32) && *Header <= INT_MAX)
                Data.w(Header + 1, *Header);
            GlobalUnlock(Memory);
        }
    }
    CloseClipboard();
    if (Data.size() < 3 * sizeof(u32))
        return false;
    IReader Reader(Data.pointer(), Data.size());
    return LoadSelection(Reader);
}

bool EScene::CutSelection(ObjClassID ClassFilter)
{
    if (!CopySelection(ClassFilter))
        return false;
    RemoveSelection(ClassFilter);
    UndoSave();
    return true;
}
