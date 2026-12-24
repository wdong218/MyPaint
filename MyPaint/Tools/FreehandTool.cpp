#include "pch.h"
#include "FreehandTool.h"

namespace
{
    COLORREF ResolveDrawColor(const PaintSettings& settings) noexcept
    {
        return (settings.tool == ToolType::Eraser) ? settings.bgColor : settings.color;
    }

    bool IsPointInsideBuffer(const CanvasBuffer& buffer, CPoint pt) noexcept
    {
        return pt.x >= 0 && pt.x < buffer.Width() && pt.y >= 0 && pt.y < buffer.Height();
    }
}

bool FreehandTool::OnLButtonDown(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(shiftPressed);

    if (!buffer.IsValid() || !IsPointInsideBuffer(buffer, pt))
    {
        return false;
    }

    history.PushSnapshot(buffer);
    m_isDrawing = true;
    m_lastPt = pt;

    DrawStrokeSegment(buffer, pt, pt, ResolveDrawColor(settings), settings.strokeWidth);
    return true;
}

bool FreehandTool::OnMouseMove(
    CanvasBuffer& buffer,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(shiftPressed);

    if (!m_isDrawing || !buffer.IsValid())
    {
        return false;
    }

    DrawStrokeSegment(buffer, m_lastPt, pt, ResolveDrawColor(settings), settings.strokeWidth);
    m_lastPt = pt;
    return true;
}

bool FreehandTool::OnLButtonUp(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(history);
    UNREFERENCED_PARAMETER(shiftPressed);

    if (!m_isDrawing || !buffer.IsValid())
    {
        return false;
    }

    DrawStrokeSegment(buffer, m_lastPt, pt, ResolveDrawColor(settings), settings.strokeWidth);
    m_isDrawing = false;
    buffer.EnsureOpaqueAlpha();
    return true;
}

void FreehandTool::Cancel()
{
    m_isDrawing = false;
}

void FreehandTool::DrawStrokeSegment(
    CanvasBuffer& buffer,
    CPoint fromPt,
    CPoint toPt,
    COLORREF color,
    int width)
{
    const int safeWidth = (width < 1) ? 1 : width;

    CanvasBuffer::ScopedDC scopedDc(buffer);
    CDC* const dc = scopedDc.GetCDC();
    if (dc == nullptr)
    {
        return;
    }

    if (fromPt == toPt)
    {
        if (safeWidth <= 1)
        {
            dc->SetPixelV(toPt.x, toPt.y, color);
        }
        else
        {
            CBrush brush(color);
            CPen* const oldPen = static_cast<CPen*>(dc->SelectStockObject(NULL_PEN));
            CBrush* const oldBrush = dc->SelectObject(&brush);

            const int r = safeWidth / 2;
            dc->Ellipse(toPt.x - r, toPt.y - r, toPt.x - r + safeWidth + 1, toPt.y - r + safeWidth + 1);

            dc->SelectObject(oldBrush);
            dc->SelectObject(oldPen);
        }
        return;
    }

    LOGBRUSH logBrush{};
    logBrush.lbStyle = BS_SOLID;
    logBrush.lbColor = color;
    logBrush.lbHatch = 0;

    CPen pen;
    pen.CreatePen(
        PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
        safeWidth,
        &logBrush);

    CPen* const oldPen = dc->SelectObject(&pen);
    dc->MoveTo(fromPt);
    dc->LineTo(toPt);
    if (safeWidth <= 1)
    {
        dc->SetPixelV(toPt.x, toPt.y, color);
    }
    dc->SelectObject(oldPen);
}
