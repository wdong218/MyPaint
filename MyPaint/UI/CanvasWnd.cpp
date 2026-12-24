#include "pch.h"
#include "CanvasWnd.h"

#include "../Processing/VisionPipeline.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    constexpr int kDefaultCanvasWidth = 960;
    constexpr int kDefaultCanvasHeight = 600;
    constexpr COLORREF kWorkspaceBgColor = RGB(218, 222, 230);
    constexpr COLORREF kCanvasBorderColor = RGB(140, 148, 160);
    constexpr COLORREF kBlobBoxColor = RGB(0, 200, 70);
    constexpr COLORREF kBlobCentroidColor = RGB(235, 45, 45);
    constexpr COLORREF kBlobLabelBgColor = RGB(24, 32, 42);
    constexpr COLORREF kBlobLabelTextColor = RGB(255, 255, 255);
    constexpr std::size_t kMaxOverlayLabels = 50u;

    bool IsShiftDownFromMouseFlags(UINT nFlags) noexcept
    {
        return ((nFlags & MK_SHIFT) != 0) ||
               ((::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) ||
               ((::GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0) ||
               ((::GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0) ||
               ((::GetKeyState(VK_SHIFT) & 0x8000) != 0);
    }

    bool IsAnyShiftAsyncDown() noexcept
    {
        return ((::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) ||
               ((::GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0) ||
               ((::GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0);
    }
}

BEGIN_MESSAGE_MAP(CanvasWnd, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_KEYDOWN()
    ON_WM_KEYUP()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

CanvasWnd::CanvasWnd()
{
    m_activeTool = ResolveTool(m_settings.tool);
}

BOOL CanvasWnd::CreateCanvas(CWnd* parent, const CRect& rect, UINT controlId)
{
    if (parent == nullptr)
    {
        return FALSE;
    }

    const CString className = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
        ::LoadCursor(nullptr, IDC_CROSS),
        nullptr,
        nullptr);

    const DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_HSCROLL | WS_VSCROLL;
    if (!Create(className, L"", style, rect, parent, controlId))
    {
        return FALSE;
    }

    m_buffer.Create(kDefaultCanvasWidth, kDefaultCanvasHeight, m_settings.bgColor);
    m_history.Clear();
    m_visionPreviewActive = false;
    m_hasVisionPreviewImage = false;
    m_detectedBlobs.clear();
    m_scrollX = 0;
    m_scrollY = 0;
    UpdateScrollBars();
    NotifyStateChanged();
    return TRUE;
}

void CanvasWnd::SetTool(ToolType tool)
{
    CancelActiveToolDrag();
    m_settings.tool = tool;
    m_activeTool = ResolveTool(tool);
    NotifyStateChanged();
}

void CanvasWnd::SetColor(COLORREF color)
{
    m_settings.color = color;
    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        Invalidate(FALSE);
    }
    NotifyStateChanged();
}

void CanvasWnd::SetStrokeWidth(int width)
{
    m_settings.strokeWidth = (std::max)(1, (std::min)(50, width));
    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        Invalidate(FALSE);
    }
    NotifyStateChanged();
}

bool CanvasWnd::Undo()
{
    CancelCurrentOperation();
    if (!m_history.Undo(m_buffer))
    {
        return false;
    }

    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyStateChanged();
    return true;
}

bool CanvasWnd::Redo()
{
    CancelCurrentOperation();
    if (!m_history.Redo(m_buffer))
    {
        return false;
    }

    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyStateChanged();
    return true;
}

void CanvasWnd::ClearCanvas()
{
    CancelCurrentOperation();
    if (!m_buffer.IsValid())
    {
        return;
    }

    m_history.PushSnapshot(m_buffer);
    m_buffer.Clear(m_settings.bgColor);
    Invalidate(FALSE);
    NotifyStateChanged();
}

bool CanvasWnd::OpenImage(const CString& filePath)
{
    CancelCurrentOperation();
    if (!m_buffer.LoadFromFile(filePath))
    {
        return false;
    }

    m_history.Clear();
    m_scrollX = 0;
    m_scrollY = 0;
    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyStateChanged();
    return true;
}

bool CanvasWnd::SaveImage(const CString& filePath) const
{
    return m_buffer.SaveToFile(filePath);
}

void CanvasWnd::CancelCurrentOperation()
{
    CancelActiveToolDrag();
    if (m_visionPreviewActive)
    {
        ClearVisionPreview();
    }
}

void CanvasWnd::OnShiftKeyStateChanged(bool shiftPressed)
{
    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        if (m_activeTool->OnModifierChanged(shiftPressed))
        {
            Invalidate(FALSE);
        }
    }
}

bool CanvasWnd::UpdateVisionPreview(const Processing::PipelineConfig& config)
{
    CancelActiveToolDrag();
    if (!m_buffer.IsValid())
    {
        ClearVisionPreview();
        return false;
    }

    Processing::PipelineResult result =
        Processing::VisionPipeline::Run(m_buffer.GetConstImageView(), config);
    if (!result.success)
    {
        ClearVisionPreview();
        return false;
    }

    m_visionConfig = config;
    m_detectedBlobs = result.blobs;
    m_visionPreviewActive = true;

    if (config.viewMode == Processing::PipelineViewMode::OriginalWithOverlay)
    {
        m_hasVisionPreviewImage = false;
    }
    else
    {
        if (!m_visionPreviewBuffer.IsValid() ||
            m_visionPreviewBuffer.Width() != m_buffer.Width() ||
            m_visionPreviewBuffer.Height() != m_buffer.Height())
        {
            if (!m_visionPreviewBuffer.Create(m_buffer.Width(), m_buffer.Height(), RGB(0, 0, 0)))
            {
                ClearVisionPreview();
                return false;
            }
        }

        ImageView previewView = m_visionPreviewBuffer.GetImageView();
        if (!Processing::VisionPipeline::RenderGrayToBgra(result.previewGray, previewView))
        {
            ClearVisionPreview();
            return false;
        }
        m_hasVisionPreviewImage = true;
    }

    Invalidate(FALSE);
    NotifyVisionUpdated(result);
    NotifyStateChanged();
    return true;
}

void CanvasWnd::ClearVisionPreview()
{
    if (!m_visionPreviewActive && !m_hasVisionPreviewImage && m_detectedBlobs.empty())
    {
        return;
    }

    m_visionPreviewActive = false;
    m_hasVisionPreviewImage = false;
    m_detectedBlobs.clear();

    Invalidate(FALSE);
    NotifyVisionUpdated(Processing::PipelineResult{});
    NotifyStateChanged();
}

bool CanvasWnd::CommitVisionPreview(bool includeOverlay)
{
    if (!m_visionPreviewActive || !m_buffer.IsValid())
    {
        return false;
    }

    const bool drawOverlay =
        includeOverlay && ShouldRenderVisionOverlay() && !m_detectedBlobs.empty();

    if (!m_hasVisionPreviewImage && !drawOverlay)
    {
        ClearVisionPreview();
        return false;
    }

    m_history.PushSnapshot(m_buffer);

    if (m_hasVisionPreviewImage && m_visionPreviewBuffer.IsValid())
    {
        m_buffer = std::move(m_visionPreviewBuffer);
    }

    if (drawOverlay)
    {
        {
            CanvasBuffer::ScopedDC scopedDc(m_buffer);
            CDC* const dc = scopedDc.GetCDC();
            if (dc != nullptr)
            {
                RenderBlobOverlays(*dc, m_detectedBlobs);
            }
        }
        m_buffer.EnsureOpaqueAlpha();
    }

    m_visionPreviewActive = false;
    m_hasVisionPreviewImage = false;
    m_detectedBlobs.clear();

    Invalidate(FALSE);
    NotifyVisionUpdated(Processing::PipelineResult{});
    NotifyStateChanged();
    return true;
}

void CanvasWnd::SetStateChangedCallback(std::function<void()> callback)
{
    m_onStateChanged = std::move(callback);
}

void CanvasWnd::SetCursorMovedCallback(std::function<void(int, int, bool)> callback)
{
    m_onCursorMoved = std::move(callback);
}

void CanvasWnd::SetVisionUpdatedCallback(
    std::function<void(const Processing::PipelineResult&)> callback)
{
    m_onVisionUpdated = std::move(callback);
}

ITool* CanvasWnd::ResolveTool(ToolType tool) noexcept
{
    switch (tool)
    {
    case ToolType::Pen:
    case ToolType::Eraser:
        return &m_freehandTool;
    case ToolType::Line:
    case ToolType::Rectangle:
    case ToolType::Ellipse:
        return &m_shapeTool;
    case ToolType::Fill:
        return &m_fillTool;
    default:
        return &m_freehandTool;
    }
}

CPoint CanvasWnd::ScreenToCanvas(CPoint screenPt) const noexcept
{
    return CPoint(
        screenPt.x + m_scrollX - kCanvasMargin,
        screenPt.y + m_scrollY - kCanvasMargin);
}

void CanvasWnd::CancelActiveToolDrag()
{
    if (GetCapture() == this)
    {
        ReleaseCapture();
    }

    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        m_activeTool->Cancel();
        Invalidate(FALSE);
    }
}

bool CanvasWnd::ShouldRenderVisionOverlay() const noexcept
{
    if (!m_visionPreviewActive || !m_visionConfig.showOverlay)
    {
        return false;
    }

    return m_visionConfig.viewMode == Processing::PipelineViewMode::OriginalWithOverlay ||
           m_visionConfig.viewMode == Processing::PipelineViewMode::Morphology;
}

void CanvasWnd::RenderBlobOverlays(
    CDC& dc,
    const std::vector<Processing::BlobFeature>& blobs)
{
    if (blobs.empty())
    {
        return;
    }

    CPen boxPen(PS_SOLID, 2, kBlobBoxColor);
    CPen centroidPen(PS_SOLID, 1, kBlobCentroidColor);

    LOGFONT lf{};
    lf.lfHeight = -12;
    lf.lfWeight = FW_SEMIBOLD;
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, L"Consolas");
    CFont labelFont;
    labelFont.CreateFontIndirect(&lf);

    CPen* const oldPen = dc.SelectObject(&boxPen);
    CBrush* const oldBrush = static_cast<CBrush*>(dc.SelectStockObject(NULL_BRUSH));
    CFont* const oldFont = dc.SelectObject(&labelFont);
    const COLORREF oldTextColor = dc.SetTextColor(kBlobLabelTextColor);
    const COLORREF oldBkColor = dc.GetBkColor();
    const int oldBkMode = dc.SetBkMode(TRANSPARENT);

    for (std::size_t i = 0u; i < blobs.size(); ++i)
    {
        const Processing::BlobFeature& blob = blobs[i];

        // Bounding box
        dc.SelectObject(&boxPen);
        dc.Rectangle(blob.x, blob.y, blob.x + blob.width, blob.y + blob.height);

        // Centroid crosshair (+)
        dc.SelectObject(&centroidPen);
        const int cx = static_cast<int>(std::lround(blob.centroidX));
        const int cy = static_cast<int>(std::lround(blob.centroidY));
        constexpr int kCrossHalf = 4;
        dc.MoveTo(cx - kCrossHalf, cy);
        dc.LineTo(cx + kCrossHalf + 1, cy);
        dc.MoveTo(cx, cy - kCrossHalf);
        dc.LineTo(cx, cy + kCrossHalf + 1);

        // Compact ID label for top-N largest blobs
        if (i < kMaxOverlayLabels)
        {
            CString label;
            label.Format(L"#%d", blob.id);
            const CSize textSize = dc.GetTextExtent(label);

            const int padX = 3;
            const int padY = 1;
            const int labelW = textSize.cx + padX * 2;
            const int labelH = textSize.cy + padY * 2;
            const int labelX = blob.x;
            const int labelY = (blob.y >= labelH) ? (blob.y - labelH) : (blob.y + 1);

            CRect bgRect(labelX, labelY, labelX + labelW, labelY + labelH);
            dc.FillSolidRect(&bgRect, kBlobLabelBgColor);
            dc.TextOut(labelX + padX, labelY + padY, label);
        }
    }

    dc.SetBkMode(oldBkMode);
    dc.SetBkColor(oldBkColor);
    dc.SetTextColor(oldTextColor);
    dc.SelectObject(oldFont);
    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);
}

