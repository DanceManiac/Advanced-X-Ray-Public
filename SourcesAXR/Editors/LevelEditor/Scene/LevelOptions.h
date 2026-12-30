// Roman-n/HybridXRay e9e52c53, LevelEditor/Engine/communicate.h and Editor/Scene/scene.h
#pragma once
#include "../../../xrCore/xrCore.h"
#pragma push_macro("_EDITOR")
#undef _EDITOR
#include "../../../xrEngine/xrLevel.h"
#pragma pop_macro("_EDITOR")
#include "../../../xrServerEntities/gametype_chooser.h"

#pragma pack(push, 4)
struct b_params
{
	// Normals & optimization
	float		m_sm_angle;				// normal smooth angle		- 89.0
	float		m_weld_distance;		// by default 0.005f		- 5mm

	// Light maps
	float		m_lm_pixels_per_meter;	// LM - by default: 4 ppm
	u32			m_lm_jitter_samples;	// 1/4/9 - by default		- 4
	u32			m_lm_rms_zero;			// RMS - after what the lightmap will be shrinked to ZERO pixels
	u32			m_lm_rms;				// RMS - shrink and recalc

    // build quality
	u16			m_quality;
	u16			u_reserved;

	// Progressive
	float		f_reserved[6];

    void SaveLTX(CInifile& ini)
    {
    	LPCSTR section 	= "build_params";
    	ini.w_float		(section,"smooth_angle",m_sm_angle);
    	ini.w_float		(section,"weld_distance",m_weld_distance);
    	ini.w_float		(section,"light_pixel_per_meter",m_lm_pixels_per_meter);
    	ini.w_u32		(section,"light_jitter_samples",m_lm_jitter_samples);
    	ini.w_u32		(section,"light_rms_zero",m_lm_rms_zero);
    	ini.w_u32		(section,"light_rms",m_lm_rms);
    	ini.w_u16		(section,"light_quality",m_quality);
    	ini.w_u16		(section,"light_quality_reserved",u_reserved);
        for(u32 i=0; i<6; ++i)
        {
        	string128	buff;
            xr_sprintf	(buff, "reserved_%d",i);
            ini.w_float	(section, buff, f_reserved[i]);
        }
    }
    void LoadLTX(CInifile& ini)
    {
    	LPCSTR section 			= "build_params";
    	m_sm_angle				= ini.r_float		(section,"smooth_angle");
    	m_weld_distance			= ini.r_float		(section,"weld_distance");
    	m_lm_pixels_per_meter 	= ini.r_float		(section,"light_pixel_per_meter");
    	m_lm_jitter_samples		= ini.r_u32			(section,"light_jitter_samples");
    	m_lm_rms_zero			= ini.r_u32			(section,"light_rms_zero");
    	m_lm_rms				= ini.r_u32			(section,"light_rms");
    	m_quality				= ini.r_u16			(section,"light_quality");
    	u_reserved				= ini.r_u16			(section,"light_quality_reserved");
        for(u32 i=0; i<6; ++i)
        {
        	string128		buff;
            xr_sprintf		(buff, sizeof(buff), "reserved_%d",i);
            f_reserved[i]	= ini.r_float	(section,buff);
        }
    }

    void        Init					()
	{
        // Normals & optimization
        m_sm_angle              = 75.f;
        m_weld_distance         = 0.005f;

        // Light maps
		m_lm_rms_zero			= 4;
		m_lm_rms				= 4;

        setHighQuality			();
	}
	void		setDraftQuality()
	{
    	m_quality				= ebqDraft;
		m_lm_pixels_per_meter	= 0.1f;
		m_lm_jitter_samples		= 1;
	}
	void		setHighQuality()
	{
    	m_quality				= ebqHigh;
		m_lm_pixels_per_meter	= 10;
		m_lm_jitter_samples		= 9;
	}
};
#pragma pack(pop)
static_assert(sizeof(b_params) == 52);

struct st_LevelOptions
{
    shared_str      m_FNLevelPath;
    shared_str      m_LevelPrefix;
    shared_str      m_BOPText;
    shared_str      m_map_version;

    u8              m_LightHemiQuality;
    u8              m_LightSunQuality;
    float           m_LightSunDispersion;

    b_params        m_BuildParams = {};

    GameTypeChooser m_mapUsage;
    st_LevelOptions();

    void SetCustomQuality();
    void SetDraftQuality();
    void SetHighQuality();

    void Save(IWriter&);
    void SaveLTX(CInifile&);

    bool Read(IReader&);
    bool ReadLTX(CInifile&);
    void Reset();
    bool operator==(const st_LevelOptions& Other) const;
    void SaveHistory(IWriter& Data) const;
    void ReadHistory(IReader& Data);
};
