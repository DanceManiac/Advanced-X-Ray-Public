// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/WayPoint/ESceneWayControls.h
#pragma once
#include "../Base/ESceneControlsCustom.h"

// refs
class CWayPoint;

enum
{
    estWayModeWay,
    estWayModePoint
};

class TUI_ControlWayPointAdd: public TUI_CustomControl
{
public:
    TUI_ControlWayPointAdd(int st, int act, ESceneToolBase* parent);
    virtual ~TUI_ControlWayPointAdd()
    {
        ;
    }
    virtual bool Start(TShiftState _Shift);
    virtual void OnEnter();
};
