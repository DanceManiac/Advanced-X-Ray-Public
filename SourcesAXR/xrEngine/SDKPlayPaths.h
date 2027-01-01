#pragma once

inline LPCSTR SDKGameGraphAlias()
{
	return FS.path_exist("$sdk_play_graph$") ? "$sdk_play_graph$" : "$game_data$";
}

inline bool MountSDKPlayGraph(LPCSTR Root)
{
	string_path Graph;
	strconcat(sizeof(Graph), Graph, Root, "game.graph");
	WIN32_FILE_ATTRIBUTE_DATA Info = {};
	if (!GetFileAttributesExA(Graph, GetFileExInfoStandard, &Info) ||
		(Info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (!Info.nFileSizeLow && !Info.nFileSizeHigh))
		return false;
	if (FS.path_exist("$sdk_play_graph$"))
	{
		auto Entry = FS.get_path("$sdk_play_graph$");
		Entry->_set("");
		Entry->_set_root(Root);
		FS.rescan_path(Entry->m_Path, FALSE);
	}
	else
		FS.append_path("$sdk_play_graph$", Root, "", FALSE);
	return true;
}

// Redirect compiled level data only for an explicit editor play request.
// Keep game archives, config and resources on the original AXR profile.
inline bool MountSDKPlayData(LPCSTR Directory, bool StandaloneGraph)
{
	string_path Root;
	if (!Directory || !*Directory || !_fullpath(Root, Directory, sizeof(Root)) ||
		xr_strlen(Root) + 64 >= sizeof(Root))
		return false;
	if (Root[xr_strlen(Root) - 1] != '\\')
		xr_strcat(Root, "\\");
	string_path Levels, Spawns, Spawn;
	strconcat(sizeof(Levels), Levels, Root, "levels\\");
	strconcat(sizeof(Spawns), Spawns, Root, "spawns\\");
	strconcat(sizeof(Spawn), Spawn, Spawns, "editor.spawn");
	if (!FS.path_exist("$game_levels$") || !FS.path_exist("$level$") || !FS.path_exist("$game_spawn$") ||
		GetFileAttributesA(Levels) == INVALID_FILE_ATTRIBUTES || GetFileAttributesA(Spawn) == INVALID_FILE_ATTRIBUTES)
		return false;
	if (StandaloneGraph && !MountSDKPlayGraph(Root))
		return false;
	auto SetPath = [](LPCSTR Alias, LPCSTR Path)
	{
		auto Entry = FS.get_path(Alias);
		Entry->_set("");
		Entry->_set_root(Path);
	};
	SetPath("$game_levels$", Levels);
	SetPath("$level$", Levels);
	SetPath("$game_spawn$", Spawns);
	FS.rescan_path(FS.get_path("$game_levels$")->m_Path, TRUE);
	FS.rescan_path(FS.get_path("$game_spawn$")->m_Path, TRUE);
	return true;
}
