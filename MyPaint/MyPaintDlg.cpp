#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"

#include <afxdlgs.h>
#include <algorithm>
#include <array>
#include <cwchar>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr UINT kVisionDebounceMs = 40u;
    constexpr int kMinAreaMin = 1;
    constexpr int kMinAreaMax = 50000;
    constexpr int kMinAreaSliderMax = 1000;

    constexpr std::array<COLORREF, CtrlId::kPaletteCount> kPaletteColors = {
        RGB(0, 0, 0),
        RGB(127, 127, 127),
        RGB(136, 0, 21),
        RGB(237, 28, 36),
        RGB(255, 127, 39),
        RGB(255, 242, 0),
        RGB(34, 177, 76),
        RGB(0, 162, 232),
        RGB(63, 72, 204),
        RGB(163, 73, 164),
        RGB(185, 122, 87),
        RGB(255, 255, 255)
    };

    const wchar_t* ToolDisplayName(ToolType tool) noexcept
    {
        switch (tool)
        {
        case ToolType::Pen:       return L"펜";
        case ToolType::Eraser:    return L"지우개";
        case ToolType::Line:      return L"직선";
        case ToolType::Rectangle: return L"사각형";
        case ToolType::Ellipse:   return L"타원";
        case ToolType::Fill:      return L"채우기";
        default:                  return L"펜";
        }
    }

    ToolType ControlIdToTool(UINT nID) noexcept
    {
        switch (nID)
        {
        case CtrlId::kToolPen:     return ToolType::Pen;
        case CtrlId::kToolEraser:  return ToolType::Eraser;
        case CtrlId::kToolLine:    return ToolType::Line;
        case CtrlId::kToolRect:    return ToolType::Rectangle;
        case CtrlId::kToolEllipse: return ToolType::Ellipse;
        case CtrlId::kToolFill:    return ToolType::Fill;
        default:                   return ToolType::Pen;
        }
    }
}

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_CLOSE()
    ON_WM_DESTROY()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_HSCROLL()
    ON_WM_TIMER()
    ON_WM_DRAWITEM()
    ON_COMMAND_RANGE(CtrlId::kToolPen, CtrlId::kToolFill, &CMyPaintDlg::OnToolSelected)
    ON_COMMAND_RANGE(
        CtrlId::kPaletteBase,
        CtrlId::kPaletteBase + CtrlId::kPaletteCount - 1,
        &CMyPaintDlg::OnPaletteSelected)
    ON_BN_CLICKED(CtrlId::kColorSelect, &CMyPaintDlg::OnColorSelect)
    ON_BN_CLICKED(CtrlId::kColorPreview, &CMyPaintDlg::OnColorSelect)
    ON_BN_CLICKED(CtrlId::kUndo, &CMyPaintDlg::OnUndo)
    ON_BN_CLICKED(CtrlId::kRedo, &CMyPaintDlg::OnRedo)
    ON_BN_CLICKED(CtrlId::kClear, &CMyPaintDlg::OnClearCanvas)
    ON_BN_CLICKED(CtrlId::kOpen, &CMyPaintDlg::OnOpenImage)
    ON_BN_CLICKED(CtrlId::kSave, &CMyPaintDlg::OnSaveImage)
    ON_BN_CLICKED(CtrlId::kVisionToggle, &CMyPaintDlg::OnVisionToggle)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbDenoise, &CMyPaintDlg::OnVisionOptionChanged)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbSegment, &CMyPaintDlg::OnVisionOptionChanged)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbMorph, &CMyPaintDlg::OnVisionOptionChanged)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbKernel, &CMyPaintDlg::OnVisionOptionChanged)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbIter, &CMyPaintDlg::OnVisionOptionChanged)
    ON_CBN_SELCHANGE(CtrlId::kVisionCmbView, &CMyPaintDlg::OnVisionOptionChanged)
    ON_BN_CLICKED(CtrlId::kVisionChkOtsu, &CMyPaintDlg::OnVisionOptionChanged)
    ON_BN_CLICKED(CtrlId::kVisionChkInvert, &CMyPaintDlg::OnVisionOptionChanged)
    ON_BN_CLICKED(CtrlId::kVisionChkCcl, &CMyPaintDlg::OnVisionOptionChanged)
    ON_BN_CLICKED(CtrlId::kVisionChkOverlay, &CMyPaintDlg::OnVisionOptionChanged)
    ON_EN_CHANGE(CtrlId::kVisionEditMinArea, &CMyPaintDlg::OnVisionMinAreaEditChanged)
    ON_EN_KILLFOCUS(CtrlId::kVisionEditMinArea, &CMyPaintDlg::OnVisionMinAreaEditKillFocus)
    ON_BN_CLICKED(CtrlId::kVisionBtnApply, &CMyPaintDlg::OnVisionApply)
    ON_BN_CLICKED(CtrlId::kVisionBtnClose, &CMyPaintDlg::OnVisionClose)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent)
    : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
    m_hIcon = AfxGetApp()->LoadStandardIcon(IDI_APPLICATION);
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);
    SetWindowText(L"MyPaint");

    ModifyStyle(0, WS_CLIPCHILDREN);

    {
        CClientDC dc(this);
        m_dpi = dc.GetDeviceCaps(LOGPIXELSY);
        if (m_dpi <= 0)
        {
            m_dpi = 96;
        }
    }

    LOGFONT lf{};
    lf.lfHeight = -::MulDiv(9, m_dpi, 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, L"Malgun Gothic");
    m_uiFont.CreateFontIndirect(&lf);

    HideTemplateControls();
    CreateDynamicControls();
    CreateVisionPanelControls();
    SetVisionPanelVisible(false);

    const int initW = ScaleDpi(1180);
    const int initH = ScaleDpi(760);
    SetWindowPos(nullptr, 0, 0, initW, initH, SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();

    CRect clientRect;
    GetClientRect(&clientRect);
    LayoutControls(clientRect.Width(), clientRect.Height());

    m_uiReady = true;
    SyncVisionControlsEnabled();
    UpdateUiState();
    UpdateStatusText(-1, -1, false);

    return TRUE;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg != nullptr && (pMsg->message == WM_KEYDOWN || pMsg->message == WM_KEYUP))
    {
        if (pMsg->wParam == VK_SHIFT || pMsg->wParam == VK_LSHIFT || pMsg->wParam == VK_RSHIFT)
        {
            const bool shiftDown = (pMsg->message == WM_KEYDOWN) ||
                                   ((::GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0) ||
                                   ((::GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0);
            m_canvas.OnShiftKeyStateChanged(shiftDown);
        }
    }

    if (pMsg != nullptr && pMsg->message == WM_KEYDOWN)
    {
        if (pMsg->wParam == VK_RETURN)
        {
            if (::IsWindow(m_editVisionMinArea.GetSafeHwnd()) &&
                pMsg->hwnd == m_editVisionMinArea.GetSafeHwnd())
            {
                NormalizeMinAreaEditAndRefresh(true);
            }
            return TRUE;
        }

        if (pMsg->wParam == VK_ESCAPE)
        {
            KillTimer(CtrlId::kVisionDebounceTimer);
            m_canvas.CancelCurrentOperation();
            return TRUE;
        }

        const bool ctrlPressed = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrlPressed)
        {
            if (pMsg->wParam == 'Z')
            {
                const bool shiftPressed = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (shiftPressed)
                {
                    OnRedo();
                }
                else
                {
                    OnUndo();
                }
                return TRUE;
            }
            if (pMsg->wParam == 'Y')
            {
                OnRedo();
                return TRUE;
            }
            if (pMsg->wParam == 'O')
            {
                OnOpenImage();
                return TRUE;
            }
            if (pMsg->wParam == 'S')
            {
                OnSaveImage();
                return TRUE;
            }
        }
    }

    return CDialog::PreTranslateMessage(pMsg);
}

