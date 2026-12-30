// Roman-n/HybridXRay e9e52c53, xrECore/Editor/EditorChooseEvents.h.
// AXR exposes the motion map on each shared_motions slot.
#include "../../LevelEditor/Editor/UI_LevelMain.h"
#include "EditorChooseEvents.h"
#include "../../../xrEngine/MeshPaths.h"
#include "EditObject.h"
#include "ImageManager.h"
#include "../../../Include/xrRender/Kinematics.h"
#include "../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../xrEngine/Render.h"

static void FillVisual(ChooseItemVec& items, void* param)
{
    FS_FileSet Files;
    FS.file_list(Files, "$game_meshes$", FS_ListFiles | FS_ClampExt, "*.ogf");
    FS.file_list(Files, "$sdk_meshes$", FS_ListFiles | FS_ClampExt, "*.ogf");
    for (const auto& File : Files)
        items.push_back(SChooseItem(File.name.c_str(), ""));
}

static IRenderVisual* OpenSkeleton(void* param)
{
    auto Name = static_cast<LPCSTR>(param);
    if (!Name || !*Name || !::Render)
        return nullptr;

    string_path Path;
    if (!FindLevelMesh(Path, Name, strext(Name) ? "" : ".ogf"))
        return nullptr;
    return ::Render->model_Create(Name);
}

static void FillSkeletonAnims(ChooseItemVec& items, void* param)
{
    IRenderVisual* V = OpenSkeleton(param);
    if (!V)
        return;
    if (auto Animated = V->dcast_PKinematicsAnimated())
    {
        xr_set<shared_str> Names;
        for (auto& Item : items)
            Names.insert(Item.name);
        for (u16 Slot = 0; Slot < Animated->LL_MotionsSlotCount(); ++Slot)
        {
            auto Map = const_cast<shared_motions&>(Animated->LL_MotionsSlot(Slot)).motion_map();
            for (auto& Motion : *Map)
                if (Names.insert(Motion.first).second)
                    items.push_back(SChooseItem(*Motion.first, ""));
        }
    }
    ::Render->model_Delete(V);
}

static void FillSkeletonBones(ChooseItemVec& items, void* param)
{
    IRenderVisual* V = OpenSkeleton(param);
    if (!V)
        return;
    if (auto Skeleton = V->dcast_PKinematics())
        for (auto& Bone : *Skeleton->LL_Bones())
            items.push_back(SChooseItem(*Bone.first, ""));
    ::Render->model_Delete(V);
}

static void FillSkeletonBonesObject(ChooseItemVec& items, void* param)
{
    auto eo = static_cast<CEditableObject*>(param);
    if (!eo)
        return;

    auto _I = eo->FirstBone();
    BoneIt           _E = eo->LastBone();
    for (; _I != _E; ++_I)
    {
        items.push_back(SChooseItem((*_I)->Name().c_str(), ""));
    }
}

static void FillTextureRaw(ChooseItemVec& items, void* param)
{
    FS_FileSet lst;
    if (ImageLib.GetTexturesRaw(lst))
    {
        FS_FileSetIt it = lst.begin();
        FS_FileSetIt _E = lst.end();
        for (; it != _E; it++)
            items.push_back(SChooseItem(it->name.c_str(), ""));
    }
}

static void SelectTextureRaw(SChooseItem* item, PropItemVec& info_items)
{
    if (item->name.size())
    {
        ETextureThumbnail* thm = xr_new<ETextureThumbnail>(*item->name);
        if (thm->Valid())
            thm->FillInfo(info_items);
        xr_delete(thm);
    }
}

static void UpdateTextureTHMRaw(LPCSTR name, ImTextureID& ID)
{
    if (name && name[0])
    {
        ETextureThumbnail* thm = xr_new<ETextureThumbnail>(name);
        if (thm->Valid())
            thm->Update(ID);
        xr_delete(thm);
    }
}

static void FillEntity(ChooseItemVec& items, void* param)
{
    CInifile::Root const& data = pSettings->sections();
    for (CInifile::RootCIt it = data.begin(); it != data.end(); it++)
    {
        LPCSTR val;
        if ((*it)->line_exist("$spawn", &val))
            items.push_back(SChooseItem(*(*it)->Name, ""));
    }
}

void FillModelChooseEvents()
{
    UIChooseForm::AppendEvents(smTextureRaw, "Select Source Texture", FillTextureRaw, SelectTextureRaw, UpdateTextureTHMRaw, 0, SChooseEvents::flClearTexture);
    UIChooseForm::AppendEvents(smEntityType, "Select Entity", FillEntity, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smVisual, "Select Visual", FillVisual, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smSkeletonAnims, "Select Skeleton Animation", FillSkeletonAnims, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smSkeletonBones, "Select Skeleton Bones", FillSkeletonBones, 0, 0, 0, 0);
    UIChooseForm::AppendEvents(smSkeletonBonesInObject, "Select Skeleton Bones", FillSkeletonBonesObject, 0, 0, 0, 0);
}
