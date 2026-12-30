// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIAboutForm.cpp
#include "ui_main.h"
#include "UIAboutForm.h"

#include <shellapi.h>

UIAboutForm*             UIAboutForm::Form = nullptr;

UIAboutForm::UIAboutForm()
{
    m_cocr_icon      = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\icon_cocr");
    m_discord_icon   = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\discord");
    m_github_icon    = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\github");
    m_githubHXR_icon = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\github");
    m_gitea_icon     = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\gitea");
    m_vk_icon        = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\vk");
    m_stalkerue_icon = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\stalkerue");
}

UIAboutForm::~UIAboutForm() {}

void UIAboutForm::Draw()
{
#if defined(MIXED)
    LPCSTR buildName = "AXR SDK Mixed x64";
#elif defined(DEBUG)
    LPCSTR buildName = "AXR SDK Debug x64";
#else
    LPCSTR buildName = "AXR SDK Release x64";
#endif
    LPCSTR buildDate = __DATE__;
    LPCSTR titleName       = "CoCRTeam[HybridXRay]"_RU >> u8"CoCRTeam[HybridXRay]";
    LPCSTR  titleInfo       = "Information about Build:"_RU >> u8"Информация о Билде:";
    LPCSTR  versionSDK      = "HybridXRay SDK v.0.8.1b"_RU >> u8"HybridXRay СДК v.0.8.1b";
    LPCSTR  ButtonClose     = "Close"_RU >> u8"Закрыть";

    ImVec2 sizeImage       = ImVec2(150.0f, 150.0f);   // Размер изображения, которое мы хотим сделать видимым
    ImVec2 sizeButton      = ImVec2(22.0f, 22.0f);     // Размер кнопки, которое мы хотим сделать видимым
    ImVec2 sizeButtonClose = ImVec2(55.0f, 22.0f);     // Размер кнопки, которое мы хотим сделать видимым

    ImGui::BeginChild("Center", ImVec2(400, 500), true);
    // Картинка
    {
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - sizeImage.x) / 2);
        ImGui::Image(m_cocr_icon.Get(), ImVec2(sizeImage));
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleName).x) / 2);
        ImGui::TextColored(ImVec4(0, 1, 0, 0.9), titleName);
    }
    ImGui::Separator();
    ImGui::NewLine();
    ImGui::Spacing();
    // Версия Редактора
    {
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(1, 1, 0, 0.8), "Version SDK:     [ %s ]"_RU >> u8"Версия СДК:     [ %s ]", versionSDK);
        ImGui::NewLine();
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(1, 1, 0, 0.8), "Editor:                  %s ", UI->EditorDesc());
    }
    ImGui::NewLine();
    ImGui::Separator();
    // Инфо Build
    {
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleInfo).x) / 2);
        ImGui::TextColored(ImVec4(1, 0, 0, 0.9), titleInfo);
        ImGui::NewLine();
        ImGui::Spacing();
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(1, 1, 0, 1), "Build:        [ %s ]"_RU >> u8"Билд:        [ %s ]", buildName);
        ImGui::NewLine();
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(1, 1, 0, 1), "Data:         [ %s ]"_RU >> u8"Дата:        [ %s ]", buildDate);
        ImGui::NewLine();
        ImGui::SameLine(0, 15);
        ImGui::NewLine();
        ImGui::SameLine(0, 15);
    }
    ImGui::NewLine();
    ImGui::Separator();
    ImGui::NewLine();
    ImGui::Spacing();
    // Копирайты
    {
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), "(C) GSC Game World 2003-2009");
        ImGui::NewLine();
        // Red Projects
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), "(C) Red Projects 2020-2022");
        // Кнопка в Discord
        {
            ImGui::SameLine(0, 40);
            if (ImGui::ImageButton(m_discord_icon.Get(), sizeButton))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://discord.gg/dbBdK2GxKf", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the Discord server 'Red Projects'"_RU >> u8"Открыть сервер Discord 'Red Projects'");
            }
        }
        // Кнопка на GitHub
        {
            ImGui::SameLine(0, 5);
            if (ImGui::ImageButton(m_github_icon.Get(), sizeButton))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://github.com/RedPandaProjects/XRayEngine", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the 'Red Projects' repository on GitHub"_RU >> u8"Открыть репозиторий 'Red Projects' на GitHub");
            }
        }
        // Кнопка на Gitea
        {
            ImGui::SameLine(0, 5);
            if (ImGui::ImageButton(m_gitea_icon.Get(), sizeButton))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://git.s2ue.org/RedProjects/XRayEngine", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the 'Red Projects' repository on Gitea"_RU >> u8"Открыть репозиторий 'Red Projects' на Gitea");
            }
        }
        // Кнопка на сайт
        {
            ImGui::SameLine(0, 5);
            if (ImGui::ImageButton(m_stalkerue_icon.Get(), ImVec2(88, 22)))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://s2ue.org", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the 'Red Projects' website"_RU >> u8"Открыть сайт 'Red Projects'");
            }
        }
        ImGui::NewLine();
        // CoCRTeam[HybridXRay]
        ImGui::SameLine(0, 15);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), "(C) CoCRTeam[HybridXRay] 2023");
        // Кнопка в ВК
        {
            ImGui::SameLine(0, 8);
            if (ImGui::ImageButton(m_vk_icon.Get(), sizeButton))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://vk.com/cocr_team", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the VK group of the 'CoCRTeam' team, the 'HybridXRay' project"_RU >> u8"Открыть группу ВК команды 'CoCRTeam', проекта 'HybridXRay'");
            }
        }
        // Кнопка на GitHub
        {
            ImGui::SameLine(0, 5);
            if (ImGui::ImageButton(m_githubHXR_icon.Get(), sizeButton))
            {
                // Открыть ссылку
                ShellExecuteA(nullptr, "open", "https://github.com/Roman-n/HybridXRay?#readme", nullptr, nullptr, SW_SHOWNORMAL);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Open the 'HybridXRay' repository on GitHub"_RU >> u8"Открыть репозиторий 'HybridXRay' на GitHub");
            }
        }
    }
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - sizeButtonClose.x) / 2);
    if (ImGui::Button(ButtonClose, sizeButtonClose))
    {
        bOpen = false;
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

void UIAboutForm::Update()
{
    if (Form)
    {
        if (!Form->IsClosed())
        {
            if (ImGui::BeginPopupModal("About Editor"_RU >> u8"О Редакторе", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize, true))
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

void UIAboutForm::Show()
{
    if (Form)
        return;
    Form = xr_new<UIAboutForm>();
}

void UIAboutForm::Shutdown()
{
    xr_delete(Form);
}
