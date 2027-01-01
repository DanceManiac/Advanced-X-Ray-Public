#pragma once
class UIPropertiesForm;
class UILPropertiesFrom: public xrUI
{
    UIPropertiesForm& Properties;
public:
    explicit UILPropertiesFrom(UIPropertiesForm& Items);
    virtual ~UILPropertiesFrom();
    virtual void Draw();
    IC void      Open()
    {
        bOpen = true;
    }
    IC void Close()
    {
        bOpen = false;
    }
};