void CMyPaintDlg::OnOK()
{
    // Enter 키로 대화 상자가 닫히지 않도록 기본 동작 차단
}

void CMyPaintDlg::OnCancel()
{
    // ESC 키로 대화 상자가 닫히지 않도록 기본 동작 차단
}

void CMyPaintDlg::OnClose()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    EndDialog(IDCANCEL);
}

void CMyPaintDlg::OnDestroy()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    CDialog::OnDestroy();
}

void CMyPaintDlg::OnSize(UINT nType, int cx, int cy)
{
    CDialog::OnSize(nType, cx, cy);

    if (m_uiReady && nType != SIZE_MINIMIZED)
    {
        LayoutControls(cx, cy);
    }
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
    CDialog::OnGetMinMaxInfo(lpMMI);
    if (lpMMI != nullptr)
    {
        lpMMI->ptMinTrackSize.x = ScaleDpi(960);
        lpMMI->ptMinTrackSize.y = ScaleDpi(680);
    }
}

void CMyPaintDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    if (pScrollBar != nullptr)
    {
        const HWND sliderHwnd = pScrollBar->GetSafeHwnd();
        if (sliderHwnd == m_sliderWidth.GetSafeHwnd())
        {
            const int pos = m_sliderWidth.GetPos();
            m_canvas.SetStrokeWidth(pos);
            UpdateUiState();
            return;
        }

        if (sliderHwnd == m_sldVisionThresh.GetSafeHwnd())
        {
            m_visionConfig.threshold = m_sldVisionThresh.GetPos();
            CString text;
            text.Format(L"임계값: %d", m_visionConfig.threshold);
            m_lblVisionThresh.SetWindowText(text);
            ScheduleVisionPreview();
            return;
        }

        if (sliderHwnd == m_sldVisionMinArea.GetSafeHwnd())
        {
            const int pos = m_sldVisionMinArea.GetPos();
            m_visionConfig.minBlobArea = pos;
            SetMinAreaEditText(pos);
            ScheduleVisionPreview();
            return;
        }
    }

    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

void CMyPaintDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == CtrlId::kVisionDebounceTimer)
    {
        KillTimer(CtrlId::kVisionDebounceTimer);
        if (m_visionPanelVisible)
        {
            RunVisionPreviewNow();
        }
        return;
    }

    CDialog::OnTimer(nIDEvent);
}

void CMyPaintDlg::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    if (lpDrawItemStruct == nullptr)
    {
        CDialog::OnDrawItem(nIDCtl, lpDrawItemStruct);
        return;
    }

    COLORREF swatchColor = RGB(0, 0, 0);
    bool isSwatch = false;
    bool isSelected = false;

    if (nIDCtl == static_cast<int>(CtrlId::kColorPreview))
    {
        swatchColor = m_canvas.GetSettings().color;
        isSwatch = true;
    }
    else if (nIDCtl >= static_cast<int>(CtrlId::kPaletteBase) &&
             nIDCtl < static_cast<int>(CtrlId::kPaletteBase + CtrlId::kPaletteCount))
    {
        const std::size_t idx = static_cast<std::size_t>(nIDCtl - static_cast<int>(CtrlId::kPaletteBase));
        swatchColor = kPaletteColors[idx];
        isSwatch = true;
        isSelected = (swatchColor == m_canvas.GetSettings().color);
    }

    if (!isSwatch)
    {
        CDialog::OnDrawItem(nIDCtl, lpDrawItemStruct);
        return;
    }

    CDC dc;
    dc.Attach(lpDrawItemStruct->hDC);

    CRect rect(lpDrawItemStruct->rcItem);
    dc.FillSolidRect(&rect, swatchColor);

    const COLORREF borderColor = isSelected ? RGB(0, 120, 215) : RGB(110, 110, 110);
    dc.Draw3dRect(&rect, borderColor, borderColor);
    if (isSelected)
    {
        CRect inner = rect;
        inner.DeflateRect(1, 1);
        dc.Draw3dRect(&inner, RGB(255, 255, 255), RGB(255, 255, 255));
    }

    dc.Detach();
}

void CMyPaintDlg::OnToolSelected(UINT nID)
{
    m_canvas.SetTool(ControlIdToTool(nID));
    UpdateUiState();
}

void CMyPaintDlg::OnPaletteSelected(UINT nID)
{
    const std::size_t idx = static_cast<std::size_t>(nID - CtrlId::kPaletteBase);
    if (idx < kPaletteColors.size())
    {
        m_canvas.SetColor(kPaletteColors[idx]);
        UpdateUiState();
    }
}

