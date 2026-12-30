#pragma once
#include "../../xrECore/Editor/EditorTexture.h"
class UILeftBarForm;
class UITopBarForm;
class UIRenderForm;
class UIMainMenuForm;
class UILPropertiesFrom;

class UIMainForm: public xrUI
{
public:
    UIMainForm();
    bool Initialize();
    virtual ~UIMainForm();
    virtual void      Draw();
    bool              Frame();

    IC UILeftBarForm* GetLeftBarForm()
    {
        return m_LeftBar;
    }
    IC UITopBarForm* GetTopBarForm()
    {
        return m_TopBar;
    }
    IC UIRenderForm* GetRenderForm()
    {
        return m_Render;
    }
    IC UILPropertiesFrom* GetPropertiesFrom()
    {
        return m_Properties;
    }
    IC class UIWorldPropertiesFrom* GetWorldPropertiesFrom()
    {
        return m_WorldProperties;
    }

private:
    UITopBarForm*                m_TopBar;
    UIRenderForm*                m_Render;
    UIMainMenuForm*              m_MainMenu;
    UILeftBarForm*               m_LeftBar;
    UILPropertiesFrom*           m_Properties;
    class UIWorldPropertiesFrom* m_WorldProperties;

private:
    void DrawContextMenu();
    void DrawRenderToolBar(ImVec2 Pos, ImVec2 Size);

private:
    EditorTexture m_tMenu;

    // Action
    EditorTexture m_tSelect;
    EditorTexture m_tAdd;
    EditorTexture m_tMove;
    EditorTexture m_tRotate;
    EditorTexture m_tScale;

    // Snap
    EditorTexture m_tGSnap;
    EditorTexture m_tOSnap;
    EditorTexture m_tMoveToSnap;
    EditorTexture m_tNSnap;
    EditorTexture m_tVSnap;
    EditorTexture m_tASnap;
    EditorTexture m_tMSnap;

    EditorTexture m_tZoom;
    EditorTexture m_tZoomSel;

    EditorTexture m_tGrid;
    EditorTexture m_tScaleGrid;
    EditorTexture m_tAngle;

    EditorTexture m_tShowPivot;
    EditorTexture m_tCsLocal;
    EditorTexture m_tNuScale;
    EditorTexture m_tEdgedFaces;

    // Axis
    EditorTexture m_tShowAxisMove;
    EditorTexture m_tX;
    EditorTexture m_tY;
    EditorTexture m_tZ;
    EditorTexture m_tZX;

    // View
    EditorTexture m_tVFront;
    EditorTexture m_tVBack;
    EditorTexture m_tVLeft;
    EditorTexture m_tVRight;
    EditorTexture m_tVTop;
    EditorTexture m_tVBottom;
    EditorTexture m_tVReset;

    // Camera
    EditorTexture m_tPlaneMove;
    EditorTexture m_tArcBall;
    EditorTexture m_tFreeFly;
};
extern UIMainForm* MainForm;