void CanvasWnd::UpdateScrollBars()
{
    if (!::IsWindow(m_hWnd))
    {
        return;
    }

    CRect clientRect;
    GetClientRect(&clientRect);

    const int totalW = m_buffer.Width() + kCanvasMargin * 2;
    const int totalH = m_buffer.Height() + kCanvasMargin * 2;
    const int viewW = (std::max)(1, clientRect.Width());
    const int viewH = (std::max)(1, clientRect.Height());

    const int maxScrollX = (std::max)(0, totalW - viewW);
    const int maxScrollY = (std::max)(0, totalH - viewH);
    m_scrollX = (std::max)(0, (std::min)(m_scrollX, maxScrollX));
    m_scrollY = (std::max)(0, (std::min)(m_scrollY, maxScrollY));

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;

    si.nMax = (std::max)(0, totalW - 1);
    si.nPage = static_cast<UINT>(viewW);
    si.nPos = m_scrollX;
    SetScrollInfo(SB_HORZ, &si, TRUE);

    si.nMax = (std::max)(0, totalH - 1);
    si.nPage = static_cast<UINT>(viewH);
    si.nPos = m_scrollY;
    SetScrollInfo(SB_VERT, &si, TRUE);
}

void CanvasWnd::NotifyStateChanged()
{
    if (m_onStateChanged)
    {
        m_onStateChanged();
    }
}

