// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIDOTool.h
#pragma once
#include "UIToolCustom.h"
class EDetailManager;
class UIDOTool: public UIToolCustom
{
public:
    UIDOTool();
    virtual ~UIDOTool();
    virtual void    Draw();
    virtual void    OnDrawUI();
    EDetailManager* DM;

private:
    void SaveChanges();
    bool m_DOShuffle;
};
