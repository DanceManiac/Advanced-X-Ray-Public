// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Portal/EScenePortalControls.h
#pragma once
#include "../Base/ESceneControlsCustom.h"

class TUI_ControlPortalSelect: public TUI_CustomControl
{
public:
    TUI_ControlPortalSelect(int st, int act, ESceneToolBase* parent);
    virtual bool Start(TShiftState _Shift);
    virtual bool End(TShiftState _Shift);
    virtual void Move(TShiftState _Shift);
};