void CMyPaintDlg::OnColorSelect()
{
    CColorDialog colorDlg(m_canvas.GetSettings().color, CC_FULLOPEN | CC_RGBINIT, this);
    if (colorDlg.DoModal() == IDOK)
    {
        m_canvas.SetColor(colorDlg.GetColor());
        UpdateUiState();
    }
}

void CMyPaintDlg::OnUndo()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    if (m_canvas.Undo() && m_visionPanelVisible)
    {
        RunVisionPreviewNow();
    }
    UpdateUiState();
}

void CMyPaintDlg::OnRedo()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    if (m_canvas.Redo() && m_visionPanelVisible)
    {
        RunVisionPreviewNow();
    }
    UpdateUiState();
}

void CMyPaintDlg::OnClearCanvas()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    m_canvas.ClearCanvas();
    if (m_visionPanelVisible)
    {
        RunVisionPreviewNow();
    }
    UpdateUiState();
}

void CMyPaintDlg::OnOpenImage()
{
    constexpr wchar_t kFilter[] =
        L"이미지 파일 (*.bmp;*.png;*.jpg;*.jpeg)|*.bmp;*.png;*.jpg;*.jpeg|"
        L"BMP (*.bmp)|*.bmp|PNG (*.png)|*.png|JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|"
        L"모든 파일 (*.*)|*.*||";

    CFileDialog dlg(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, kFilter, this);
    if (dlg.DoModal() != IDOK)
    {
        return;
    }

    KillTimer(CtrlId::kVisionDebounceTimer);
    if (!m_canvas.OpenImage(dlg.GetPathName()))
    {
        MessageBox(L"이미지를 열 수 없습니다.", L"MyPaint", MB_OK | MB_ICONERROR);
        return;
    }

    if (m_visionPanelVisible)
    {
        RunVisionPreviewNow();
    }
    UpdateUiState();
    UpdateStatusText(m_lastCursorX, m_lastCursorY, m_lastCursorInside);
}

void CMyPaintDlg::OnSaveImage()
{
    constexpr wchar_t kFilter[] =
        L"PNG 이미지 (*.png)|*.png|"
        L"BMP 이미지 (*.bmp)|*.bmp|"
        L"JPEG 이미지 (*.jpg)|*.jpg||";

    CFileDialog dlg(
        FALSE,
        L"png",
        L"MyPaint.png",
        OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY,
        kFilter,
        this);

    if (dlg.DoModal() != IDOK)
    {
        return;
    }

    if (!m_canvas.SaveImage(dlg.GetPathName()))
    {
        MessageBox(L"이미지를 저장할 수 없습니다.", L"MyPaint", MB_OK | MB_ICONERROR);
    }
}

void CMyPaintDlg::OnVisionToggle()
{
    const bool show = (m_btnVisionToggle.GetCheck() == BST_CHECKED);
    SetVisionPanelVisible(show);

    CRect clientRect;
    GetClientRect(&clientRect);
    LayoutControls(clientRect.Width(), clientRect.Height());

    if (show)
    {
        RunVisionPreviewNow();
    }
    else
    {
        KillTimer(CtrlId::kVisionDebounceTimer);
        m_canvas.ClearVisionPreview();
    }
    UpdateUiState();
}

void CMyPaintDlg::OnVisionOptionChanged()
{
    SyncVisionConfigFromControls();
    SyncVisionControlsEnabled();
    if (m_visionPanelVisible)
    {
        RunVisionPreviewNow();
    }
}

void CMyPaintDlg::OnVisionMinAreaEditChanged()
{
    if (m_isSyncingVisionUi || !m_uiReady)
    {
        return;
    }

    int parsedArea = 0;
    if (!TryReadMinAreaFromEdit(parsedArea))
    {
        return;
    }

    const int clamped = (std::max)(kMinAreaMin, (std::min)(kMinAreaMax, parsedArea));
    m_visionConfig.minBlobArea = clamped;
    m_sldVisionMinArea.SetPos((std::min)(clamped, kMinAreaSliderMax));
    ScheduleVisionPreview();
}

void CMyPaintDlg::OnVisionMinAreaEditKillFocus()
{
    if (m_isSyncingVisionUi || !m_uiReady)
    {
        return;
    }

    NormalizeMinAreaEditAndRefresh(false);
}

void CMyPaintDlg::OnVisionApply()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    m_canvas.CommitVisionPreview(true);
    SetVisionPanelVisible(false);
    m_btnVisionToggle.SetCheck(BST_UNCHECKED);

    CRect clientRect;
    GetClientRect(&clientRect);
    LayoutControls(clientRect.Width(), clientRect.Height());
    UpdateUiState();
}

void CMyPaintDlg::OnVisionClose()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    m_canvas.ClearVisionPreview();
    SetVisionPanelVisible(false);
    m_btnVisionToggle.SetCheck(BST_UNCHECKED);

    CRect clientRect;
    GetClientRect(&clientRect);
    LayoutControls(clientRect.Width(), clientRect.Height());
    UpdateUiState();
}

void CMyPaintDlg::HideTemplateControls()
{
    CWnd* child = GetWindow(GW_CHILD);
    while (child != nullptr)
    {
        child->ShowWindow(SW_HIDE);
        child->EnableWindow(FALSE);
        child = child->GetWindow(GW_HWNDNEXT);
    }
}

