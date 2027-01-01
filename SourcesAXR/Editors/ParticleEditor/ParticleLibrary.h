#pragma once
#include "../../xrCore/xrCore.h"

#ifndef ECORE_API
#define ECORE_API
#endif
class ButtonValue;
class PropValue;
class ListItem;
class PropItem;
struct SChooseItem;
using PropItemVec = xr_vector<PropItem*>;
using ChooseItemVec = xr_vector<SChooseItem>;
#include "../../Layers/xrRender/ParticleEffectDef.h"
#include "../../Layers/xrRender/ParticleGroup.h"
#include "../../Layers/xrRender/PSLibrary.h"
