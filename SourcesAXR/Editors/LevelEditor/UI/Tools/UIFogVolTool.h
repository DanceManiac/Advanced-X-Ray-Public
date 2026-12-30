// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIFogVolTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class ESceneFogVolumeTool;
class UIFogVolTool: public UIToolCustom
{
public:
    UIFogVolTool();
    virtual ~UIFogVolTool();
    virtual void         Draw();
    ESceneFogVolumeTool* ParentTools;
};
