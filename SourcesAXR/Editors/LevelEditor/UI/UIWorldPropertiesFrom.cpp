#include "../../xrEProps/stdafx.h"
#include "UIWorldPropertiesFrom.h"

UIWorldPropertiesFrom::UIWorldPropertiesFrom(UIPropertiesForm& Items) : Properties(Items) {}

UIWorldPropertiesFrom::~UIWorldPropertiesFrom() {}

void UIWorldPropertiesFrom::Draw()
{
    if (bOpen)
    {
        if (ImGui::Begin("World Properties"_RU >> u8"Мировые свойства", &bOpen))
        {
            Properties.Draw();
        }
        ImGui::End();
    }
}