void CanvasWnd::NotifyCursorMoved(CPoint canvasPt)
{
    if (m_onCursorMoved)
    {
        const bool inside =
            canvasPt.x >= 0 && canvasPt.x < m_buffer.Width() &&
            canvasPt.y >= 0 && canvasPt.y < m_buffer.Height();
        m_onCursorMoved(canvasPt.x, canvasPt.y, inside);
    }
}

void CanvasWnd::NotifyVisionUpdated(const Processing::PipelineResult& result)
{
    if (m_onVisionUpdated)
    {
        m_onVisionUpdated(result);
    }
}

BOOL CanvasWnd::OnEraseBkgnd(CDC* pDC)
{
    UNREFERENCED_PARAMETER(pDC);
    return TRUE;
}

void CanvasWnd::OnPaint()
{
    CPaintDC dc(this);

    CRect clientRect;
    GetClientRect(&clientRect);
    const int clientW = clientRect.Width();
    const int clientH = clientRect.Height();
    if (clientW <= 0 || clientH <= 0)
    {
        return;
    }

    CDC memDC;
    if (!memDC.CreateCompatibleDC(&dc))
    {
        return;
    }

    CBitmap memBitmap;
    if (!memBitmap.CreateCompatibleBitmap(&dc, clientW, clientH))
    {
        return;
    }

    CBitmap* const oldBitmap = memDC.SelectObject(&memBitmap);
    memDC.FillSolidRect(&clientRect, kWorkspaceBgColor);

    if (m_buffer.IsValid())
    {
        const int originX = kCanvasMargin - m_scrollX;
        const int originY = kCanvasMargin - m_scrollY;
        const int canvasW = m_buffer.Width();
        const int canvasH = m_buffer.Height();

        CRect borderRect(originX - 1, originY - 1, originX + canvasW + 1, originY + canvasH + 1);
        memDC.Draw3dRect(&borderRect, kCanvasBorderColor, kCanvasBorderColor);

        if (m_visionPreviewActive && m_hasVisionPreviewImage && m_visionPreviewBuffer.IsValid())
        {
            m_visionPreviewBuffer.BitBltTo(memDC.GetSafeHdc(), originX, originY);
        }
        else
        {
            m_buffer.BitBltTo(memDC.GetSafeHdc(), originX, originY);
        }

        if (ShouldRenderVisionOverlay() && !m_detectedBlobs.empty())
        {
            const int savedState = memDC.SaveDC();
            memDC.IntersectClipRect(originX, originY, originX + canvasW, originY + canvasH);
            memDC.OffsetViewportOrg(originX, originY);
            RenderBlobOverlays(memDC, m_detectedBlobs);
            memDC.RestoreDC(savedState);
        }

        if (m_activeTool != nullptr && m_activeTool->IsActive())
        {
            const int savedState = memDC.SaveDC();
            memDC.IntersectClipRect(originX, originY, originX + canvasW, originY + canvasH);
            memDC.OffsetViewportOrg(originX, originY);
            m_activeTool->RenderPreview(memDC, m_settings);
            memDC.RestoreDC(savedState);
        }
    }

    dc.BitBlt(0, 0, clientW, clientH, &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBitmap);
}

