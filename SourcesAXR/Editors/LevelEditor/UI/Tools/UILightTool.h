// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UILightTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class UILightTool: public UIToolCustom
{
public:
    UILightTool();
    virtual ~UILightTool();
    virtual void Draw();

private:
    void UseInD3D(bool bAll, bool bFlag);
};
