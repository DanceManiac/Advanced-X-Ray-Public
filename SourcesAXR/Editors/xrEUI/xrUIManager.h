#pragma once
enum TShiftState_
{
    ssNone  = 0,
    ssShift = 1,
    ssLeft  = 2,
    ssRight = 4,
    ssCtrl  = 8,
    ssAlt   = 16,
};
using TShiftState             = int;
constexpr int   UIToolBarSize = 24;
class XREUI_API xrUIManager
{
public:
    xrUIManager();
    void                             Push(xrUI* ui, bool need_deleted = true);

    template<typename T> inline bool IsPushedOfType() const
    {
        return std::any_of(m_UIArray.begin(), m_UIArray.end(),
            [](xrUI* Form)
            {
                return dynamic_cast<T*>(Form);
            });
    }

    void Draw();

    virtual ~xrUIManager();

    LRESULT      WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    bool         Initialize(HWND hWnd, ID3D11Device* Device, const char* ini_path);
    void         ActivateLayout(const char* Name);
    void         Destroy();
    static ID3D11Device* GetDevice();

    void         ResetBegin();
    void         ResetEnd();
    virtual bool ApplyShortCut(DWORD Key, TShiftState Shift) = 0;

    inline float GetMenuBarHeight() const
    {
        return m_MenuBarHeight;
    }
    inline TShiftState GetShiftState() const
    {
        return m_ShiftState;
    };
    virtual bool IsPlayInEditor()
    {
        return false;
    }

protected:
    virtual void OnDrawUI();

private:
    float            m_MenuBarHeight;
    void             ApplyShortCut(DWORD Key);
    TShiftState      m_ShiftState = ssNone;
    xr_vector<xrUI*> m_UIArray;
    string_path      m_name_ini;
};
