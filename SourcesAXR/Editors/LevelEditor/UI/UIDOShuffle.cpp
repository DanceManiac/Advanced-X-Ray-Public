// Roman-n/HybridXRay e9e52c53, LevelEditor/UI/UIDOShuffle.cpp
#include "../Editor/UI_LevelMain.h"
#include "../Editor/UI_LevelTools.h"
#include "../Scene/Scene.h"
#include "../../xrECore/Editor/EditorTexture.h"
#include "../../xrECore/Editor/EThumbnail.h"
#include "../Editor/Tools/Details/ESceneDOTools.h"
#include "../UI/Tools/UIDOTool.h"
#include "../UI/UIDOShuffle.h"
#include "../UI/UIDOOneColor.h"

UIDOShuffle* UIDOShuffle::Form = nullptr;
UIDOShuffle::UIDOShuffle()
{
    bModif         = false;
    m_ChooseObject = false;
    m_Texture      = nullptr;
    m_TextureNull = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\ed_nodata");
    m_Thm = nullptr;
    m_list_selected = -1;
    m_Props       = xr_new<UIPropertiesForm>();
    m_RealTexture = nullptr;
}

UIDOShuffle::~UIDOShuffle()
{

    ApplyChanges();
    xr_delete(m_Props);
    if (m_Texture)
        m_Texture->Release();
    ClearIndexForms();
    if (m_RealTexture)
        m_RealTexture->Release();
}

