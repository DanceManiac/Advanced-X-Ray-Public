#pragma once
#include "../../xrECore/Editor/UI_ToolsCustom.h"
#include <iosfwd>

bool LoadXrAICompilerError(std::istream& File, CToolCustom::SDebugDraw& Draw);
bool LoadCompilerError(IReader& File, CToolCustom::SDebugDraw& Draw);
void SaveCompilerError(IWriter& File, const CToolCustom::SDebugDraw& Draw);
