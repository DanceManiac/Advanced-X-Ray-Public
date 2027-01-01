// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIImageEditorForm.cpp
#include "ui_main.h"
#include "EditorTexture.h"
#include "UIImageEditorForm.h"
#include "EThumbnail.h"
UIImageEditorForm* UIImageEditorForm::Form = nullptr;
UIImageEditorForm::UIImageEditorForm()
{
    m_ItemProps = xr_new<UIPropertiesForm>();
    m_ItemList  = xr_new<UIItemListForm>();
    m_ItemList->SetOnItemFocusedEvent(TOnILItemFocused(this, &UIImageEditorForm::OnItemsFocused));
    m_ItemList->SetOnItemRemoveEvent(TOnItemRemove(&ImageLib, &CImageManager::RemoveTexture));
    m_Texture           = nullptr;
    m_bFilterImage      = true;
    m_bFilterCube       = true;
    m_bFilterBump       = true;
    m_bFilterNormal     = true;
    m_bFilterTerrain    = true;
    m_bUpdateProperties = false;
    m_TextureRemove     = nullptr;
}

UIImageEditorForm::~UIImageEditorForm()
{
    if (m_Texture)
        m_Texture->Release();
    xr_delete(m_ItemList);
    xr_delete(m_ItemProps);
    if (m_TextureRemove)
        m_TextureRemove->Release();
    for (auto& Item : m_THM_Used)
        xr_delete(Item.second);
}