void CMyPaintDlg::CreateDynamicControls()
{
    const int margin = ScaleDpi(8);
    const int gap = ScaleDpi(6);
    const int row1Y = ScaleDpi(8);
    const int rowH = ScaleDpi(28);
    const int row2Y = row1Y + rowH + ScaleDpi(8);

    // 1행: 그리기 도구 버튼 (라디오 푸시 스타일)
    const std::array<const wchar_t*, 6> toolLabels = {
        L"펜", L"지우개", L"직선", L"사각형", L"타원", L"채우기"
    };

    int x = margin;
    const int toolW = ScaleDpi(64);
    for (std::size_t i = 0; i < m_toolButtons.size(); ++i)
    {
        DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON | BS_PUSHLIKE;
        if (i == 0)
        {
            style |= WS_GROUP;
        }
        m_toolButtons[i].Create(
            toolLabels[i],
            style,
            CRect(x, row1Y, x + toolW, row1Y + rowH),
            this,
            CtrlId::kToolPen + static_cast<UINT>(i));
        m_toolButtons[i].SetFont(&m_uiFont);
        x += toolW + gap;
    }
    m_toolButtons[0].SetCheck(BST_CHECKED);

    // 1행 우측: 편집 · 파일 · 비전 검사 토글 버튼
    x += ScaleDpi(14);
    const int actionW = ScaleDpi(78);
    auto createActionButton = [&](CButton& btn, const wchar_t* text, UINT id, int width)
    {
        btn.Create(
            text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            CRect(x, row1Y, x + width, row1Y + rowH),
            this,
            id);
        btn.SetFont(&m_uiFont);
        x += width + gap;
    };

    createActionButton(m_btnUndo, L"실행 취소", CtrlId::kUndo, actionW);
    createActionButton(m_btnRedo, L"다시 실행", CtrlId::kRedo, actionW);
    createActionButton(m_btnClear, L"전체 지우기", CtrlId::kClear, ScaleDpi(86));
    x += ScaleDpi(10);
    createActionButton(m_btnOpen, L"열기", CtrlId::kOpen, ScaleDpi(58));
    createActionButton(m_btnSave, L"저장", CtrlId::kSave, ScaleDpi(58));
    x += ScaleDpi(10);

    const int visionToggleW = ScaleDpi(92);
    m_btnVisionToggle.Create(
        L"비전 검사",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_PUSHLIKE,
        CRect(x, row1Y, x + visionToggleW, row1Y + rowH),
        this,
        CtrlId::kVisionToggle);
    m_btnVisionToggle.SetFont(&m_uiFont);

    // 2행: 현재 색 미리보기 + 색상 선택 + 기본 팔레트 + 선 굵기
    x = margin;
    const int previewW = ScaleDpi(30);
    m_btnColorPreview.Create(
        L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        CRect(x, row2Y, x + previewW, row2Y + rowH),
        this,
        CtrlId::kColorPreview);
    x += previewW + gap;

    const int colorBtnW = ScaleDpi(82);
    m_btnColorSelect.Create(
        L"색상 선택...",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        CRect(x, row2Y, x + colorBtnW, row2Y + rowH),
        this,
        CtrlId::kColorSelect);
    m_btnColorSelect.SetFont(&m_uiFont);
    x += colorBtnW + ScaleDpi(10);

    const int swatchSize = ScaleDpi(24);
    const int swatchTop = row2Y + (rowH - swatchSize) / 2;
    const int swatchGap = ScaleDpi(4);
    for (int i = 0; i < CtrlId::kPaletteCount; ++i)
    {
        m_paletteButtons[static_cast<std::size_t>(i)].Create(
            L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            CRect(x, swatchTop, x + swatchSize, swatchTop + swatchSize),
            this,
            CtrlId::kPaletteBase + static_cast<UINT>(i));
        x += swatchSize + swatchGap;
    }

    x += ScaleDpi(14);
    const int widthLabelW = ScaleDpi(74);
    m_lblWidth.Create(
        L"굵기: 3 px",
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
        CRect(x, row2Y, x + widthLabelW, row2Y + rowH),
        this,
        CtrlId::kWidthLabel);
    m_lblWidth.SetFont(&m_uiFont);
    x += widthLabelW + gap;

    const int sliderW = ScaleDpi(150);
    m_sliderWidth.Create(
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        CRect(x, row2Y + ScaleDpi(2), x + sliderW, row2Y + rowH - ScaleDpi(2)),
        this,
        CtrlId::kWidthSlider);
    m_sliderWidth.SetRange(1, 30, TRUE);
    m_sliderWidth.SetTicFreq(5);
    m_sliderWidth.SetPos(m_canvas.GetSettings().strokeWidth);

    // 중앙 캔버스 및 하단 상태 표시줄
    m_canvas.CreateCanvas(this, CRect(0, 0, 100, 100), CtrlId::kCanvas);
    m_canvas.SetStateChangedCallback([this]() { UpdateUiState(); });
    m_canvas.SetCursorMovedCallback([this](int cx, int cy, bool inside) {
        UpdateStatusText(cx, cy, inside);
    });
    m_canvas.SetVisionUpdatedCallback([this](const Processing::PipelineResult& result) {
        OnVisionResultUpdated(result);
    });

    m_lblStatus.Create(
        L"",
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_LEFT,
        CRect(0, 0, 100, ScaleDpi(24)),
        this,
        CtrlId::kStatusLabel);
    m_lblStatus.SetFont(&m_uiFont);
}

