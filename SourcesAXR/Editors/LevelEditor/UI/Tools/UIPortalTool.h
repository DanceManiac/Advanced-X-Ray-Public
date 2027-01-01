// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIPortalTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class EScenePortalTool;
class UIPortalTool: public UIToolCustom
{
public:
    UIPortalTool();
    virtual ~UIPortalTool();
    virtual void      Draw();
    EScenePortalTool* tool;
};
