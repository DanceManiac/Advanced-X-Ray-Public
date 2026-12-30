// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Shape/ESceneShapeControls.h
#pragma once
#include "../Base/ESceneControlsCustom.h"

class TUI_ControlShapeAdd: public TUI_CustomControl
{
    bool AfterAppendCallback(TShiftState _Shift, CCustomObject* obj);

public:
    TUI_ControlShapeAdd(int st, int act, ESceneToolBase* parent);
    virtual ~TUI_ControlShapeAdd()
    {
        ;
    }
    virtual bool Start(TShiftState _Shift);
};