void CMyPaintDlg::CreateVisionPanelControls()
{
    const CRect dummy(0, 0, 100, 24);
    const CRect comboRect(0, 0, 100, ScaleDpi(180));
    const DWORD labelStyle = WS_CHILD | SS_CENTERIMAGE | SS_LEFT;
    const DWORD comboStyle = WS_CHILD | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
    const DWORD checkStyle = WS_CHILD | WS_TABSTOP | BS_AUTOCHECKBOX;

    m_grpVisionFrame.Create(
        L"Vision Inspector",
        WS_CHILD | BS_GROUPBOX,
        dummy,
        this,
        CtrlId::kVisionGroupFrame);
    m_grpVisionFrame.SetFont(&m_uiFont);

    // Stage 1: 전처리
    m_lblVisionDenoise.Create(L"1. 전처리 (노이즈 제거)", labelStyle, dummy, this, CtrlId::kVisionLblDenoise);
    m_lblVisionDenoise.SetFont(&m_uiFont);

    m_cmbVisionDenoise.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbDenoise);
    m_cmbVisionDenoise.SetFont(&m_uiFont);
    m_cmbVisionDenoise.AddString(L"없음 (Grayscale)");
    m_cmbVisionDenoise.AddString(L"Gaussian 3x3");
    m_cmbVisionDenoise.AddString(L"Median 3x3");
    m_cmbVisionDenoise.SetCurSel(0);

    // Stage 2: 분할 / 윤곽
    m_lblVisionSegment.Create(L"2. 분할 / 윤곽", labelStyle, dummy, this, CtrlId::kVisionLblSegment);
    m_lblVisionSegment.SetFont(&m_uiFont);

    m_cmbVisionSegment.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbSegment);
    m_cmbVisionSegment.SetFont(&m_uiFont);
    m_cmbVisionSegment.AddString(L"이진화 (Binarize)");
    m_cmbVisionSegment.AddString(L"Sobel 엣지 검출");
    m_cmbVisionSegment.SetCurSel(0);

    m_chkVisionOtsu.Create(L"Otsu 자동", checkStyle, dummy, this, CtrlId::kVisionChkOtsu);
    m_chkVisionOtsu.SetFont(&m_uiFont);
    m_chkVisionOtsu.SetCheck(m_visionConfig.useOtsu ? BST_CHECKED : BST_UNCHECKED);

    m_chkVisionInvert.Create(L"어두운 객체(반전)", checkStyle, dummy, this, CtrlId::kVisionChkInvert);
    m_chkVisionInvert.SetFont(&m_uiFont);
    m_chkVisionInvert.SetCheck(m_visionConfig.invertForeground ? BST_CHECKED : BST_UNCHECKED);

    m_lblVisionThresh.Create(L"임계값: 128", labelStyle, dummy, this, CtrlId::kVisionLblThresh);
    m_lblVisionThresh.SetFont(&m_uiFont);

    m_sldVisionThresh.Create(
        WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        dummy,
        this,
        CtrlId::kVisionSldThresh);
    m_sldVisionThresh.SetRange(0, 255, TRUE);
    m_sldVisionThresh.SetTicFreq(32);
    m_sldVisionThresh.SetPos(m_visionConfig.threshold);

    // Stage 3: 형태 정제 (모폴로지)
    m_lblVisionMorph.Create(L"3. 형태 정제 (모폴로지)", labelStyle, dummy, this, CtrlId::kVisionLblMorph);
    m_lblVisionMorph.SetFont(&m_uiFont);

    m_cmbVisionMorph.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbMorph);
    m_cmbVisionMorph.SetFont(&m_uiFont);
    m_cmbVisionMorph.AddString(L"없음");
    m_cmbVisionMorph.AddString(L"침식 (Erode)");
    m_cmbVisionMorph.AddString(L"팽창 (Dilate)");
    m_cmbVisionMorph.AddString(L"열기 (Opening)");
    m_cmbVisionMorph.AddString(L"닫기 (Closing)");
    m_cmbVisionMorph.SetCurSel(0);

    m_cmbVisionKernel.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbKernel);
    m_cmbVisionKernel.SetFont(&m_uiFont);
    m_cmbVisionKernel.AddString(L"커널 3x3");
    m_cmbVisionKernel.AddString(L"커널 5x5");
    m_cmbVisionKernel.SetCurSel(0);

    m_cmbVisionIter.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbIter);
    m_cmbVisionIter.SetFont(&m_uiFont);
    m_cmbVisionIter.AddString(L"반복 1회");
    m_cmbVisionIter.AddString(L"반복 2회");
    m_cmbVisionIter.AddString(L"반복 3회");
    m_cmbVisionIter.SetCurSel(0);

    // Stage 4: 특징 추출 (CCL)
    m_lblVisionFeature.Create(L"4. 특징 추출 (2-Pass CCL)", labelStyle, dummy, this, CtrlId::kVisionLblFeature);
    m_lblVisionFeature.SetFont(&m_uiFont);

    m_chkVisionCcl.Create(L"Blob 검출", checkStyle, dummy, this, CtrlId::kVisionChkCcl);
    m_chkVisionCcl.SetFont(&m_uiFont);
    m_chkVisionCcl.SetCheck(m_visionConfig.enableCcl ? BST_CHECKED : BST_UNCHECKED);

    m_chkVisionOverlay.Create(L"오버레이 표시", checkStyle, dummy, this, CtrlId::kVisionChkOverlay);
    m_chkVisionOverlay.SetFont(&m_uiFont);
    m_chkVisionOverlay.SetCheck(m_visionConfig.showOverlay ? BST_CHECKED : BST_UNCHECKED);

    m_lblVisionMinArea.Create(L"최소 면적 (px):", labelStyle, dummy, this, CtrlId::kVisionLblMinArea);
    m_lblVisionMinArea.SetFont(&m_uiFont);

    m_editVisionMinArea.Create(
        WS_CHILD | WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_RIGHT,
        dummy,
        this,
        CtrlId::kVisionEditMinArea);
    m_editVisionMinArea.SetFont(&m_uiFont);
    m_editVisionMinArea.SetLimitText(5);
    SetMinAreaEditText(m_visionConfig.minBlobArea);

    m_sldVisionMinArea.Create(
        WS_CHILD | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        dummy,
        this,
        CtrlId::kVisionSldMinArea);
    m_sldVisionMinArea.SetRange(kMinAreaMin, kMinAreaSliderMax, TRUE);
    m_sldVisionMinArea.SetTicFreq(100);
    m_sldVisionMinArea.SetPos((std::min)(m_visionConfig.minBlobArea, kMinAreaSliderMax));

    // 단계별 뷰 전환
    m_lblVisionView.Create(L"미리보기 단계", labelStyle, dummy, this, CtrlId::kVisionLblView);
    m_lblVisionView.SetFont(&m_uiFont);

    m_cmbVisionView.Create(comboStyle, comboRect, this, CtrlId::kVisionCmbView);
    m_cmbVisionView.SetFont(&m_uiFont);
    m_cmbVisionView.AddString(L"원본 + 오버레이");
    m_cmbVisionView.AddString(L"Stage 1: 전처리");
    m_cmbVisionView.AddString(L"Stage 2: 분할 / 엣지");
    m_cmbVisionView.AddString(L"Stage 3: 모폴로지");
    m_cmbVisionView.SetCurSel(0);

    // 결과 요약 및 적용/닫기 버튼
    m_lblVisionSummary.Create(
        L"검출 대기 중",
        WS_CHILD | WS_BORDER | SS_LEFT | SS_NOPREFIX,
        dummy,
        this,
        CtrlId::kVisionSummary);
    m_lblVisionSummary.SetFont(&m_uiFont);

    m_btnVisionApply.Create(
        L"캔버스에 적용",
        WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
        dummy,
        this,
        CtrlId::kVisionBtnApply);
    m_btnVisionApply.SetFont(&m_uiFont);

    m_btnVisionClose.Create(
        L"닫기 (취소)",
        WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
        dummy,
        this,
        CtrlId::kVisionBtnClose);
    m_btnVisionClose.SetFont(&m_uiFont);
}

