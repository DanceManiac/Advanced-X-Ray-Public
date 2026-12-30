#include "../../xrCore/xrCore.h"
#include "../../Layers/xrAPI/xrGameManager.h"
#include "SDKProject.h"

// Source paths from HybridXRay e9e52c53 fs.ltx, fs_cs.ltx and fs_soc.ltx.
// AXR reserves $textures$ for game textures in Clear Sky and Call of Pripyat.
bool SDKProject::Mount(const char* ProjectDirectory)
{
    if (!xr_FS || !ProjectDirectory || !*ProjectDirectory || !FS.path_exist("$game_data$") ||
        !FS.path_exist("$app_data_root$") || !FS.path_exist("$game_config$") || !FS.path_exist("$game_levels$"))
        return false;

    LPCSTR Source, GameData;
    switch (xrGameManager::GetPath())
    {
    case EGamePath::COP_1602:
        Source = "rawdata\\";
        GameData = "gamedata\\";
        break;
    case EGamePath::CS_1510:
        Source = "rawdata_cs\\";
        GameData = "gamedata_cs\\";
        break;
    case EGamePath::SHOC_10006:
        Source = "rawdata_soc\\";
        GameData = "gamedata_soc\\";
        break;
    default:
        return false;
    }

    string_path Root;
    if (!_fullpath(Root, ProjectDirectory, sizeof(Root)) || xr_strlen(Root) + 48 >= sizeof(Root))
        return false;
    if (Root[xr_strlen(Root) - 1] != '\\')
        xr_strcat(Root, "\\");
    string_path Data;
    strconcat(sizeof(Data), Data, Root, Source);
    const DWORD Attributes = GetFileAttributesA(Data);
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        // HybridXRay ships the CS libraries without rawdata_cs. A project
        // can start with its library only. Keep its own source paths.
        const DWORD Error = GetLastError();
        if (Error != ERROR_FILE_NOT_FOUND && Error != ERROR_PATH_NOT_FOUND)
            return false;
        for (LPCSTR Name : { "gamemtl.xr", "shaders.xr", "shaders_xrlc.xr", "particles.xr" })
        {
            string_path Library;
            strconcat(sizeof(Library), Library, Root, GameData, Name);
            const DWORD File = GetFileAttributesA(Library);
            if (File == INVALID_FILE_ATTRIBUTES || (File & FILE_ATTRIBUTE_DIRECTORY))
                return false;
        }
        Msg("* SDK project %s has libraries only, source directory %s is absent", Root, Source);
    }
    else if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;

    string_path Local;
    LPCSTR UserData = FS.get_path("$app_data_root$")->m_Path;
    if (!UserData || !*UserData || xr_strlen(UserData) + 64 >= sizeof(Local))
        return false;
    strconcat(sizeof(Local), Local, UserData, "sdk\\", GameData);

    string_path Compiled;
    strconcat(sizeof(Compiled), Compiled, Root, GameData);
    struct MountPoint
    {
        LPCSTR Name;
        LPCSTR Base;
        LPCSTR Folder;
        BOOL Recurse;
        LPCSTR Filter;
        LPCSTR Caption;
    };
    const MountPoint Paths[] =
    {
        {"$sdk_root$", Root, "", FALSE},
        {"$sdk_library$", Root, GameData, FALSE},
        {"$sdk_configs$", Compiled, xrGameManager::GetGame() == EGame::SHOC ? "config\\" : "configs\\", FALSE},
        {"$sdk_meshes$", Compiled, "meshes\\", TRUE, "*.ogf;*.omf", "Game Object files"},
        {"$sdk_anims$", Compiled, "anims\\", TRUE, "*.anm", "Object animations"},
        {"$sdk_levels$", Compiled, "levels\\", FALSE},
        {"$sdk_game_textures$", Compiled, "textures\\", TRUE, "*.dds"},
        {"$sdk_editor_textures$", Root, "gamedata\\textures\\ed\\", TRUE, "*.dds"},
        {"$sdk_sounds$", Compiled, "sounds\\", TRUE, "*.ogg"},
        {"$local_root$", Local, "", FALSE},
        {"$server_data_root$", Root, Source, FALSE},
        {"$server_backup$", Data, "backup\\", FALSE},
        {"$maps$", Data, "levels\\", TRUE, "*.level", "XRay levels"},
        {"$objects$", Data, "objects\\", TRUE, "*.object;*.lwo", "XRay objects"},
        {"$clips$", Data, "objects\\", FALSE, "*.clip", "Object clips"},
        {"$groups$", Data, "groups\\", TRUE, "*.group", "XRay groups"},
        {"$sounds$", Data, "sounds\\", TRUE, "*.wav", "Wave files"},
        {"$sdk_textures$", Data, "textures\\", TRUE},
        {"$game_particles$", Data, "particles\\", TRUE},
        {"$import$", Root, "import\\", TRUE, "*.object;*.lwo;*.txt;*.xr;*.wav;*.obj;*.ltx;*.cpp", "Files"},
        {"$detail_objects$", Root, "import\\", FALSE, "*.dti", "Detail indices"},
        {"$omotion$", Root, "import\\", FALSE, "*.anm", "Object animation files"},
        {"$omotions$", Root, "import\\", FALSE, "*.anms", "Object animation list files"},
        {"$smotion$", Root, "import\\", FALSE, "*.skl;*.skls", "Skeleton motion files"},
        {"$sbones$", Root, "import\\", FALSE, "*.bones", "Skeleton bone data files"}
    };

    // A process owns one project. Never rebind a live document to another root.
    for (const auto& Entry : Paths)
    {
        if (!FS.path_exist(Entry.Name))
            continue;
        string_path Expected;
        strconcat(sizeof(Expected), Expected, Entry.Base, Entry.Folder);
        if (stricmp(Expected, FS.get_path(Entry.Name)->m_Path))
            return false;
    }
    for (const auto& Entry : Paths)
    {
        if (FS.path_exist(Entry.Name))
            continue;
        auto Path = FS.append_path(Entry.Name, Entry.Base, Entry.Folder, Entry.Recurse);
        if (Entry.Filter)
            Path->m_DefExt = xr_strdup(Entry.Filter);
        if (Entry.Caption)
            Path->m_FilterCaption = xr_strdup(Entry.Caption);
    }
    return true;
}
