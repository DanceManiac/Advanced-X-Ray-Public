#pragma once
class UIPropertiesForm;
class UIWorldPropertiesFrom: public xrUI
{
    UIPropertiesForm& Properties;
public:
    explicit UIWorldPropertiesFrom(UIPropertiesForm& Items);
    virtual ~UIWorldPropertiesFrom();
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