void CMyPaintDlg::LayoutControls(int clientW, int clientH)
{
    const int margin = ScaleDpi(8);
    const int gap = ScaleDpi(8);
    const int topAreaH = ScaleDpi(80);
    const int statusH = ScaleDpi(24);
    const int panelW = ScaleDpi(268);

    const int canvasTop = topAreaH;
    const int canvasBottom = (std::max)(canvasTop + ScaleDpi(120), clientH - statusH - margin);
    const int fullRight = (std::max)(margin + ScaleDpi(120), clientW - margin);

    const int canvasRight = m_visionPanelVisible
        ? (std::max)(margin + ScaleDpi(200), fullRight - panelW - gap)
        : fullRight;

    if (::IsWindow(m_canvas.GetSafeHwnd()))
    {
        m_canvas.MoveWindow(margin, canvasTop, canvasRight - margin, canvasBottom - canvasTop);
    }

    if (m_visionPanelVisible)
    {
        LayoutVisionPanel(canvasRight + gap, canvasTop, fullRight - (canvasRight + gap), canvasBottom - canvasTop);
    }

    if (::IsWindow(m_lblStatus.GetSafeHwnd()))
    {
        m_lblStatus.MoveWindow(
            margin,
            canvasBottom + ScaleDpi(4),
            fullRight - margin,
            statusH);
    }
}

void CMyPaintDlg::LayoutVisionPanel(int left, int top, int width, int height)
{
    if (!::IsWindow(m_grpVisionFrame.GetSafeHwnd()))
    {
        return;
    }

    m_grpVisionFrame.MoveWindow(left, top, width, height);

    const int padX = ScaleDpi(10);
    const int innerX = left + padX;
    const int innerW = (std::max)(ScaleDpi(120), width - padX * 2);
    const int halfGap = ScaleDpi(6);
    const int halfW = (innerW - halfGap) / 2;

    const int lblH = ScaleDpi(18);
    const int cmbH = ScaleDpi(24);
    const int chkH = ScaleDpi(20);
    const int sldH = ScaleDpi(24);
    const int btnH = ScaleDpi(28);
    const int smallGap = ScaleDpi(4);
    const int secGap = ScaleDpi(7);
    const int dropH = ScaleDpi(180);

    int y = top + ScaleDpi(20);

    // Stage 1
    m_lblVisionDenoise.MoveWindow(innerX, y, innerW, lblH);
    y += lblH + ScaleDpi(2);
    m_cmbVisionDenoise.MoveWindow(innerX, y, innerW, dropH);
    y += cmbH + secGap;

    // Stage 2
    m_lblVisionSegment.MoveWindow(innerX, y, innerW, lblH);
    y += lblH + ScaleDpi(2);
    m_cmbVisionSegment.MoveWindow(innerX, y, innerW, dropH);
    y += cmbH + smallGap;

    const int otsuW = ScaleDpi(96);
    m_chkVisionOtsu.MoveWindow(innerX, y, otsuW, chkH);
    m_chkVisionInvert.MoveWindow(innerX + otsuW + ScaleDpi(4), y, innerW - otsuW - ScaleDpi(4), chkH);
    y += chkH + smallGap;

    m_lblVisionThresh.MoveWindow(innerX, y, innerW, lblH);
    y += lblH;
    m_sldVisionThresh.MoveWindow(innerX, y, innerW, sldH);
    y += sldH + secGap;

    // Stage 3
    m_lblVisionMorph.MoveWindow(innerX, y, innerW, lblH);
    y += lblH + ScaleDpi(2);
    m_cmbVisionMorph.MoveWindow(innerX, y, innerW, dropH);
    y += cmbH + smallGap;

    m_cmbVisionKernel.MoveWindow(innerX, y, halfW, dropH);
    m_cmbVisionIter.MoveWindow(innerX + halfW + halfGap, y, innerW - halfW - halfGap, dropH);
    y += cmbH + secGap;

    // Stage 4
    m_lblVisionFeature.MoveWindow(innerX, y, innerW, lblH);
    y += lblH + ScaleDpi(2);
    m_chkVisionCcl.MoveWindow(innerX, y, halfW, chkH);
    m_chkVisionOverlay.MoveWindow(innerX + halfW + halfGap, y, innerW - halfW - halfGap, chkH);
    y += chkH + smallGap;

    const int editH = ScaleDpi(22);
    const int editW = ScaleDpi(76);
    m_lblVisionMinArea.MoveWindow(innerX, y, innerW - editW - halfGap, editH);
    m_editVisionMinArea.MoveWindow(innerX + innerW - editW, y, editW, editH);
    y += editH + ScaleDpi(2);
    m_sldVisionMinArea.MoveWindow(innerX, y, innerW, sldH);
    y += sldH + secGap;

    // 뷰 전환
    m_lblVisionView.MoveWindow(innerX, y, innerW, lblH);
    y += lblH + ScaleDpi(2);
    m_cmbVisionView.MoveWindow(innerX, y, innerW, dropH);
    y += cmbH + secGap;

    // 하단 버튼 및 요약 영역 (남은 높이를 요약 박스에 유연하게 배분)
    const int bottomY = top + height - ScaleDpi(10);
    const int buttonsY = bottomY - btnH;
    const int summaryH = (std::max)(ScaleDpi(64), buttonsY - y - ScaleDpi(8));

    m_lblVisionSummary.MoveWindow(innerX, y, innerW, summaryH);
    m_btnVisionApply.MoveWindow(innerX, buttonsY, halfW, btnH);
    m_btnVisionClose.MoveWindow(innerX + halfW + halfGap, buttonsY, innerW - halfW - halfGap, btnH);
}

