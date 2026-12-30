// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/WayPoint/ESceneWayTools.h
#pragma once
#include "../Base/ESceneCustomOTools.h"

class ESceneWayTool: public ESceneCustomOTool
{
    typedef ESceneCustomOTool inherited;

protected:
    // controls
    virtual void CreateControls();
    virtual void RemoveControls();

public:
    ESceneWayTool(): ESceneCustomOTool(OBJCLASS_WAY)
    {
        ;
    }
    // definition
    IC LPCSTR ClassName()
    {
        return "way";
    }
    IC LPCSTR ClassDesc()
    {
        return "Way"_RU >> u8"Точки Пути";
    }
    IC int RenderPriority()
    {
        return 1;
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

    virtual void           OnActivate();

    virtual CCustomObject* CreateObject(LPVOID data, LPCSTR name);
};