void CanvasWnd::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    UNREFERENCED_PARAMETER(cx);
    UNREFERENCED_PARAMETER(cy);

    if (nType != SIZE_MINIMIZED)
    {
        UpdateScrollBars();
        Invalidate(FALSE);
    }
}

void CanvasWnd::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    UNREFERENCED_PARAMETER(pScrollBar);

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_ALL;
    GetScrollInfo(SB_HORZ, &si);

    const int maxPos = (std::max)(0, si.nMax - static_cast<int>(si.nPage) + 1);
    int newPos = m_scrollX;

    switch (nSBCode)
    {
    case SB_LINELEFT:      newPos -= 24; break;
    case SB_LINERIGHT:     newPos += 24; break;
    case SB_PAGELEFT:      newPos -= static_cast<int>(si.nPage); break;
    case SB_PAGERIGHT:     newPos += static_cast<int>(si.nPage); break;
    case SB_THUMBTRACK:    newPos = static_cast<int>(si.nTrackPos); break;
    case SB_THUMBPOSITION: newPos = static_cast<int>(nPos); break;
    case SB_LEFT:          newPos = 0; break;
    case SB_RIGHT:         newPos = maxPos; break;
    default: break;
    }

    newPos = (std::max)(0, (std::min)(newPos, maxPos));
    if (newPos != m_scrollX)
    {
        m_scrollX = newPos;
        SetScrollPos(SB_HORZ, m_scrollX, TRUE);
        Invalidate(FALSE);
    }
}

