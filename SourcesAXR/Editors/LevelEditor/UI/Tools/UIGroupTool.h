// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIGroupTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class ESceneGroupTool;
class UIGroupTool: public UIToolCustom
{
public:
    UIGroupTool();
    virtual ~UIGroupTool();
    virtual void     Draw();
    virtual void     OnDrawUI();
    ESceneGroupTool* ParentTools;

private:
    void      MultiSelByRefObject(bool clear_prev);
    void      SelByRefObject(bool flag);
    float     m_selPercent;
    xr_string m_Current;
    bool      m_ChooseGroup;
};
