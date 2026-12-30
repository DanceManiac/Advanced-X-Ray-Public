// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/UIEditLibrary.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Editor/Entry/StaticObject/SceneObject.h"
#include "../../xrECore/Editor/EThumbnail.h"
#include "../../xrECore/Editor/ImageManager.h"
#include "UIEditLibrary.h"
#include "../../../xrEngine/device.h"
#include <commdlg.h>

UIEditLibrary* UIEditLibrary::Form = nullptr;
UIEditLibrary::UIEditLibrary()
{
    m_NullTexture = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\ed_nodata");
    m_ObjectList = xr_new<UIItemListForm>();
    InitObjects();
    m_ObjectList->SetOnItemFocusedEvent(TOnILItemFocused(this, &UIEditLibrary::OnItemFocused));
    m_Props      = xr_new<UIPropertiesForm>();
    m_Selected   = nullptr;
    m_Preview    = false;
    m_SelectLods = false;
}
void UIEditLibrary::OnItemFocused(ListItem* item)
{
    if (m_RealTexture)
        m_RealTexture->Release();
    m_RealTexture = nullptr;
    m_Props->ClearProperties();
    m_Selected = item;
    m_Current = item ? item->Key() : nullptr;
    if (item)
    {
        EObjectThumbnail Thumbnail(m_Current);
        if (Thumbnail.Valid())
        {
            Thumbnail.Update(m_RealTexture);
            PropItemVec Info;
            Thumbnail.FillInfo(Info);
            m_Props->AssignItems(Info);
        }
        if (m_Preview)
        {
            ListItemsVec vec;
            vec.push_back(item);
            SelectionToReference(&vec);
        }
    }
    else
        ChangeReference({});
    UI->RedrawScene();
}
UIEditLibrary::~UIEditLibrary()
{
    for (auto& Object : m_pEditObjects)
        xr_delete(Object);
    if (m_RealTexture)
        m_RealTexture->Release();
    xr_delete(m_Props);
    xr_delete(m_ObjectList);
}
void UIEditLibrary::InitObjects()
{
    ListItemsVec items;
    FS_FileSet   lst;
    if (FS.file_list(lst, "$objects$", FS_ListFiles | FS_ClampExt, "*.object"))
    {
        FS_FileSetIt it = lst.begin();
        FS_FileSetIt _E = lst.end();
        for (; it != _E; it++)
        {
            LHelper().CreateItem(items, it->name.c_str(), 0, ListItem::flDrawThumbnail, 0);
        }
    }
    m_ObjectList->AssignItems(items);
}
void UIEditLibrary::Update()
{
    if (!Form)
        return;
    if (!Form->IsClosed())
        Form->Draw();
    else
        Close();
}
void UIEditLibrary::Show()
{
    if (Form)
        return;
    LUI->Scene.lock();
    UI->BeginEState(esEditLibrary);
    Form = xr_new<UIEditLibrary>();
}
void UIEditLibrary::Close()
{
    if (!Form)
        return;
    xr_delete(Form);
    LUI->Scene.unlock();
    if (UI->ContainEState(esEditLibrary))
        UI->EndEState(esEditLibrary);
    UI->RedrawScene();
}
void UIEditLibrary::DrawObjects()
{
    ImGui::BeginChild("Object List"_RU >> u8"Список Объектов");
    ImGui::Separator();
    m_ObjectList->Draw();
    ImGui::Separator();
    ImGui::EndChild();
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}
void UIEditLibrary::GenerateLOD(RStringVec& props, bool bHighQuality)
{
    u32      lodsCnt = 0;
    SPBItem* pb      = UI->ProgressStart(props.size(), "Making LOD");
    for (const shared_str& str: props)
    {
        RStringVec reference;
        reference.push_back(str);
        ChangeReference(reference);
        R_ASSERT(m_pEditObjects.size() == 1);
        CSceneObject*    SO = m_pEditObjects[0];
        CEditableObject* O  = SO->GetReference();
        if (O && O->IsMUStatic())
        {
            pb->Inc(O->GetName());
            xr_string tex_name = str.c_str();
            std::replace(tex_name.begin(), tex_name.end(), '\\', '_');
            tex_name = xr_string("lod_") + tex_name;
            tex_name = EFS.AppendFolderToName(tex_name, 1, TRUE);
            if (ImageLib.CreateLODTexture(*O, tex_name.c_str(), bHighQuality ? 4 : 1))
            {
                ELog.Msg(mtInformation, "+ LOD for object '%s' successfully created.", O->GetName());
                ++lodsCnt;
            }
            else
                ELog.Msg(mtError, "! Cannot create LOD for '%s'.", O->GetName());
        }
        else
            ELog.Msg(mtError, "! Can't create LOD texture from non 'Multiple Usage' object.", str.c_str());
        if (UI->NeedAbort())
            break;
    }
    UI->ProgressEnd(pb);
    RefreshSelected();
    if (lodsCnt)
        ELog.DlgMsg(mtInformation, "+ '%u' LOD's succesfully created.", lodsCnt);
}
void UIEditLibrary::MakeLOD(bool bHighQuality)
{
    int res = ELog.DlgMsg(mtConfirmation, TMsgDlgButtons() | mbYes | mbNo | mbCancel, "Do you want to select multiple objects?");
    if (res == mrCancel)
        return;
    if (res == mrNo)
    {
        RStringVec sel_items;
        sel_items.push_back(m_Selected->Key());
        GenerateLOD(sel_items, bHighQuality);
        return;
    }
    R_ASSERT(res == mrYes);
    UIChooseForm::SelectItem(smObject, 512, 0);
    m_SelectLods     = true;
    m_HighQualityLod = bHighQuality;
}
void UIEditLibrary::OnMakeThmClick()
{
    if (!m_Preview || !m_Selected || m_pEditObjects.size() != 1)
        return;
    CEditableObject* Object = m_pEditObjects.front()->GetReference();
    if (!Object)
        return;
    const xr_string File = EFS.ChangeFileExt(Object->GetName(), ".thm");
    if (ImageLib.CreateOBJThumbnail(File.c_str(), Object, FS.get_file_age(Object->GetName())))
        ELog.Msg(mtInformation, "+ Thumbnail successfully created.");
    else
        ELog.DlgMsg(mtError, "! Cannot save thumbnail.");
}
void UIEditLibrary::ExportObject(bool LightWave)
{
    if (!m_Preview || !m_Selected || m_pEditObjects.size() != 1)
        return;
    auto Object = m_pEditObjects.front()->GetReference();
    if (!Object)
        return;
    string_path Path = {};
    OPENFILENAMEA Dialog = {};
    Dialog.lStructSize = sizeof(Dialog);
    Dialog.hwndOwner = Device.m_hWnd;
    Dialog.lpstrFilter = LightWave ? "LightWave (*.lwo)\0*.lwo\0" : "Wavefront (*.obj)\0*.obj\0";
    Dialog.lpstrDefExt = LightWave ? "lwo" : "obj";
    Dialog.lpstrInitialDir = FS.get_path("$import$")->m_Path;
    Dialog.lpstrFile = Path;
    Dialog.nMaxFile = sizeof(Path);
    Dialog.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT;
    if (!GetSaveFileNameA(&Dialog))
        return;
    if (!LightWave)
    {
        auto Material = EFS.ChangeFileExt(Path, ".mtl");
        if (FS.exist(Material.c_str()) && ELog.DlgMsg(mtConfirmation, mbYes | mbNo,
            "Replace material library '%s'?", Material.c_str()) != mrYes)
            return;
    }
    if (!(LightWave ? Object->ExportLWO(Path) : Object->ExportOBJ(Path)))
        ELog.DlgMsg(mtError, "Cannot export object to '%s'.", Path);
}

