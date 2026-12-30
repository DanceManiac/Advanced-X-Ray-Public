//----------------------------------------------------
// file: FileSystem.cpp
//----------------------------------------------------

#include "stdafx.h"
#pragma hdrstop

#include "cderr.h"
#include "commdlg.h"
#include "vfw.h"
#include "FileDialogFilter.h"

EFS_Utils*	xr_EFS	= NULL;
//----------------------------------------------------
EFS_Utils::EFS_Utils( )
{
}

EFS_Utils::~EFS_Utils()
{
}

xr_string	EFS_Utils::ExtractFileName(LPCSTR src)
{
	string_path name;
	_splitpath	(src,0,0,name,0);
    return xr_string(name);
}

xr_string	EFS_Utils::ExtractFileExt(LPCSTR src)
{
	string_path ext;
	_splitpath	(src,0,0,0,ext);
    return xr_string(ext);
}

xr_string	EFS_Utils::ExtractFilePath(LPCSTR src)
{
	string_path drive,dir;
	_splitpath	(src,drive,dir,0,0);
    return xr_string(drive)+dir;
}

xr_string	EFS_Utils::ExcludeBasePath(LPCSTR full_path, LPCSTR excl_path)
{
    LPCSTR sub		= strstr(full_path,excl_path);
	if (0!=sub) 	return xr_string(sub+xr_strlen(excl_path));
	else	   		return xr_string(full_path);
}

xr_string	EFS_Utils::ChangeFileExt(LPCSTR src, LPCSTR ext)
{
	xr_string	tmp;
	LPSTR src_ext	= strext(src);
    if (src_ext){
	    size_t		ext_pos	= src_ext-src;
        tmp.assign	(src,0,ext_pos);
    }else{
        tmp			= src;
    }
    tmp				+= ext;
    return tmp;
}

xr_string	EFS_Utils::ChangeFileExt(const xr_string& src, LPCSTR ext)
{
	return ChangeFileExt(src.c_str(),ext);
}

//----------------------------------------------------
//------------------------------------------------------------------------------
// start_flt_ext = -1-all 0..n-indices
//------------------------------------------------------------------------------
  
// Vista uses this hook for old-style save dialog
UINT_PTR CALLBACK OFNHookProcOldStyle(HWND , UINT , WPARAM , LPARAM )
{
	// let default hook work on this message
	return 0;
}

bool EFS_Utils::GetOpenNameInternal( LPCSTR initial,  LPSTR buffer, int sz_buf, bool bMulti, LPCSTR offset, int start_flt_ext )
{
	VERIFY				(buffer&&(sz_buf>0));
	FS_Path& P			= *FS.get_path(initial);
	std::string Filter, Extension;
	const DWORD FilterIndex = MakeFilter(Filter, Extension, P.m_FilterCaption, P.m_DefExt, start_flt_ext);
	OPENFILENAME 		ofn;
	Memory.mem_fill		( &ofn, 0, sizeof(ofn) );

    if (xr_strlen(buffer))
    {
        string_path		dr;
        if (!(buffer[0]=='\\' && buffer[1]=='\\')){ // if !network
            _splitpath		(buffer,dr,0,0,0);

            if (0==dr[0])
            {
                string_path		bb;
            	P._update		(bb, buffer);
                xr_strcpy		(buffer, sz_buf, bb);
             }
        }
    }
    ofn.lStructSize		= sizeof(OPENFILENAME);
	ofn.hwndOwner 		= GetForegroundWindow();
	ofn.lpstrDefExt 	= Extension.empty() ? nullptr : Extension.c_str();
	ofn.lpstrFile 		= buffer;
	ofn.nMaxFile 		= sz_buf;
	ofn.lpstrFilter 	= Filter.c_str();
	ofn.nFilterIndex 	= FilterIndex;
    ofn.lpstrTitle              = "Open a File";
    string512 path; 
	xr_strcpy				(path,(offset&&offset[0])?offset:P.m_Path);
	ofn.lpstrInitialDir = path;
	ofn.Flags =         OFN_PATHMUSTEXIST	|
                        OFN_FILEMUSTEXIST	|
                        OFN_HIDEREADONLY	|
                        OFN_FILEMUSTEXIST	|
                        OFN_NOCHANGEDIR		|
                        (bMulti?OFN_ALLOWMULTISELECT|OFN_EXPLORER:0);
                        
    ofn.FlagsEx			= OFN_EX_NOPLACESBAR;
  
/*
	unsigned int	dwVersion = GetVersion();
	unsigned int	dwWindowsMajorVersion =  (DWORD)(LOBYTE(LOWORD(dwVersion)));
	if ( dwWindowsMajorVersion == 6 )
	{
	     	ofn.Flags |= OFN_ENABLEHOOK;
  	     	ofn.lpfnHook = OFNHookProcOldStyle;
	}
*/

	bool bRes 			= !!GetOpenFileName( &ofn );
    if (!bRes)
    {
	    u32 err 		= CommDlgExtendedError();
	    switch(err)
        {
        	case FNERR_BUFFERTOOSMALL:
            	Log("Too many files selected.");
            break;
        }
	}
    if (bRes && bMulti && !ExpandFileSelection(buffer, sz_buf, ofn.nFileOffset))
    {
        Log("File selection exceeds EFS path list capacity.");
        return false;
    }
    if (bRes)
        strlwr(buffer);
    return 				bRes;
}

