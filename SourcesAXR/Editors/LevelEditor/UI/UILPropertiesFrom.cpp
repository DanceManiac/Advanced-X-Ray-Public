#include "../../xrEProps/stdafx.h"
#include "UILPropertiesFrom.h"

UILPropertiesFrom::UILPropertiesFrom(UIPropertiesForm& Items) : Properties(Items) {}

UILPropertiesFrom::~UILPropertiesFrom() {}

void UILPropertiesFrom::Draw()
{
    if (bOpen)
    {
        if (ImGui::Begin("Properties"_RU >> u8"Свойства", &bOpen))
        {
            Properties.Draw();
        }
        ImGui::End();
    }
}
