#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"

#include <afxdlgs.h>
#include <algorithm>
#include <array>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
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
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_HSCROLL()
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

    const int initW = ScaleDpi(1080);
    const int initH = ScaleDpi(740);
    SetWindowPos(nullptr, 0, 0, initW, initH, SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();

    CRect clientRect;
    GetClientRect(&clientRect);
    LayoutControls(clientRect.Width(), clientRect.Height());

    m_uiReady = true;
    UpdateUiState();
    UpdateStatusText(-1, -1, false);

    return TRUE;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg != nullptr && pMsg->message == WM_KEYDOWN)
    {
        if (pMsg->wParam == VK_RETURN)
        {
            return TRUE;
        }

        if (pMsg->wParam == VK_ESCAPE)
        {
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
    EndDialog(IDCANCEL);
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
        lpMMI->ptMinTrackSize.x = ScaleDpi(860);
        lpMMI->ptMinTrackSize.y = ScaleDpi(520);
    }
}

void CMyPaintDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    if (pScrollBar != nullptr && pScrollBar->GetSafeHwnd() == m_sliderWidth.GetSafeHwnd())
    {
        const int pos = m_sliderWidth.GetPos();
        m_canvas.SetStrokeWidth(pos);
        UpdateUiState();
        return;
    }

    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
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
    m_canvas.Undo();
    UpdateUiState();
}

void CMyPaintDlg::OnRedo()
{
    m_canvas.Redo();
    UpdateUiState();
}

void CMyPaintDlg::OnClearCanvas()
{
    m_canvas.ClearCanvas();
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

    if (!m_canvas.OpenImage(dlg.GetPathName()))
    {
        MessageBox(L"이미지를 열 수 없습니다.", L"MyPaint", MB_OK | MB_ICONERROR);
        return;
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

    // 1행 우측: 편집 및 파일 버튼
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
    createActionButton(m_btnOpen, L"열기", CtrlId::kOpen, ScaleDpi(60));
    createActionButton(m_btnSave, L"저장", CtrlId::kSave, ScaleDpi(60));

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

    m_lblStatus.Create(
        L"",
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_LEFT,
        CRect(0, 0, 100, ScaleDpi(24)),
        this,
        CtrlId::kStatusLabel);
    m_lblStatus.SetFont(&m_uiFont);
}

void CMyPaintDlg::LayoutControls(int clientW, int clientH)
{
    const int margin = ScaleDpi(8);
    const int topAreaH = ScaleDpi(80);
    const int statusH = ScaleDpi(24);

    const int canvasTop = topAreaH;
    const int canvasBottom = (std::max)(canvasTop + ScaleDpi(80), clientH - statusH - margin);
    const int canvasRight = (std::max)(margin + ScaleDpi(100), clientW - margin);

    if (::IsWindow(m_canvas.GetSafeHwnd()))
    {
        m_canvas.MoveWindow(margin, canvasTop, canvasRight - margin, canvasBottom - canvasTop);
    }

    if (::IsWindow(m_lblStatus.GetSafeHwnd()))
    {
        m_lblStatus.MoveWindow(
            margin,
            canvasBottom + ScaleDpi(4),
            canvasRight - margin,
            statusH);
    }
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
