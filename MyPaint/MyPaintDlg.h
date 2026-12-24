#pragma once

#include "Core/PaintTypes.h"
#include "UI/CanvasWnd.h"
#include <array>

class CMyPaintDlg : public CDialog
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* pMsg) override;
    void OnOK() override;
    void OnCancel() override;

    afx_msg void OnClose();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);

    afx_msg void OnToolSelected(UINT nID);
    afx_msg void OnPaletteSelected(UINT nID);
    afx_msg void OnColorSelect();
    afx_msg void OnUndo();
    afx_msg void OnRedo();
    afx_msg void OnClearCanvas();
    afx_msg void OnOpenImage();
    afx_msg void OnSaveImage();

    DECLARE_MESSAGE_MAP()

private:
    void HideTemplateControls();
    void CreateDynamicControls();
    void LayoutControls(int clientW, int clientH);
    void UpdateUiState();
    void UpdateStatusText(int cursorX, int cursorY, bool inside);
    int ScaleDpi(int px) const noexcept;

    HICON m_hIcon = nullptr;
    CFont m_uiFont;
    int m_dpi = 96;
    bool m_uiReady = false;

    std::array<CButton, 6> m_toolButtons;
    CButton m_btnUndo;
    CButton m_btnRedo;
    CButton m_btnClear;
    CButton m_btnOpen;
    CButton m_btnSave;

    CButton m_btnColorSelect;
    CButton m_btnColorPreview;
    std::array<CButton, CtrlId::kPaletteCount> m_paletteButtons;

    CStatic m_lblWidth;
    CSliderCtrl m_sliderWidth;

    CanvasWnd m_canvas;
    CStatic m_lblStatus;

    int m_lastCursorX = -1;
    int m_lastCursorY = -1;
    bool m_lastCursorInside = false;
};
