#pragma once
#include "../../../xrCore/xrCore.h"

// Build AXR's native curve and motion code locally in the editor target.
// Keep the editor-only declarations out of the game modules and xrCore.
#pragma push_macro("_EDITOR")
#pragma push_macro("ENGINE_API")
#pragma push_macro("ECORE_API")
#undef ENGINE_API
#undef ECORE_API
#define _EDITOR
#define ENGINE_API
#define ECORE_API
#include "../../../xrEngine/envelope.h"
#include "../../../xrEngine/motion.h"
#pragma pop_macro("ECORE_API")
#pragma pop_macro("ENGINE_API")
#pragma pop_macro("_EDITOR")
#if defined(XR_SDK_MOTION)
#ifndef _EDITOR
#define _EDITOR
#endif
#ifndef ENGINE_API
#define ENGINE_API
#endif
#endif
