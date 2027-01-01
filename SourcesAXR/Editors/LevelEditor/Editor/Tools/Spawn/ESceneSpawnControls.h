// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Spawn/ESceneSpawnControls.h
#pragma once
#include "../Base/ESceneControlsCustom.h"
// refs
class TfraRPoint;

class TUI_ControlSpawnAdd: public TUI_CustomControl
{
    bool AppendCallback(SBeforeAppendCallbackParams* p);

public:
    TUI_ControlSpawnAdd(int st, int act, ESceneToolBase* parent);
    virtual ~TUI_ControlSpawnAdd()
    {
        ;
    }
    virtual bool Start(TShiftState _Shift);
};