void UIEditLibrary::DrawRightBar()
{
    if (ImGui::BeginChild("Right", ImVec2(0, 0)))
    {
        if (m_NullTexture || m_RealTexture)
        {
            if (m_RealTexture)
                ImGui::Image(m_RealTexture, ImVec2(200, 200));
            else
                ImGui::Image(m_NullTexture.Get(), ImVec2(200, 200));
        }
        else
            ImGui::InvisibleButton("Image", ImVec2(200, 200));
        m_Props->Draw();
        {
            bool enableMakeThumbnailAndLod = m_Selected && m_Preview && !m_pEditObjects.empty() && m_pEditObjects.front()->GetReference();
            if (!enableMakeThumbnailAndLod)
            {
                ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
            }
            if (ImGui::Button("Make Thumbnail"_RU >> u8"Создать иконку", ImVec2(-1, 0)))
                OnMakeThmClick();
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Make LOD (High Quality)"_RU >> u8"Создать LOD(Высокое качество)", ImVec2(-1, 0)))
                MakeLOD(true);
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::Button("Make LOD (Low Quality)"_RU >> u8"Создать LOD(Среднее качество)", ImVec2(-1, 0)))
                MakeLOD(false);
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::BeginDisabled(m_pEditObjects.size() != 1);
            if (ImGui::Button("Export LWO"_RU >> u8"Экспорт LWO", ImVec2(-1, 0)))
                ExportObject(true);
            if (ImGui::Button("Export OBJ"_RU >> u8"Экспорт OBJ", ImVec2(-1, 0)))
                ExportObject(false);
            ImGui::EndDisabled();
            if (!enableMakeThumbnailAndLod)
            {
                ImGui::PopItemFlag();
                ImGui::PopStyleVar();
            }
        }
        if (ImGui::Checkbox("Preview"_RU >> u8"Предпросмотр", &m_Preview))
            OnPreviewClick();
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::Button("Close"_RU >> u8"Закрыть", ImVec2(-1, 0)))
            bOpen = false;
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImGui::EndChild();
    if (m_SelectLods)
    {
        bool       change = false;
        SStringVec lst;
        if (UIChooseForm::GetResult(change, lst))
        {
            if (change)
            {
                RStringVec selItems;
                for (const xr_string& xrStr: lst)
                    selItems.push_back(xrStr.c_str());
                GenerateLOD(selItems, m_HighQualityLod);
            }
            m_SelectLods = false;
        }
        UIChooseForm::Update();
    }
}
void UIEditLibrary::OnPreviewClick()
{
    RefreshSelected();
}
void UIEditLibrary::RefreshSelected()
{
    ListItemsVec Selection;
    if (m_Preview && m_Selected)
        Selection.push_back(m_Selected);
    SelectionToReference(&Selection);
    UI->RedrawScene();
}
bool UIEditLibrary::SelectionToReference(ListItemsVec* props)
{
    RStringVec   sel_strings;
    ListItemsVec sel_items;
    if (props)
        sel_items = *props;
    ListItemsIt it   = sel_items.begin();
    ListItemsIt it_e = sel_items.end();
    for (; it != it_e; ++it)
    {
        ListItem* item = *it;
        sel_strings.push_back(item->Key());
    }
    ChangeReference(sel_strings);
    return sel_strings.size() > 0;
}
void UIEditLibrary::ChangeReference(const RStringVec& items)
{
    xr_vector<CSceneObject*>::iterator it   = m_pEditObjects.begin();
    xr_vector<CSceneObject*>::iterator it_e = m_pEditObjects.end();
    for (; it != it_e; ++it)
    {
        CSceneObject* SO = *it;
        xr_delete(SO);
    }
    m_pEditObjects.clear();
    RStringVec::const_iterator sit   = items.begin();
    RStringVec::const_iterator sit_e = items.end();
    for (; sit != sit_e; ++sit)
    {
        CSceneObject* SO = xr_new<CSceneObject>(nullptr, "library");
        m_pEditObjects.push_back(SO);
        SO->SetReference((*sit).c_str());
        SO->UpdateTransform(true);
    }
    ZoomObject();
}
void UIEditLibrary::ZoomObject()
{
    Fbox Box;
    if (Form && Form->m_Preview && Form->m_pEditObjects.size() == 1 &&
        Form->m_pEditObjects.front()->GetBox(Box))
        UI->Camera.ZoomExtents(Box);
}
bool UIEditLibrary::OnRender(CEditorRenderDevice& Renderer)
{
    if (!Form || !Form->m_Preview)
        return true;
    bool Result = true;
    for (auto Object : Form->m_pEditObjects)
    {
        Object->OnFrame();
        if (!Object->RenderMesh(Renderer))
            Result = false;
    }
    return Result;
}
void UIEditLibrary::Draw()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(750, 650));
    if (!ImGui::Begin("Object Library"_RU >> u8"Библиотека Объектов", &bOpen))
    {
        ImGui::PopStyleVar(1);
        ImGui::End();
        return;
    }
    {
        ImGui::BeginGroup();
        if (ImGui::BeginChild("Left", ImVec2(-200, -ImGui::GetFrameHeight() - 4), true))
            DrawObjects();
        ImGui::EndChild();
        ImGui::SetNextItemWidth(-200);
        ImGui::Text(" Items count: %u"_RU >> u8" Количество объектов: %u", m_ObjectList->m_Items.size());
        ImGui::EndGroup();
    }
    ImGui::SameLine();
    DrawRightBar();
    ImGui::PopStyleVar(1);
    ImGui::End();
}