void UIImageEditorForm::Draw()
{
    if (m_bUpdateProperties)
    {
        UpdateProperties();
        m_bUpdateProperties = false;
    }

    if (m_TextureRemove)
    {
        m_TextureRemove->Release();
        m_TextureRemove = nullptr;
    }
    ImGui::Columns(2);
    {
        {
            float min_width = ImGui::GetWindowWidth() * 0.57f;
            if (ImGui::GetColumnWidth() < min_width)
                ImGui::SetColumnOffset(1, min_width);

            ImGui::BeginGroup();
            ImGui::BeginChild("Left", ImVec2(0, -ImGui::GetFrameHeight() - (bImportMode ? 4 : 24)), true, ImGuiWindowFlags_HorizontalScrollbar);
            {
                m_ItemList->Draw();
            }
            ImGui::EndChild();
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (!bImportMode)
            {
                if (ImGui::Checkbox("Image", &m_bFilterImage))
                    FilterUpdate();
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SameLine();
                if (ImGui::Checkbox("Cube", &m_bFilterCube))
                    FilterUpdate();
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SameLine();
                if (ImGui::Checkbox("Bump", &m_bFilterBump))
                    FilterUpdate();
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SameLine();
                if (ImGui::Checkbox("Normal", &m_bFilterNormal))
                    FilterUpdate();
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SameLine();
                if (ImGui::Checkbox("Terrain", &m_bFilterTerrain))
                    FilterUpdate();
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            if (ImGui::Button("Close"_RU >> u8"Закрыть"))
            {
                HideLib();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine();
            if (ImGui::Button("Ok"))
            {
                if (bReadonlyMode || UpdateLib())
                    HideLib();
                else
                    ELog.DlgMsg(mtError, "Texture synchronization failed. See log.");
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (!bImportMode && !bReadonlyMode)
            {
                ImGui::SameLine();
                if (ImGui::Button("Remove Texture"_RU >> u8"Удалить текстуру"))
                {
                    m_ItemList->RemoveSelectItem();
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            ImGui::EndGroup();
        }
        ImGui::NextColumn();
        {
            ImGui::BeginChild("Right", ImVec2(0, 0));
            {
                if (m_Texture == nullptr)
                {
                    m_Texture = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\ed_nodata").Detach();
                }
                float Side = _min(350.f, ImGui::GetContentRegionAvail().x);
                ImGui::Image(m_Texture, ImVec2(Side, Side));
                m_ItemProps->Draw();
            }
            ImGui::EndChild();
        }
    }
}

void UIImageEditorForm::Update()
{
    if (Form)
    {
        if (!Form->IsClosed())
        {
            const ImVec2 Area = ImGui::GetMainViewport()->WorkSize;
            ImGui::SetNextWindowSizeConstraints(ImVec2(640, 480), Area);
            ImGui::SetNextWindowSize(ImVec2(880, 600), ImGuiCond_FirstUseEver);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(640, 480));
            if (ImGui::BeginPopupModal("ImageEditor", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar, true))
            {
                Form->Draw();
                ImGui::EndPopup();
            }
            ImGui::PopStyleVar(1);
        }
        else
        {
            xr_delete(Form);
        }
    }
}

void UIImageEditorForm::Show(bool bImport)
{
    if (Form == nullptr)
        Form = xr_new<UIImageEditorForm>();
    Form->bImportMode   = bImport;
    //.        form->ebRebuildAssociation->Enabled = !bImport;
    Form->bReadonlyMode = !FS.can_write_to_alias("$sdk_textures$");
    if (Form->bReadonlyMode)
    {
        Log("& You don't have permisions to modify textures.");
        Form->m_ItemProps->SetReadOnly(TRUE);
    }
    Form->modif_map.clear();
    Form->InitItemList();
}

void UIImageEditorForm::ImportTextures()
{
    VERIFY(!Form);
    FS_FileSet TextureMap;
    int        new_cnt = ImageLib.GetLocalNewTextures(TextureMap);
    if (new_cnt)
    {
        if (ELog.DlgMsg(mtInformation, "+ Found %d new texture(s)", new_cnt))
        {
            Form = xr_new<UIImageEditorForm>();
            Form->texture_map.swap(TextureMap);
            Show(true);
        }
    }
    else
    {
        ELog.DlgMsg(mtInformation, "& Can't find new textures.");
    }
}

ETextureThumbnail* UIImageEditorForm::FindUsedTHM(const shared_str& name)
{
    THMMapIt it = m_THM_Used.find(name);
    if (it != m_THM_Used.end())
        return it->second;

    ETextureThumbnail* thm = xr_new<ETextureThumbnail>(name.c_str(), false);
    m_THM_Used[name]       = thm;

    if (bImportMode)
    {
        xr_string fn = EFS.ChangeFileExt(name.c_str(), "");
        ImageLib.UpdateFileName(fn);

        const bool Loaded = thm->Load(name.c_str(), "$import$") || thm->Load(fn.c_str(), "$sdk_game_textures$");
        ImageLib.CreateTextureThumbnail(thm, name.c_str(), "$import$", !Loaded);
    }
    else if (!thm->Load())
    {
        ImageLib.CreateTextureThumbnail(thm, (xr_string(name.c_str()) + ".tga").c_str(), "$sdk_textures$", true);
    }
    return thm;
}

void UIImageEditorForm::RegisterModifiedTHM()
{
    if (m_ItemProps->IsModified() || bImportMode)
    {
        for (THMIt t_it = m_THM_Current.begin(); t_it != m_THM_Current.end(); ++t_it)
        {
            for (const auto& Entry : texture_map)
                if (FindUsedTHM(Entry.name.c_str()) == *t_it)
                {
                    modif_map.insert(Entry);
                    break;
                }
        }
    }
}

void UIImageEditorForm::OnCubeMapBtnClick(ButtonValue* value, bool& bModif, bool& bSafe)
{
    ButtonValue* B = dynamic_cast<ButtonValue*>(value);
    R_ASSERT(B);
    bModif = false;
    switch (B->btn_num)
    {
        case 0:
        {
            RStringVec items;
            if (0 != m_ItemList->GetSelected(items))
            {
                for (RStringVecIt it = items.begin(); it != items.end(); it++)
                {
                    xr_string new_name = xr_string(it->c_str()) + "#small";
                    if (!ImageLib.CreateSmallerCubeMap(it->c_str(), new_name.c_str()))
                        ELog.DlgMsg(mtError, "Cannot build smaller cube map for %s", it->c_str());
                }
            }
        }
        break;
    }
}

void UIImageEditorForm::OnTypeChange(PropValue* prop)
{
    m_bUpdateProperties = true;
}

void UIImageEditorForm::InitItemList()
{
    R_ASSERT(m_THM_Used.empty());
    if (!bImportMode)
        ImageLib.GetTexturesRaw(texture_map);

    ListItemsVec items;
    // fill
    FS_FileSetIt it = texture_map.begin();
    FS_FileSetIt _E = texture_map.end();
    for (; it != _E; it++)
    {
        ListItem* I = LHelper().CreateItem(items, it->name.c_str(), 0);
        I->m_Object = (void*)(FindUsedTHM(it->name.c_str()));
        R_ASSERT2(I->m_Object, it->name.c_str());
    }
    m_ItemList->AssignItems(items);
}

void UIImageEditorForm::HideLib()
{
    bOpen = false;
    ImGui::CloseCurrentPopup();
}

bool UIImageEditorForm::UpdateLib()
{
    RegisterModifiedTHM();
    if (!bImportMode)
    {
        SaveUsedTHM();
        return modif_map.empty() || ImageLib.SynchronizeTextures(&modif_map);
    }
    if (texture_map.empty() || !ImageLib.SafeCopyLocalToServer(texture_map))
        return false;
    FS_FileSet Imported;
    for (const auto& Entry : texture_map)
    {
        xr_string Name = EFS.ChangeFileExt(Entry.name, "");
        ImageLib.UpdateFileName(Name);
        ETextureThumbnail* Thumb = FindUsedTHM(Entry.name.c_str());
        if (!Thumb->Valid())
            return false;
        ETextureThumbnail Output(Name.c_str(), false);
        Output._Format() = Thumb->_Format();
        Output.SetValid();
        Output.Save(int(time(nullptr)));
        Imported.insert(FS_File(Name));
    }
    return ImageLib.SynchronizeTextures(&Imported);
}

void UIImageEditorForm::OnItemsFocused(ListItem* item)
{
    PropItemVec props;

    RegisterModifiedTHM();
    m_THM_Current.clear();
    if (m_TextureRemove)
        m_TextureRemove->Release();
    m_TextureRemove = m_Texture;
    m_Texture       = nullptr;
    if (ListItem* prop = item)
    {
        ETextureThumbnail* thm = FindUsedTHM(prop->Key());
        m_THM_Current.push_back(thm);
        m_ItemProps->ClearProperties();

        // fill prop
        thm->FillProp(props, PropValue::TOnChange(this, &UIImageEditorForm::OnTypeChange));

        if (thm->_Format().type == STextureParams::ttCubeMap)
        {
            ButtonValue* B = PHelper().CreateButton(props, "CubeMap\\Edit", "Make Small", 0);
            B->OnBtnClickEvent.bind(this, &UIImageEditorForm::OnCubeMapBtnClick);
        }

        thm->Update(m_Texture);
    }
    m_ItemProps->AssignItems(props);
}

void UIImageEditorForm::UpdateProperties()
{
    ListItemsVec vec;
    m_ItemList->GetSelected(nullptr, vec, false);

    if (vec.size() == 1)
    {
        m_ItemProps->ClearProperties();
        OnItemsFocused(vec[0]);
    }
}

void UIImageEditorForm::SaveUsedTHM()
{
    for (THMMapIt t_it = m_THM_Used.begin(); t_it != m_THM_Used.end(); ++t_it)
    {
        if (modif_map.find(FS_File(t_it->second->SrcName())) != modif_map.end())
            t_it->second->Save(int(time(nullptr)));
    }
}

void UIImageEditorForm::FilterUpdate()
{
    const ListItemsVec& items = m_ItemList->GetItems();

    u32                 cnt   = items.size();
    for (u32 k = 0; k < cnt; ++k)
    {
        ListItem*          I    = items[k];

        ETextureThumbnail* thm  = (ETextureThumbnail*)I->m_Object;

        BOOL               bVis = FALSE;
        int                type = thm->_Format().type;
        if (STextureParams::ttImage == type && m_bFilterImage)
            bVis = TRUE;
        else if (STextureParams::ttCubeMap == type && m_bFilterCube)
            bVis = TRUE;
        else if (STextureParams::ttBumpMap == type && m_bFilterBump)
            bVis = TRUE;
        else if (STextureParams::ttNormalMap == type && m_bFilterNormal)
            bVis = TRUE;
        else if (STextureParams::ttTerrain == type && m_bFilterTerrain)
            bVis = TRUE;

        I->Visible(bVis);
    }
    m_ItemList->ClearSelected();
}

void UIImageEditorForm::Shutdown()
{
    xr_delete(Form);
}
