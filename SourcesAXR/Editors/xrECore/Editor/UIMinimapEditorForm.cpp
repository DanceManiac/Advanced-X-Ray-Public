// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIMinimapEditorForm.cpp
#include "ui_main.h"
#include <d3dx11tex.h>
#include "../Engine/Image.h"
#include "UIMinimapEditorForm.h"

UIMinimapEditorForm* UIMinimapEditorForm::Form = nullptr;

UIMinimapEditorForm::UIMinimapEditorForm()
{
    m_TextureRemove = nullptr;
    m_Texture       = nullptr;
}

UIMinimapEditorForm::~UIMinimapEditorForm()
{
    if (m_TextureRemove)
        m_TextureRemove->Release();
    if (m_Texture)
        m_Texture->Release();
}

void UIMinimapEditorForm::Draw()
{
    if (m_TextureRemove)
    {
        m_TextureRemove->Release();
        m_TextureRemove = nullptr;
    }

    if (!m_Texture)
    {
        m_Texture = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\ed_nodata").Detach();
    }

    const float Side = _max(64.f, _min(750.f, _min(ImGui::GetIO().DisplaySize.x - 48.f, ImGui::GetIO().DisplaySize.y - 108.f)));
    ImGui::Image(m_Texture, ImVec2(Side, Side));

    if (ImGui::Button("Load"_RU >> u8"Загрузить"))
        LoadClick();
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

void UIMinimapEditorForm::Update()
{
    if (Form)
    {
        if (!Form->IsClosed())
        {
            if (ImGui::BeginPopupModal("MinimapEditor"_RU >> u8"Редактор МиниКарты", &Form->bOpen, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize, true))
            {
                Form->Draw();
                ImGui::EndPopup();
            }
            else
            {
                Form->bOpen = false;
                ImGui::CloseCurrentPopup();
            }
        }
        else
        {
            xr_delete(Form);
        }
    }
}

void UIMinimapEditorForm::Show()
{
    if (Form)
        return;
    Form        = xr_new<UIMinimapEditorForm>();
    Form->bOpen = true;
}

void UIMinimapEditorForm::LoadClick()
{
    xr_string Name;
    if (!EFS.GetOpenName("$import$", Name))
        return;
    ImTextureID Image = nullptr;
    const auto Device = xrUIManager::GetDevice();
    const auto Ext = strext(Name.c_str());
    if (Ext && !stricmp(Ext, ".dds"))
        D3DX11CreateShaderResourceViewFromFileA(Device, Name.c_str(), nullptr, nullptr, &Image, nullptr);
    else
    {
        CEditorImage Map;
        if (Map.LoadTGA(Name.c_str(), true))
        {
            D3D11_TEXTURE2D_DESC Desc = {};
            Desc.Width = Map.dwWidth;
            Desc.Height = Map.dwHeight;
            Desc.MipLevels = Desc.ArraySize = Desc.SampleDesc.Count = 1;
            Desc.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
            Desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA Pixels = { Map.pData, Map.dwWidth * 4, 0 };
            Microsoft::WRL::ComPtr<ID3D11Texture2D> Texture;
            if (SUCCEEDED(Device->CreateTexture2D(&Desc, &Pixels, &Texture)))
                Device->CreateShaderResourceView(Texture.Get(), nullptr, &Image);
        }
    }
    if (!Image)
    {
        ELog.DlgMsg(mtError, "Unable to load map '%s'", Name.c_str());
        return;
    }
    // The previous SRV is still referenced by the draw list until the next frame.
    m_TextureRemove = m_Texture;
    m_Texture = Image;
}

void UIMinimapEditorForm::Shutdown()
{
    xr_delete(Form);
}
