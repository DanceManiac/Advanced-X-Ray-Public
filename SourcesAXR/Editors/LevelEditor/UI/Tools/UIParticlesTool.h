// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/Tools/UIParticlesTool.h
#pragma once
#include "../../../xrEProps/stdafx.h"
#include "UIToolCustom.h"
class UIParticlesTool: public UIToolCustom
{
public:
    UIParticlesTool();
    virtual ~UIParticlesTool();
    virtual void   Draw();
    IC const char* Current() const
    {
        return m_Current;
    }

private:
    void            SelByRef(bool flag);
    void            OnItemFocused(ListItem* item);
    UIItemListForm* m_ParticlesList;
    const char*     m_Current;
};
