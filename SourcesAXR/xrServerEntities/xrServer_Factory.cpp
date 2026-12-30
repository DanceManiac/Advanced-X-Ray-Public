////////////////////////////////////////////////////////////////////////////
//	Module 		: xrServer_Factory.cpp
//	Created 	: 19.09.2002
//  Modified 	: 04.06.2003
//	Author		: Oles Shyshkovtsov, Alexander Maksimchuk, Victor Reutskiy and Dmitriy Iassenev
//	Description : Server objects factory
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "object_factory.h"

CSE_Abstract *F_entity_Create	(LPCSTR section)
{
	return			(object_factory().server_object(pSettings->r_clsid(section,"class"),section));
}

#if defined(XRGAME_EXPORTS) && defined(_WIN64)
#include "xrServer_Objects_ALife.h"
#include "xrServer_Objects_ALife_All.h"
#include "character_info.h"
#include "ai_space.h"
#include "script_engine.h"
#include <luabind/luabind.hpp>
#include "xrServer_Objects_Alife_Smartcovers.h"
#define XR_SDK_ENTITY_EDITION 3
#define XR_SDK_CLIMABLE_MATERIAL
#include "../Include/xrSDKEntity.inl"
#undef XR_SDK_ENTITY_EDITION
#undef XR_SDK_CLIMABLE_MATERIAL
#endif
