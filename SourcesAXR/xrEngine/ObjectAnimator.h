#ifndef ObjectAnimatorH
#define ObjectAnimatorH
#pragma once

#include "motion.h"

// A level-local motion has the same precedence in the game and the SDK.
inline bool FindObjectMotionFile(string_path& Path, LPCSTR Name)
{
	return FS.exist(Path, "$level$", Name) ||
		(FS.path_exist("$sdk_anims$") && FS.exist(Path, "$sdk_anims$", Name)) ||
		FS.exist(Path, "$game_anims$", Name);
}

// refs
class ENGINE_API CObjectAnimator
{
private:
	DEFINE_VECTOR		(COMotion*,MotionVec,MotionIt);
public:
	const SAnimParams&	anim_param() { return m_MParam; }
	bool				bLoop;

    shared_str			m_Name;
    
	Fmatrix				m_XFORM;
    SAnimParams			m_MParam;
	MotionVec			m_Motions;
    float				m_Speed;

    COMotion*			m_Current;
	void				LoadMotions		(LPCSTR fname);
	void				SetActiveMotion	(COMotion* mot);
	COMotion*			FindMotionByName(LPCSTR name);

						CObjectAnimator	();
	virtual				~CObjectAnimator();

	void				Clear			();
	void				Load			(LPCSTR name);
    IC LPCSTR			Name			(){return *m_Name;}
    float&				Speed			(){return m_Speed;}

	COMotion*			Play			(bool bLoop, LPCSTR name=0);
	void				Pause			(bool val){return m_MParam.Pause(val);}
	void				Stop			();
	IC BOOL				IsPlaying		(){return m_MParam.bPlay;}

    IC const Fmatrix&	XFORM			(){return m_XFORM;}
	float				GetLength		();
	// Update
	void				Update			(float dt, float m_fFactorMod = 1.0f);
    void				DrawPath		();
};

#endif //ObjectAnimatorH