void UIDOShuffle::Draw()
{
    ImGui::Columns(2);
    ImGui::BeginChild("Left");
    {

        if (m_RealTexture != m_Texture)
        {
            if (m_RealTexture)
                m_RealTexture->Release();
            m_RealTexture = m_Texture;
            if (m_RealTexture)
                m_RealTexture->AddRef();
        }
        ImGui::Image(m_RealTexture ? m_RealTexture : m_TextureNull.Get(), ImVec2(250, 200));

        {
            int selected = m_list_selected;
            ImGui::SetNextItemWidth(-1);
            if (ImGui::ListBox(
                    "##list", &selected,
                    [](void* data, int ind, const char** out) -> bool
                    {
                        auto item = reinterpret_cast<xr_vector<xr_string>*>(data)->at(ind).c_str();
                        *out      = item;
                        return true;
                    },
                    reinterpret_cast<void*>(&m_list), m_list.size(), 15))
            {
                if (m_list_selected != selected)
                {
                    m_list_selected = selected;
                    OnItemFocused(m_list[selected].c_str());
                }
            }
        }
        {
            if (ImGui::Button(" + ", ImVec2(0, ImGui::GetFrameHeight())))
            {
                UIChooseForm::SelectItem(smObject, 8);
                m_ChooseObject = true;
            };
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine();
            if (ImGui::Button(" - ", ImVec2(0, ImGui::GetFrameHeight())))
            {
                if (m_list_selected >= 0 && m_list.size() > m_list_selected)
                {
                    DM->RemoveDO(m_list[m_list_selected].c_str());
                    for (UIDOOneColor* one_color: m_color_indices)
                    {
                        one_color->RemoveObject(m_list[m_list_selected]);
                    }
                    m_list.erase(m_list.begin() + m_list_selected);
                    OnItemFocused(nullptr);
                    bModif = true;
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine();
            if (ImGui::Button(" X ", ImVec2(0, ImGui::GetFrameHeight())))
            {
                m_list.clear();
                DM->InvalidateSlots();
                DM->ClearColorIndices();
                ClearIndexForms();
                UI->RedrawScene();
                OnItemFocused(nullptr);
                bModif = true;
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine();
            if (ImGui::Button("Load.."_RU >> u8"Загрузить..", ImVec2(0, ImGui::GetFrameHeight())))
            {
                xr_string fname;
                if (EFS.GetOpenName("$detail_objects$", fname))
                {
                    if (DM->ImportColorIndices(fname.c_str()))
                    {
                        DM->InvalidateSlots();
                        FillData();
                        bModif = true;
                    }
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SameLine();
            if (ImGui::Button("Save.."_RU >> u8"Сохранить..", ImVec2(-1, ImGui::GetFrameHeight())))
            {
                xr_string fname;
                if (EFS.GetSaveName("$detail_objects$", fname))
                {
                    ApplyChanges(false);
                    DM->ExportColorIndices(fname.c_str());
                }
            }
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        {
            ImGui::BeginChild("Props", ImVec2(0, 0), false);
            m_Props->Draw();
            ImGui::EndChild();
        }
    }
    ImGui::EndChild();
    ImGui::NextColumn();
    ImGui::BeginChild("Right");
    {
        if (ImGui::Button(" X "))
        {
            ClearIndexForms();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SameLine();
        if (ImGui::Button("Append Color Index"_RU >> u8"Добавить Маркер", ImVec2(-1, 0)))
        {
            m_color_indices.push_back(xr_new<UIDOOneColor>());
            m_color_indices.back()->DOShuffle = this;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        {
            int index = 0;

            for (UIDOOneColor* one_color: m_color_indices)
            {
                ImGui::PushID(index);
                one_color->Draw();
                ImGui::PopID();
                index++;
            }
            for (auto b = m_color_indices.begin(), e = m_color_indices.end(); b != e; b++)
            {
                if ((*b)->IsClosed())
                {
                    auto ptr = *b;
                    xr_delete(ptr);
                    m_color_indices.erase(b);
                    b = m_color_indices.begin();
                }
            }
        }
        ImGui::PopStyleVar(2);
    }
    ImGui::EndChild();
    ImGui::Columns();
    if (m_ChooseObject)
    {
        bool                 ok = false;
        xr_vector<xr_string> list;
        if (UIChooseForm::GetResult(ok, list))
        {
            if (ok)
            {
                for (xr_string& l: list)
                {
                    if (!FindItem(l.c_str()))
                    {
                        if (m_list.size() >= int(DetailSlot::ID_Empty))
                        {
                            Msg("Maximum detail objects in scene '%d'", int(DetailSlot::ID_Empty));
                            return;
                        }
                        if (!DM->AppendDO(l.c_str()))
                            continue;
                        m_list_selected = m_list.size();
                        m_list.push_back(l);
                    }
                }
                if (m_list_selected >= 0 && size_t(m_list_selected) < m_list.size())
                {
                    OnItemFocused(m_list[m_list_selected].c_str());
                    bModif = true;
                }
            }
            m_ChooseObject = false;
        }
        UIChooseForm::Update();
    }
}

void UIDOShuffle::Update()
{
    if (Form && !Form->IsClosed())
    {
        ImGui::SetNextWindowSize(ImVec2(650, 700), ImGuiCond_::ImGuiCond_FirstUseEver);
        if (ImGui::BeginPopupModal("Detail Object List"_RU >> u8"Список растительности", &Form->bOpen, 0, true))
        {
            Form->Draw();
            ImGui::EndPopup();
        }
    }
}

bool UIDOShuffle::GetResult()
{
    if (!Form->bOpen)
    {
        xr_delete(Form);
        return true;
    }
    return false;
}

void UIDOShuffle::Show(EDetailManager* DM)
{
    VERIFY(!Form);
    Form     = xr_new<UIDOShuffle>();
    Form->DM = DM;
    Form->FillData();
}

void UIDOShuffle::FillData()
{
    m_list.clear();
    OnItemFocused(nullptr);
    for (CDetailManager::DetailIt d_it = DM->objects.begin(); d_it != DM->objects.end(); d_it++)
        m_list.push_back(((EDetail*)(*d_it))->GetName());
    ClearIndexForms();
    ColorIndexPairIt S  = DM->m_ColorIndices.begin();
    ColorIndexPairIt E  = DM->m_ColorIndices.end();
    ColorIndexPairIt it = S;
    for (; it != E; it++)
    {
        UIDOOneColor* OneColor = xr_new<UIDOOneColor>();
        OneColor->DOShuffle    = this;
        m_color_indices.push_back(OneColor);
        OneColor->Color[0] = color_get_R(it->first) / 255.f;
        OneColor->Color[1] = color_get_G(it->first) / 255.f;
        OneColor->Color[2] = color_get_B(it->first) / 255.f;
        for (DOIt do_it = it->second.begin(); do_it != it->second.end(); do_it++)
        {
            EDetail* dd = 0;
            for (CDetailManager::DetailIt d_it = DM->objects.begin(); d_it != DM->objects.end(); d_it++)
                if (0 == strcmp(((EDetail*)(*d_it))->GetName(), (*do_it)->GetName()))
                {
                    dd = (EDetail*)*d_it;
                    break;
                }
            VERIFY(dd);
            OneColor->list.push_back(dd->GetName());
        }
    }
}

void UIDOShuffle::OnItemFocused(const char* name)
{
    if (!name)
    {
        if (m_Texture)
            m_Texture->Release();
        m_Texture = nullptr;
        m_Props->ClearProperties();
        m_list_selected = -1;
        return;
    }
    m_Thm = CreateThumbnail(name, EImageThumbnail::ETObject);
    if (m_Texture)
        m_Texture->Release();
    m_Texture = nullptr;
    if (m_Thm)
        m_Thm->Update(m_Texture);
    if (m_Thm)
        xr_delete(m_Thm);
    EDetail* dd = DM->FindDOByName(name);
    VERIFY(dd);
    PropItemVec items;

    PHelper().CreateCaption(items, "Ref Name"_RU >> u8"Ref Имя", dd->GetName());
    PHelper().CreateFloat(items, "Density"_RU >> u8"Плотность", &dd->m_fDensityFactor, 0.1f, 1.0f);
    PHelper().CreateFloat(items, "Min Scale"_RU >> u8"Мин. размер", &dd->m_fMinScale, 0.1f, 100.0f);
    PHelper().CreateFloat(items, "Max Scale"_RU >> u8"Макс. размер", &dd->m_fMaxScale, 0.1f, 100.f);
    PHelper().CreateFlag32(items, "No Waving"_RU >> u8"Без размахивания", &dd->m_Flags, DO_NO_WAVING);

    m_Props->AssignItems(items);
}

bool UIDOShuffle::FindItem(const char* name)
{
    for (xr_string& nm: m_list)
    {
        if (nm == name)
            return true;
    }
    return false;
}

void UIDOShuffle::ClearIndexForms()
{
    for (int i = 0; i < m_color_indices.size(); i++)
        xr_delete(m_color_indices[i]);
    m_color_indices.clear();
}

bool UIDOShuffle::ApplyChanges(bool msg)
{
    DM->RemoveColorIndices();
    for (u32 k = 0; k < m_color_indices.size(); k++)
    {
        UIDOOneColor* OneColor = m_color_indices[k];
        if (OneColor->list.size())
        {
            u32 clr = color_rgba_f(OneColor->Color[0], OneColor->Color[1], OneColor->Color[2], 1.f);
            for (xr_string& i: OneColor->list)
                DM->AppendIndexObject(clr, i.c_str(), false);
        }
    }
    if (/*bNeedUpdate||*/ bModif && msg)
    {
        Msg("Object or object list changed. Reinitialize needed!");
        DM->InvalidateSlots();
        return true;
    }
    return false;
}
