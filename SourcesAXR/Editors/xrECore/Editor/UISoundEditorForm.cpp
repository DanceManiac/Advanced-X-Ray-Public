// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UISoundEditorForm.cpp
#include "ui_main.h"
#include "UISoundEditorForm.h"
#include <mmreg.h>
#include "../../../xrSound/SoundRender_Source.h"

UISoundEditorForm* UISoundEditorForm::Form = nullptr;

UISoundEditorForm::UISoundEditorForm()
{
    m_ItemProps = xr_new<UIPropertiesForm>();
    m_ItemList  = xr_new<UIItemListForm>();
    m_ItemList->SetOnItemFocusedEvent(TOnILItemFocused(this, &UISoundEditorForm::OnItemsFocused));
    modif_map.clear();
    m_Flags.zero();
    InitItemList();
    if (!FS.can_write_to_alias("$sounds$"))
        m_Flags.set(flReadOnly, TRUE);
}

UISoundEditorForm::~UISoundEditorForm()
{
    xr_delete(m_ItemProps);
    xr_delete(m_ItemList);
    DestroyUsedTHM();
    if (Sound && m_Snd._handle())
        m_Snd.destroy();
}

void UISoundEditorForm::Draw()
{
    ImGui::BeginChild("Left", ImVec2(200, 400), true);
    m_ItemList->Draw();
    ImGui::EndChild();
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::SameLine();
    ImGui::BeginChild("Right", ImVec2(300, 400));
    m_ItemProps->Draw();
    ImGui::EndChild();
    ImGui::Separator();
    if (ImGui::Button("Close"_RU >> u8"Закрыть"))
    {
        HideLib();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::SameLine();
    if (ImGui::Button("Ok"))
    {
        if (UpdateLib())
            HideLib();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

void UISoundEditorForm::Update()
{
    if (Form)
    {
        if (!Form->IsClosed())
        {
            if (ImGui::BeginPopupModal("SoundEditor", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize, true))
            {
                Form->Draw();
                ImGui::EndPopup();
            }
        }
        else
        {
            xr_delete(Form);
        }
    }
}

void UISoundEditorForm::Show()
{
    if (Form)
        return;
    Form = xr_new<UISoundEditorForm>();
}

void UISoundEditorForm::HideLib()
{
    if (m_Snd._handle())
        m_Snd.destroy();
    bOpen = false;
    ImGui::CloseCurrentPopup();
}

void UISoundEditorForm::RegisterModifiedTHM()
{
    if (Editable && m_ItemProps->IsModified())
    {
        for (THMIt t_it = m_THM_Current.begin(); t_it != m_THM_Current.end(); t_it++)
        {
            //  (*t_it)->Save(0,0);
            AppendModif((*t_it)->SrcName());
        }
    }
}

void UISoundEditorForm::OnModified() {}

bool UISoundEditorForm::UpdateLib()
{
    RegisterModifiedTHM();
    if (modif_map.empty())
        return true;
    SaveUsedTHM();
    if (!CSoundManager::SynchronizeSounds(&modif_map))
    {
        ELog.DlgMsg(mtError, "Failed to synchronize sounds. See log.");
        return false;
    }
    modif_map.clear();
    return true;
}

void UISoundEditorForm::AppendModif(LPCSTR nm)
{
    modif_map.insert(FS_File(xr_string(nm)));
}

void UISoundEditorForm::OnControlClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    switch (V->btn_num)
    {
        case 0:
            if (m_Snd._handle() && !UI->ViewFlags.test(rsMuteSounds))
                m_Snd.play(0, sm_2D);
            break;
        case 1:
            if (m_Snd._handle())
                m_Snd.stop();
            break;
        case 2:
        {
            bAutoPlay            = !bAutoPlay;
            V->value[V->btn_num] = shared_str().printf("Auto (%s)", bAutoPlay ? "on"_RU >> u8"Вкл" : "off"_RU >> u8"Выкл");
        }
        break;
    }
    bModif = false;
}

void UISoundEditorForm::OnControl2Click(ButtonValue* V, bool& bModif, bool& bSafe)
{
    switch (V->btn_num)
    {
        case 0:
        {
            bAutoPlay            = !bAutoPlay;
            V->value[V->btn_num] = bAutoPlay ? "on"_RU >> u8"Вкл" : "off"_RU >> u8"Выкл";
        }
        break;
    }
    bModif = false;
}

void UISoundEditorForm::OnSyncCurrentClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    THMIt it   = m_THM_Current.begin();
    THMIt it_e = m_THM_Current.end();

    for (; it != it_e; ++it)
    {
        ESoundThumbnail* pTHM = *it;

        FS_FileSet Current;
        Current.insert(FS_File(xr_string(pTHM->SrcName())));
        pTHM->Save(int(time(nullptr)));
        if (!CSoundManager::SynchronizeSounds(&Current))
            ELog.DlgMsg(mtError, "Failed to synchronize '%s'.", pTHM->SrcName());
        else if (Sound && m_THM_Current.size() == 1)
        {
            if (m_Snd._handle())
                m_Snd.destroy();
            u32 Size = 0, Time = 0;
            PlaySound(pTHM->SrcName(), Size, Time);
        }
    }
    bModif = false;
}

void UISoundEditorForm::OnAttClick(ButtonValue* V, bool& bModif, bool& bSafe)
{
    bModif               = true;
    ESoundThumbnail* thm = m_THM_Current.back();
    switch (V->btn_num)
    {
        case 0:
        {
            float dist = thm->MinDist() / (0.01f * psSoundRolloff);
            thm->SetMaxDist(dist + 0.1f * dist);
        }
        break;
        case 1:
        {
            float dist = psSoundRolloff * (thm->MaxDist() - (0.1f / 1.1f) * thm->MaxDist()) * 0.01f;
            thm->SetMinDist(dist);
        }
        break;
    }
}

void UISoundEditorForm::InitItemList()
{
    FS_FileSet sound_map;
    CSoundManager::GetSounds(sound_map);

    ListItemsVec items;

    // fill items
    FS_FileSetIt it = sound_map.begin();
    FS_FileSetIt _E = sound_map.end();
    for (; it != _E; it++)
        LHelper().CreateItem(items, it->name.c_str(), 0);

    m_ItemList->AssignItems(items /*, false, true*/);
}

void UISoundEditorForm::OnItemsFocused(ListItem* item)
{
    PropItemVec props;

    RegisterModifiedTHM();
    if (m_Snd._handle())
        m_Snd.destroy();
    m_THM_Current.clear();
    Editable = false;
    m_ItemProps->setModified(FALSE);

    if (item != nullptr)
    {
        ListItem* prop = item;
        if (prop)
        {
            ESoundThumbnail* thm = FindUsedTHM(prop->Key());
            if (!thm)
                m_THM_Used.push_back(thm = xr_new<ESoundThumbnail>(prop->Key()));
            m_THM_Current.push_back(thm);
            Editable = !m_Flags.is(flReadOnly) && FS.exist("$sounds$", (xr_string(thm->SrcName()) + ".wav").c_str());
            if (Editable)
                thm->FillProp(props);
        }
    }

    ButtonValue* B = 0;
    if (m_THM_Current.size() == 1)
    {
        ESoundThumbnail* thm  = m_THM_Current.back();
        u32              size = 0;
        u32              time = 0;
        PlaySound(thm->SrcName(), size, time);
        if (!Editable && m_Snd._handle())
        {
            auto Source = static_cast<CSoundRender_Source*>(m_Snd._handle());
            thm->SetMinDist(Source->m_fMinDist);
            thm->SetMaxDist(Source->m_fMaxDist);
            PHelper().CreateCaption(props, "Min Dist", make_string("%.2f", Source->m_fMinDist).c_str());
            PHelper().CreateCaption(props, "Max Dist", make_string("%.2f", Source->m_fMaxDist).c_str());
            PHelper().CreateCaption(props, "Max AI Dist", make_string("%.2f", Source->m_fMaxAIDist).c_str());
            PHelper().CreateCaption(props, "Base Volume", make_string("%.2f", Source->m_fBaseVolume).c_str());
            PHelper().CreateCaption(props, "Game Type", make_string("%u", Source->game_type()).c_str());
        }

        CanvasValue* C = 0;
        C              = PHelper().CreateCanvas(props, "Attenuation", "", 64);
        C->tag         = (size_t)this;
        C->OnDrawCanvasEvent.bind(this, &UISoundEditorForm::OnAttenuationDraw);
        //		C->OnTestEqual.bind			(this,&TfrmSoundLib::OnPointDataTestEqual);
        if (Editable)
        {
            B = PHelper().CreateButton(props, "Auto Att", "By Min,By Max", ButtonValue::flFirstOnly);
            B->OnBtnClickEvent.bind(this, &UISoundEditorForm::OnAttClick);
        }

        PHelper().CreateCaption(props, "File Length"_RU >> u8"Длина файла", shared_str().printf("%.2f Kb", float(size) / 1024.f));
        PHelper().CreateCaption(props, "Total Time"_RU >> u8"Общее время", shared_str().printf("%.2f sec", float(time) / 1000.f));
        if (m_Snd._handle())
        {
            B = PHelper().CreateButton(props, "Control"_RU >> u8"Управление", "Play,Stop"_RU >> u8"Играть,Стоп", ButtonValue::flFirstOnly);
            B->OnBtnClickEvent.bind(this, &UISoundEditorForm::OnControlClick);
        }
    }
    if (Sound)
    {
        B = PHelper().CreateButton(props, "Auto Play"_RU >> u8"Автовоспроизведение", bAutoPlay ? "on"_RU >> u8"Вкл" : "off"_RU >> u8"Выкл", ButtonValue::flFirstOnly);
        B->OnBtnClickEvent.bind(this, &UISoundEditorForm::OnControl2Click);
    }

    if (Editable && m_THM_Current.size())
    {
        B = PHelper().CreateButton(props, "MANAGE", "SyncCurrent"_RU >> u8"Синхронизировать", ButtonValue::flFirstOnly);
        B->OnBtnClickEvent.bind(this, &UISoundEditorForm::OnSyncCurrentClick);
    }

    m_ItemProps->AssignItems(props);
}
void UISoundEditorForm::PlaySound(LPCSTR name, u32& size, u32& time)
{
    string_path fname;
    if (Sound && xr_strlen(name) < 256 && FS.exist(fname, "$sdk_sounds$", name, ".ogg"))
    {
        m_Snd.create(name, st_Effect, sg_Undefined);
        if (!m_Snd._handle())
            return;
        size = FS.file_length(fname);
        time = m_Snd._handle()->length_ms();
        if (bAutoPlay && !UI->ViewFlags.test(rsMuteSounds))
            m_Snd.play(nullptr, sm_2D);
    }
}
void UISoundEditorForm::OnAttenuationDraw(CanvasValue* sender)
{
#define WIETH  90
#define HEIGHT 80.f
    ESoundThumbnail* thm           = m_THM_Current.back();
    float            d_cost        = thm->MaxDist() / WIETH;
    static float     values[WIETH] = {};
    for (int d = 1; d < WIETH + 1; d++)
    {
        float R  = d * d_cost;
        float b  = thm->MinDist() / (psSoundRolloff * R);
        //		float b = m_Brightness/(m_Attenuation0+m_Attenuation1*R+m_Attenuation2*R*R);
        float bb = (HEIGHT * b);
        float y  = floorf(bb);
        clamp(y, 0.f, HEIGHT);
        values[d - 1] = y;
    }
    ImGui::PlotLines("##LinesSound", values, IM_ARRAYSIZE(values), 0, 0, 0, HEIGHT, ImVec2(0, HEIGHT), 4);
}
ESoundThumbnail* UISoundEditorForm::FindUsedTHM(LPCSTR name)
{
    for (THMIt it = m_THM_Used.begin(); it != m_THM_Used.end(); it++)
        if (0 == strcmp((*it)->SrcName(), name))
            return *it;
    return 0;
}

void UISoundEditorForm::SaveUsedTHM()
{
    int m_age = time(NULL);
    for (THMIt t_it = m_THM_Used.begin(); t_it != m_THM_Used.end(); t_it++)
        if (modif_map.count(FS_File(xr_string((*t_it)->SrcName()))))
            (*t_it)->Save(m_age, 0);
}

void UISoundEditorForm::DestroyUsedTHM()
{
    for (THMIt it = m_THM_Used.begin(); it != m_THM_Used.end(); it++)
        xr_delete(*it);
    m_THM_Used.clear();
}

void UISoundEditorForm::Shutdown()
{
    xr_delete(Form);
}