void CMyPaintDlg::SetVisionPanelVisible(bool visible)
{
    m_visionPanelVisible = visible;
    const int cmd = visible ? SW_SHOW : SW_HIDE;

    CWnd* const controls[] = {
        &m_grpVisionFrame,
        &m_lblVisionDenoise,
        &m_cmbVisionDenoise,
        &m_lblVisionSegment,
        &m_cmbVisionSegment,
        &m_chkVisionOtsu,
        &m_chkVisionInvert,
        &m_lblVisionThresh,
        &m_sldVisionThresh,
        &m_lblVisionMorph,
        &m_cmbVisionMorph,
        &m_cmbVisionKernel,
        &m_cmbVisionIter,
        &m_lblVisionFeature,
        &m_chkVisionCcl,
        &m_chkVisionOverlay,
        &m_lblVisionMinArea,
        &m_editVisionMinArea,
        &m_sldVisionMinArea,
        &m_lblVisionView,
        &m_cmbVisionView,
        &m_lblVisionSummary,
        &m_btnVisionApply,
        &m_btnVisionClose
    };

    for (CWnd* ctrl : controls)
    {
        if (ctrl != nullptr && ::IsWindow(ctrl->GetSafeHwnd()))
        {
            ctrl->ShowWindow(cmd);
        }
    }
}

void CMyPaintDlg::SyncVisionConfigFromControls()
{
    const int denoiseSel = m_cmbVisionDenoise.GetCurSel();
    if (denoiseSel == 1)
    {
        m_visionConfig.denoiseMode = Processing::DenoiseMode::Gaussian3x3;
    }
    else if (denoiseSel == 2)
    {
        m_visionConfig.denoiseMode = Processing::DenoiseMode::Median3x3;
    }
    else
    {
        m_visionConfig.denoiseMode = Processing::DenoiseMode::None;
    }

    m_visionConfig.segmentMode = (m_cmbVisionSegment.GetCurSel() == 1)
        ? Processing::SegmentMode::SobelEdge
        : Processing::SegmentMode::Binarize;

    m_visionConfig.useOtsu = (m_chkVisionOtsu.GetCheck() == BST_CHECKED);
    m_visionConfig.invertForeground = (m_chkVisionInvert.GetCheck() == BST_CHECKED);
    m_visionConfig.threshold = m_sldVisionThresh.GetPos();

    const int morphSel = m_cmbVisionMorph.GetCurSel();
    switch (morphSel)
    {
    case 1:  m_visionConfig.morphOp = Processing::MorphOp::Erode; break;
    case 2:  m_visionConfig.morphOp = Processing::MorphOp::Dilate; break;
    case 3:  m_visionConfig.morphOp = Processing::MorphOp::Open; break;
    case 4:  m_visionConfig.morphOp = Processing::MorphOp::Close; break;
    default: m_visionConfig.morphOp = Processing::MorphOp::None; break;
    }

    m_visionConfig.morphKernelSize = (m_cmbVisionKernel.GetCurSel() == 1) ? 5 : 3;
    m_visionConfig.morphIterations = (std::max)(1, (std::min)(3, m_cmbVisionIter.GetCurSel() + 1));

    m_visionConfig.enableCcl = (m_chkVisionCcl.GetCheck() == BST_CHECKED);
    m_visionConfig.showOverlay = (m_chkVisionOverlay.GetCheck() == BST_CHECKED);

    int parsedArea = 0;
    if (TryReadMinAreaFromEdit(parsedArea))
    {
        m_visionConfig.minBlobArea = (std::max)(kMinAreaMin, (std::min)(kMinAreaMax, parsedArea));
    }

    const int viewSel = m_cmbVisionView.GetCurSel();
    switch (viewSel)
    {
    case 1:  m_visionConfig.viewMode = Processing::PipelineViewMode::Preprocess; break;
    case 2:  m_visionConfig.viewMode = Processing::PipelineViewMode::Segment; break;
    case 3:  m_visionConfig.viewMode = Processing::PipelineViewMode::Morphology; break;
    default: m_visionConfig.viewMode = Processing::PipelineViewMode::OriginalWithOverlay; break;
    }
}

void CMyPaintDlg::SyncVisionControlsEnabled()
{
    const bool isBinarize = (m_visionConfig.segmentMode == Processing::SegmentMode::Binarize);
    const bool hasMorph = (m_visionConfig.morphOp != Processing::MorphOp::None);

    m_chkVisionInvert.EnableWindow(isBinarize ? TRUE : FALSE);
    m_sldVisionThresh.EnableWindow(m_visionConfig.useOtsu ? FALSE : TRUE);
    m_cmbVisionKernel.EnableWindow(hasMorph ? TRUE : FALSE);
    m_cmbVisionIter.EnableWindow(hasMorph ? TRUE : FALSE);
    m_chkVisionOverlay.EnableWindow(m_visionConfig.enableCcl ? TRUE : FALSE);
    m_editVisionMinArea.EnableWindow(m_visionConfig.enableCcl ? TRUE : FALSE);
    m_sldVisionMinArea.EnableWindow(m_visionConfig.enableCcl ? TRUE : FALSE);
    m_btnVisionApply.EnableWindow(m_canvas.IsVisionPreviewActive() ? TRUE : FALSE);
}

void CMyPaintDlg::SetMinAreaEditText(int area)
{
    if (!::IsWindow(m_editVisionMinArea.GetSafeHwnd()))
    {
        return;
    }

    const int clamped = (std::max)(kMinAreaMin, (std::min)(kMinAreaMax, area));
    CString text;
    text.Format(L"%d", clamped);

    m_isSyncingVisionUi = true;
    m_editVisionMinArea.SetWindowText(text);
    m_isSyncingVisionUi = false;
}

bool CMyPaintDlg::TryReadMinAreaFromEdit(int& outArea) const
{
    if (!::IsWindow(m_editVisionMinArea.GetSafeHwnd()))
    {
        return false;
    }

    CString text;
    m_editVisionMinArea.GetWindowText(text);
    text.Trim();
    if (text.IsEmpty())
    {
        return false;
    }

    wchar_t* endPtr = nullptr;
    const long parsed = std::wcstol(text.GetString(), &endPtr, 10);
    if (endPtr == nullptr || *endPtr != L'\0')
    {
        return false;
    }

    if (parsed < kMinAreaMin)
    {
        outArea = kMinAreaMin;
    }
    else if (parsed > kMinAreaMax)
    {
        outArea = kMinAreaMax;
    }
    else
    {
        outArea = static_cast<int>(parsed);
    }
    return true;
}

