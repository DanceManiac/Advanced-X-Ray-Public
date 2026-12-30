// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIAIMapTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class ESceneAIMapTool;
class UIAIMapTool: public UIToolCustom
{
public:
    UIAIMapTool();
    virtual ~UIAIMapTool();
    virtual void     Draw();
    virtual void     OnDrawUI();
    ESceneAIMapTool* tool;
    IC bool          IsIgnoreConstraints() const
    {
        return m_IgnoreConstraints;
    }
    IC bool IsAutoLink() const
    {
        return m_AutoLink;
    }

private:
    enum EMode
    {
        mdAppend,
        mdRemove,
        mdInvert,
    };
    EMode                m_Mode;
    bool                 m_IgnoreConstraints;
    bool                 m_AutoLink;
    xr_vector<xr_string> m_IgnoreMaterialsList;
    int                  m_IgnoreMaterialsListSelected;
    bool                 m_ChooseIgnoreMaterials;

private:
    void SideClick(int tag);
};
