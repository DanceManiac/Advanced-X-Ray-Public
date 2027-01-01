#pragma once
class UILeftBarForm: public xrUI
{
public:
    UILeftBarForm();
    virtual ~UILeftBarForm();
    virtual void Draw();
    IC bool      IsUseSnapList() const
    {
        return m_UseSnapList;
    }
    IC bool IsSnapListMode() const
    {
        return m_SnapListMode;
    }

private:
    friend class EditorSession;
    bool m_UseSnapList;
    bool m_SnapListMode;
    int  m_SnapItem_Current;
};
