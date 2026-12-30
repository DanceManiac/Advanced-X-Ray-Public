#pragma once

// A level may override a shared mesh. The SDK project contributes its editable
// library before the installed game assets. Normal gameplay has no SDK mount.
inline bool FindLevelMesh(string_path& Path, LPCSTR Name, LPCSTR Extension = "")
{
    return FS.exist(Path, "$level$", Name, Extension) ||
        (FS.path_exist("$sdk_meshes$") && FS.exist(Path, "$sdk_meshes$", Name, Extension)) ||
        FS.exist(Path, "$game_meshes$", Name, Extension);
}