void CanvasWnd::OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    UNREFERENCED_PARAMETER(pScrollBar);

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_ALL;
    GetScrollInfo(SB_VERT, &si);

    const int maxPos = (std::max)(0, si.nMax - static_cast<int>(si.nPage) + 1);
    int newPos = m_scrollY;

    switch (nSBCode)
    {
    case SB_LINEUP:        newPos -= 24; break;
    case SB_LINEDOWN:      newPos += 24; break;
    case SB_PAGEUP:        newPos -= static_cast<int>(si.nPage); break;
    case SB_PAGEDOWN:      newPos += static_cast<int>(si.nPage); break;
    case SB_THUMBTRACK:    newPos = static_cast<int>(si.nTrackPos); break;
    case SB_THUMBPOSITION: newPos = static_cast<int>(nPos); break;
    case SB_TOP:           newPos = 0; break;
    case SB_BOTTOM:        newPos = maxPos; break;
    default: break;
    }

    newPos = (std::max)(0, (std::min)(newPos, maxPos));
    if (newPos != m_scrollY)
    {
        m_scrollY = newPos;
        SetScrollPos(SB_VERT, m_scrollY, TRUE);
        Invalidate(FALSE);
    }
}

void CanvasWnd::OnLButtonDown(UINT nFlags, CPoint point)
{
    SetFocus();

    const CPoint canvasPt = ScreenToCanvas(point);
    NotifyCursorMoved(canvasPt);

    const bool insideCanvas =
        m_buffer.IsValid() &&
        canvasPt.x >= 0 && canvasPt.x < m_buffer.Width() &&
        canvasPt.y >= 0 && canvasPt.y < m_buffer.Height();

    if (insideCanvas && m_visionPreviewActive)
    {
        ClearVisionPreview();
    }

    if (m_activeTool == nullptr)
    {
        return;
    }

    const bool shiftPressed = IsShiftDownFromMouseFlags(nFlags);
    if (m_activeTool->OnLButtonDown(m_buffer, m_history, canvasPt, m_settings, shiftPressed))
    {
        if (m_activeTool->IsActive())
        {
            SetCapture();
        }
        Invalidate(FALSE);
        NotifyStateChanged();
    }
}

void CanvasWnd::OnMouseMove(UINT nFlags, CPoint point)
{
    const CPoint canvasPt = ScreenToCanvas(point);
    NotifyCursorMoved(canvasPt);

    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        const bool shiftPressed = IsShiftDownFromMouseFlags(nFlags);
        if (m_activeTool->OnMouseMove(m_buffer, canvasPt, m_settings, shiftPressed))
        {
            Invalidate(FALSE);
        }
    }
}

void CanvasWnd::OnLButtonUp(UINT nFlags, CPoint point)
{
    const CPoint canvasPt = ScreenToCanvas(point);
    NotifyCursorMoved(canvasPt);

    bool committed = false;
    if (m_activeTool != nullptr && m_activeTool->IsActive())
    {
        const bool shiftPressed = IsShiftDownFromMouseFlags(nFlags);
        committed = m_activeTool->OnLButtonUp(m_buffer, m_history, canvasPt, m_settings, shiftPressed);
    }

    if (GetCapture() == this)
    {
        ReleaseCapture();
    }

    if (committed)
    {
        Invalidate(FALSE);
        NotifyStateChanged();
    }
}

void CanvasWnd::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
    if (nChar == VK_SHIFT || nChar == VK_LSHIFT || nChar == VK_RSHIFT)
    {
        OnShiftKeyStateChanged(true);
    }
    CWnd::OnKeyDown(nChar, nRepCnt, nFlags);
}

void CanvasWnd::OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags)
{
    if (nChar == VK_SHIFT || nChar == VK_LSHIFT || nChar == VK_RSHIFT)
    {
        OnShiftKeyStateChanged(IsAnyShiftAsyncDown());
    }
    CWnd::OnKeyUp(nChar, nRepCnt, nFlags);
}

void CanvasWnd::OnCaptureChanged(CWnd* pWnd)
{
    if (pWnd != this && m_activeTool != nullptr && m_activeTool->IsActive())
    {
        m_activeTool->Cancel();
        Invalidate(FALSE);
    }
    CWnd::OnCaptureChanged(pWnd);
}