void CMyPaintDlg::NormalizeMinAreaEditAndRefresh(bool runImmediately)
{
    const int prevArea = m_visionConfig.minBlobArea;
    int parsedArea = prevArea;
    if (TryReadMinAreaFromEdit(parsedArea))
    {
        m_visionConfig.minBlobArea = (std::max)(kMinAreaMin, (std::min)(kMinAreaMax, parsedArea));
    }

    SetMinAreaEditText(m_visionConfig.minBlobArea);
    m_sldVisionMinArea.SetPos((std::min)(m_visionConfig.minBlobArea, kMinAreaSliderMax));

    if (!m_visionPanelVisible)
    {
        return;
    }

    if (runImmediately)
    {
        RunVisionPreviewNow();
    }
    else if (m_visionConfig.minBlobArea != prevArea && m_canvas.IsVisionPreviewActive())
    {
        ScheduleVisionPreview();
    }
}

void CMyPaintDlg::ScheduleVisionPreview()
{
    if (!m_visionPanelVisible)
    {
        return;
    }
    SetTimer(CtrlId::kVisionDebounceTimer, kVisionDebounceMs, nullptr);
}

void CMyPaintDlg::RunVisionPreviewNow()
{
    KillTimer(CtrlId::kVisionDebounceTimer);
    SyncVisionConfigFromControls();
    SyncVisionControlsEnabled();
    m_canvas.UpdateVisionPreview(m_visionConfig);
}

void CMyPaintDlg::OnVisionResultUpdated(const Processing::PipelineResult& result)
{
    if (!::IsWindow(m_lblVisionSummary.GetSafeHwnd()))
    {
        return;
    }

    if (!result.success)
    {
        KillTimer(CtrlId::kVisionDebounceTimer);
        m_lblVisionSummary.SetWindowText(L"미리보기 해제됨\r\n옵션을 변경하면 다시 실행됩니다.");
        m_btnVisionApply.EnableWindow(FALSE);
        return;
    }

    if (m_visionConfig.useOtsu)
    {
        CString threshText;
        threshText.Format(L"임계값: %d (Otsu 자동)", result.appliedThreshold);
        m_lblVisionThresh.SetWindowText(threshText);
        if (m_sldVisionThresh.GetPos() != result.appliedThreshold)
        {
            m_sldVisionThresh.SetPos(result.appliedThreshold);
        }
    }
    else
    {
        CString threshText;
        threshText.Format(L"임계값: %d (수동)", result.appliedThreshold);
        m_lblVisionThresh.SetWindowText(threshText);
    }

    CString blobLine;
    if (!m_visionConfig.enableCcl)
    {
        blobLine = L"검출 객체: 비활성";
    }
    else if (result.blobLimitReached)
    {
        blobLine.Format(L"검출 객체: %zu개 (상한 도달!)", result.blobs.size());
    }
    else
    {
        blobLine.Format(L"검출 객체: %zu개", result.blobs.size());
    }

    CString topBlobLine;
    if (m_visionConfig.enableCcl && !result.blobs.empty())
    {
        const Processing::BlobFeature& largest = result.blobs[0];
        topBlobLine.Format(
            L"\r\n최대 객체: #1 (%d px, 중심 %.0f,%.0f)",
            largest.area,
            largest.centroidX,
            largest.centroidY);
    }

    CString summary;
    summary.Format(
        L"%s%s\r\n총 처리: %.2f ms\r\n전처리 %.2f | 분할 %.2f\r\n모폴 %.2f | CCL %.2f ms",
        blobLine.GetString(),
        topBlobLine.GetString(),
        result.timings.totalMs,
        result.timings.preprocessMs,
        result.timings.segmentMs,
        result.timings.morphologyMs,
        result.timings.cclMs);

    m_lblVisionSummary.SetWindowText(summary);
    m_btnVisionApply.EnableWindow(m_canvas.IsVisionPreviewActive() ? TRUE : FALSE);
}

void CMyPaintDlg::UpdateUiState()
{
    if (!m_uiReady)
    {
        return;
    }

    const PaintSettings& settings = m_canvas.GetSettings();

    CString widthText;
    widthText.Format(L"굵기: %d px", settings.strokeWidth);
    m_lblWidth.SetWindowText(widthText);

    if (m_sliderWidth.GetPos() != settings.strokeWidth)
    {
        m_sliderWidth.SetPos(settings.strokeWidth);
    }

    m_btnUndo.EnableWindow(m_canvas.CanUndo() ? TRUE : FALSE);
    m_btnRedo.EnableWindow(m_canvas.CanRedo() ? TRUE : FALSE);

    m_btnColorPreview.Invalidate(FALSE);
    for (auto& swatch : m_paletteButtons)
    {
        swatch.Invalidate(FALSE);
    }

    SyncVisionControlsEnabled();
    UpdateStatusText(m_lastCursorX, m_lastCursorY, m_lastCursorInside);
}

void CMyPaintDlg::UpdateStatusText(int cursorX, int cursorY, bool inside)
{
    m_lastCursorX = cursorX;
    m_lastCursorY = cursorY;
    m_lastCursorInside = inside;

    if (!::IsWindow(m_lblStatus.GetSafeHwnd()))
    {
        return;
    }

    const PaintSettings& settings = m_canvas.GetSettings();
    CString coordText = L"-";
    if (inside)
    {
        coordText.Format(L"%d, %d px", cursorX, cursorY);
    }

    CString status;
    status.Format(
        L"도구: %s   |   좌표: %s   |   캔버스: %d x %d px   |   Ctrl+Z/Y: 실행취소/다시실행   |   Shift: 정직선/정도형   |   ESC: 미리보기 취소",
        ToolDisplayName(settings.tool),
        coordText.GetString(),
        m_canvas.CanvasWidth(),
        m_canvas.CanvasHeight());

    m_lblStatus.SetWindowText(status);
}

int CMyPaintDlg::ScaleDpi(int px) const noexcept
{
    return ::MulDiv(px, m_dpi, 96);
}
