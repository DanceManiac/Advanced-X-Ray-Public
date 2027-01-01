// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Tools/Glow/ESceneGlowTools.cpp
#include "../../UI_LevelMain.h"
#include "../../UI_LevelTools.h"
#include "../../../Scene/Scene.h"
#include "../../Entry/Glow/glow.h"
#include "../../Tools/Glow/ESceneGlowTools.h"

void ESceneGlowTool::CreateControls()
{
    inherited::CreateDefaultControls(estDefault);
    m_Flags.zero();
}

void ESceneGlowTool::RemoveControls()
{
    inherited::RemoveControls();
}

void ESceneGlowTool::FillProp(LPCSTR pref, PropItemVec& items)
{
    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Test Visibility"), &m_Flags, flTestVisibility);
    PHelper().CreateFlag32(items, PrepareKey(pref, "Common\\Draw Cross"), &m_Flags, flDrawCross);
    inherited::FillProp(pref, items);
}

CCustomObject* ESceneGlowTool::CreateObject(LPVOID data, LPCSTR name)
{
    CCustomObject* O = xr_new<CGlow>(data, name);
    O->FParentTools  = this;
    return O;
}
