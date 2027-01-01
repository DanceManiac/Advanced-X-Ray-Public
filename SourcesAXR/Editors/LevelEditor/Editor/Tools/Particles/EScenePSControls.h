// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Particles/EScenePSControls.h
#pragma once
#include "../Base/ESceneControlsCustom.h"

class TUI_ControlPSAdd: public TUI_CustomControl
{
    bool AfterAppendCallback(TShiftState Shift, CCustomObject* obj);

public:
    TUI_ControlPSAdd(int st, int act, ESceneToolBase* parent);
    virtual ~TUI_ControlPSAdd()
    {
        ;
    }
    virtual bool Start(TShiftState _Shift);
    virtual bool End(TShiftState _Shift);
    virtual void Move(TShiftState _Shift);
};
