// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Sound/ESceneSoundSrcTools.h
#pragma once
#include "../Base/ESceneCustomOTools.h"

class ESceneSoundSrcTool: public ESceneCustomOTool
{
    typedef ESceneCustomOTool inherited;

protected:
    // controls
    virtual void CreateControls();
    virtual void RemoveControls();

public:
    ESceneSoundSrcTool(): ESceneCustomOTool(OBJCLASS_SOUND_SRC)
    {
        ;
    }
    // definition
    IC LPCSTR ClassName()
    {
        return "sound_src";
    }
    IC LPCSTR ClassDesc()
    {
        return "Sound Source"_RU >> u8"Источник звука";
    }
    IC int RenderPriority()
    {
        return 10;
    }

    virtual void Clear(bool bSpecific = false)
    {
        inherited::Clear(bSpecific);
    }
    // IO
    virtual bool IsNeedSave()
    {
        return inherited::IsNeedSave();
    }
    virtual bool           LoadStream(IReader&);
    virtual bool           LoadLTX(CInifile&);
    virtual void           SaveStream(IWriter&);
    virtual void           SaveLTX(CInifile&, int id);
    virtual bool           LoadSelection(IReader&);
    virtual void           SaveSelection(IWriter&);

    virtual CCustomObject* CreateObject(LPVOID data, LPCSTR name);
};
