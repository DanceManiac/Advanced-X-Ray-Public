#include "stdafx.h"
#pragma hdrstop

#include "SoundRender_Core.h"
#include "SoundRender_Source.h"
#include "SoundRender_Emitter.h"

// AXR's VFS timestamps are rounded, and the editor preserves the WAV age
// on export. NTFS change time still distinguishes two saves in one second.
static u64 SDKSoundRevision(LPCSTR Name)
{
	if (!FS.path_exist("$sdk_sounds$"))
		return 0;
	string_path Path;
	if (!FS.exist(Path, "$sdk_sounds$", Name, ".ogg"))
		return 0;
	HANDLE File = CreateFileA(Path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (File == INVALID_HANDLE_VALUE)
		return 0;
	FILE_BASIC_INFO Info = {};
	const BOOL Read = GetFileInformationByHandleEx(File, FileBasicInfo, &Info, sizeof(Info));
	CloseHandle(File);
	return Read ? u64(Info.ChangeTime.QuadPart) : 0;
}

CSoundRender_Source*	CSoundRender_Core::i_create_source		(LPCSTR name)
{
	// Search
	string256			id;
	xr_strcpy(id,name)	;
	strlwr				(id);
	if (strext(id))		*strext(id) = 0;
	for (u32 it=0; it<s_sources.size(); it++)		{
		auto Source = s_sources[it];
		if (xr_strcmp(*Source->fname, id) != 0)
			continue;
		const u64 Revision = !i_locked() ? SDKSoundRevision(id) : 0;
		if (Revision && Source->SDKRevision != Revision)
		{
			// Keep ref_sound handles stable. Only the changed clip is stopped.
			for (auto Emitter : s_emitters)
				if (Emitter && Emitter->owner_data && Emitter->source() == Source)
					Emitter->stop(FALSE);
			Source->unload();
			Source->load(id);
			Source->SDKRevision = Revision;
		}
		return Source;
	}

	// Load a _new one
	CSoundRender_Source* S	= xr_new<CSoundRender_Source>	();
	S->load					(id);
	S->SDKRevision = SDKSoundRevision(id);
	s_sources.push_back		(S);
	return S;
}

void CSoundRender_Core::i_create_all_sources()
{
	CTimer T;
	T.Start();

	FS_FileSet flist;
	FS.file_list(flist, "$game_sounds$", FS_ListFiles, "*.ogg");
	for (const FS_File& file : flist)
	{
		string256 id;
		xr_strcpy(id, file.name.c_str());

		xr_strlwr(id);
		if (strext(id))
			*strext(id) = 0;

		CSoundRender_Source* S = new CSoundRender_Source();
		if (!S->load(id, false, false))
		{
			xr_delete(S);
			continue;
		}
		s_sources.push_back(S);
	}

	Msg("Finished creating %d sound sources. Duration: %d ms", flist.size(), T.GetElapsed_ms());
}