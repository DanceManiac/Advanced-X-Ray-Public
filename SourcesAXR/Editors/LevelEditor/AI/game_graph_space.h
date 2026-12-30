#pragma once
#include "../../../xrCore/xrCore.h"
#pragma push_macro("_EDITOR")
#undef _EDITOR
#include "../../../xrEngine/xrLevel.h"
#pragma pop_macro("_EDITOR")

// Reuse AXR's writable compiler records, including the exact packed edge and vertex format.
#pragma push_macro("XRGAME_EXPORTS")
#pragma push_macro("AI_COMPILER")
#ifndef XRGAME_EXPORTS
#define XRGAME_EXPORTS
#endif
#ifndef AI_COMPILER
#define AI_COMPILER
#endif
#include "../../../xrServerEntities/game_graph_space.h"
#pragma pop_macro("AI_COMPILER")
#pragma pop_macro("XRGAME_EXPORTS")
