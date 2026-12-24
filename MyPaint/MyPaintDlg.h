#pragma once

#include "Core/PaintTypes.h"
#include "Processing/VisionTypes.h"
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
    afx_msg void OnDestroy();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);

    afx_msg void OnToolSelected(UINT nID);
    afx_msg void OnPaletteSelected(UINT nID);
    afx_msg void OnColorSelect();
    afx_msg void OnUndo();
    afx_msg void OnRedo();
    afx_msg void OnClearCanvas();
    afx_msg void OnOpenImage();
    afx_msg void OnSaveImage();

    afx_msg void OnVisionToggle();
    afx_msg void OnVisionOptionChanged();
    afx_msg void OnVisionMinAreaEditChanged();
    afx_msg void OnVisionMinAreaEditKillFocus();
    afx_msg void OnVisionApply();
    afx_msg void OnVisionClose();

    DECLARE_MESSAGE_MAP()

private:
    void HideTemplateControls();
    void CreateDynamicControls();
    void CreateVisionPanelControls();
    void LayoutControls(int clientW, int clientH);
    void LayoutVisionPanel(int left, int top, int width, int height);
    void SetVisionPanelVisible(bool visible);
    void SyncVisionConfigFromControls();
    void SyncVisionControlsEnabled();
    void SetMinAreaEditText(int area);
    bool TryReadMinAreaFromEdit(int& outArea) const;
    void NormalizeMinAreaEditAndRefresh(bool runImmediately);
    void ScheduleVisionPreview();
    void RunVisionPreviewNow();
    void OnVisionResultUpdated(const Processing::PipelineResult& result);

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
    CButton m_btnVisionToggle;

    CButton m_btnColorSelect;
    CButton m_btnColorPreview;
    std::array<CButton, CtrlId::kPaletteCount> m_paletteButtons;

    CStatic m_lblWidth;
    CSliderCtrl m_sliderWidth;

    CanvasWnd m_canvas;
    CStatic m_lblStatus;

    // Vision Inspector dynamic panel controls
    bool m_visionPanelVisible = false;
    bool m_isSyncingVisionUi = false;
    Processing::PipelineConfig m_visionConfig;
    CButton m_grpVisionFrame;
    CStatic m_lblVisionDenoise;
    CComboBox m_cmbVisionDenoise;
    CStatic m_lblVisionSegment;
    CComboBox m_cmbVisionSegment;
    CButton m_chkVisionOtsu;
    CButton m_chkVisionInvert;
    CStatic m_lblVisionThresh;
    CSliderCtrl m_sldVisionThresh;
    CStatic m_lblVisionMorph;
    CComboBox m_cmbVisionMorph;
    CComboBox m_cmbVisionKernel;
    CComboBox m_cmbVisionIter;
    CStatic m_lblVisionFeature;
    CButton m_chkVisionCcl;
    CButton m_chkVisionOverlay;
    CStatic m_lblVisionMinArea;
    CEdit m_editVisionMinArea;
    CSliderCtrl m_sldVisionMinArea;
    CStatic m_lblVisionView;
    CComboBox m_cmbVisionView;
    CStatic m_lblVisionSummary;
    CButton m_btnVisionApply;
    CButton m_btnVisionClose;

    int m_lastCursorX = -1;
    int m_lastCursorY = -1;
    bool m_lastCursorInside = false;
};
