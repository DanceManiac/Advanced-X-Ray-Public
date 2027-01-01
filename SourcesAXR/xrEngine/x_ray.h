#ifndef __X_RAY_H__
#define __X_RAY_H__

// refs
class ENGINE_API CGameFont;

class ILoadingScreen;

// definition
class ENGINE_API CApplication	:
	public pureFrame,
	public IEventReceiver
{
public:
	// levels
	struct					sLevelInfo
	{
		char*				folder;
		char*				name;
	};

private:
	ILoadingScreen* loadingScreen;

	int		max_load_stage;

	int						load_stage;

	u32						ll_dwReference;
private:
	EVENT					eQuit;
	EVENT					eStart;
	EVENT					eStartLoad;
	EVENT					eDisconnect;
	EVENT					eConsole;
	EVENT					eStartMPDemo;

	void					Level_Append		(LPCSTR lname);
public:
	CGameFont*				pFontSystem;

	// Levels
	xr_vector<sLevelInfo>	Levels;
	u32						Level_Current;
	void					Level_Scan			();
	bool                    BeginSDKLevelPlay(LPCSTR Library, bool StandaloneGraph);
	int						Level_ID			(LPCSTR name, LPCSTR ver, bool bSet);
	void					Level_Set			(u32 ID);
	void					LoadAllArchives		();
	CInifile*				GetArchiveHeader	(LPCSTR name, LPCSTR ver);

	// Loading
	void					LoadBegin			();
	void					LoadEnd				();
	void					LoadTitleInt		(LPCSTR str1, LPCSTR str2, LPCSTR str3);
	void					LoadStage			();
	void					LoadSwitch			();
	void					LoadDraw			();
	void					LoadForceFinish		();
	void					SetLoadStageTitle	(const char* ls_title);

	virtual	void			OnEvent				(EVENT E, u64 P1, u64 P2);

	// Other
							CApplication		();
	virtual					~CApplication		();

	virtual void	_BCL	OnFrame				();
			void			load_draw_internal	();
			void			SetLoadingScreen	(ILoadingScreen* newScreen);
			void			DestroyLoadingScreen();
};

extern ENGINE_API	CApplication*	pApp;
extern ENGINE_API	std::string ToUTF8			(const char* str);
ENGINE_API extern bool bDeveloperMode;
ENGINE_API extern bool bWinterMode;
ENGINE_API extern bool bDofWeather;
ENGINE_API extern bool bLowlandFogWeather;
ENGINE_API extern bool bWeatherColorGrading;
ENGINE_API extern bool bWeatherTonemap;
ENGINE_API extern bool bWeatherSunLumscale;
ENGINE_API extern float bWeatherWindInfluenceKoef;
ENGINE_API extern float fHUDFov;
ENGINE_API extern Fvector4 ps_ssfx_wpn_dof_1;
ENGINE_API extern float ps_ssfx_wpn_dof_2;

//Rain
ENGINE_API extern int	rain_max_desired_items;
ENGINE_API extern float rain_source_radius;
ENGINE_API extern float rain_source_offset;
ENGINE_API extern float rain_max_distance_koef;
ENGINE_API extern float rain_particles_time;
ENGINE_API extern int	rain_max_particles;
ENGINE_API extern int	rain_particles_cache;

//For Cubemap screenshots
ENGINE_API extern bool	m_bCubemapScreenshotInProcess;

#endif //__XR_BASE_H__