bool EFS_Utils::GetSaveName( LPCSTR initial, string_path& buffer, LPCSTR offset, int start_flt_ext )
{
//	unsigned int	dwVersion = GetVersion();
//	unsigned int	dwWindowsMajorVersion =  (DWORD)(LOBYTE(LOWORD(dwVersion)));

	FS_Path& P			= *FS.get_path(initial);
	std::string Filter, Extension;
	const DWORD FilterIndex = MakeFilter(Filter, Extension, P.m_FilterCaption, P.m_DefExt, start_flt_ext);
	OPENFILENAME ofn;
	Memory.mem_fill		( &ofn, 0, sizeof(ofn) );
    if (xr_strlen(buffer)){ 
        string_path		dr;
        if (!(buffer[0]=='\\' && buffer[1]=='\\')){ // if !network
            _splitpath		(buffer,dr,0,0,0);
            if (0==dr[0])	P._update(buffer,buffer); 
        }
    }
	ofn.hwndOwner 		= GetForegroundWindow();
	ofn.lpstrDefExt 	= Extension.empty() ? nullptr : Extension.c_str();
	ofn.lpstrFile 		= buffer;
	ofn.lpstrFilter 	= Filter.c_str();
	ofn.lStructSize 	= sizeof(ofn);
	ofn.nMaxFile 		= sizeof(buffer);
	ofn.nFilterIndex 	= FilterIndex;
    ofn.lpstrTitle      = "Save a File";
    string512 path; xr_strcpy(path,(offset&&offset[0])?offset:P.m_Path);
	ofn.lpstrInitialDir = path;
	ofn.Flags 			= OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
        ofn.FlagsEx			= OFN_EX_NOPLACESBAR;

/*
	if ( dwWindowsMajorVersion == 6 )
	{
		ofn.Flags |= OFN_ENABLEHOOK;
		ofn.lpfnHook = OFNHookProcOldStyle;
	}
*/

	bool bRes = !!GetSaveFileName( &ofn );
    if (!bRes){
	    u32 err = CommDlgExtendedError();
	    switch(err){
        case FNERR_BUFFERTOOSMALL: 	Log("Too many file selected."); break;
        }
	}
    if (bRes)
        strlwr(buffer);
	return bRes;
}
//----------------------------------------------------
LPCSTR EFS_Utils::AppendFolderToName(LPSTR tex_name, u32 const tex_name_size, int depth, BOOL full_name)
{
	string256 _fn;
	xr_strcpy(tex_name,tex_name_size,AppendFolderToName(tex_name, _fn, sizeof(_fn), depth, full_name));
	return tex_name;
}

LPCSTR EFS_Utils::AppendFolderToName(LPCSTR src_name, LPSTR dest_name, u32 const dest_name_size, int depth, BOOL full_name)
{
	shared_str tmp = src_name;
    LPCSTR s 	= src_name;
    LPSTR d 	= dest_name;
    int sv_depth= depth;
	for (; *s&&depth; s++, d++){
		if (*s=='_'){depth--; *d='\\';}else{*d=*s;}
	}
	if (full_name){
		*d			= 0;
		if (depth<sv_depth)	xr_strcat(dest_name,dest_name_size,*tmp);
	}else{
		for (; *s; s++, d++) *d=*s;
		*d			= 0;
	}
    return dest_name;
}

LPCSTR EFS_Utils::GenerateName(LPCSTR base_path, LPCSTR base_name, LPCSTR def_ext, LPSTR out_name, u32 const out_name_size)
{
    int cnt = 0;
	string_path fn;
    if (base_name)	
		strconcat		(sizeof(fn), fn, base_path,base_name,def_ext);
	else 			
		xr_sprintf		(fn, sizeof(fn), "%s%02d%s",base_path,cnt++,def_ext);

	while (FS.exist(fn))
	    if (base_name)	
			xr_sprintf	(fn, sizeof(fn),"%s%s%02d%s",base_path,base_name,cnt++,def_ext);
        else 			
			xr_sprintf	(fn, sizeof(fn), "%s%02d%s",base_path,cnt++,def_ext);
    xr_strcpy(out_name,out_name_size,fn);
	return out_name;
}

//#endif
