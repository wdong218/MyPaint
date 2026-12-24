#include "pch.h"
#include "ShapeTool.h"

#include <algorithm>
#include <cstdlib>

namespace
{
    bool IsPointInsideBuffer(const CanvasBuffer& buffer, CPoint pt) noexcept
    {
        return pt.x >= 0 && pt.x < buffer.Width() && pt.y >= 0 && pt.y < buffer.Height();
    }
}

bool ShapeTool::OnLButtonDown(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(history);
    UNREFERENCED_PARAMETER(shiftPressed);

    if (!buffer.IsValid() || !IsPointInsideBuffer(buffer, pt))
    {
        return false;
    }

    m_isDragging = true;
    m_shapeType = settings.tool;
    m_startPt = pt;
    m_rawEndPt = pt;
    m_endPt = pt;
    return true;
}

bool ShapeTool::OnMouseMove(
    CanvasBuffer& buffer,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(settings);

    if (!m_isDragging)
    {
        return false;
    }

    m_rawEndPt = pt;
    m_endPt = shiftPressed ? ApplyShiftConstraint(m_shapeType, m_startPt, m_rawEndPt) : m_rawEndPt;
    return true;
}

bool ShapeTool::OnLButtonUp(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    if (!m_isDragging || !buffer.IsValid())
    {
        return false;
    }

    m_rawEndPt = pt;
    m_endPt = shiftPressed ? ApplyShiftConstraint(m_shapeType, m_startPt, m_rawEndPt) : m_rawEndPt;
    m_isDragging = false;

    history.PushSnapshot(buffer);

    {
        CanvasBuffer::ScopedDC scopedDc(buffer);
        CDC* const dc = scopedDc.GetCDC();
        if (dc != nullptr)
        {
            DrawShape(*dc, m_shapeType, m_startPt, m_endPt, settings);
        }
    }

    buffer.EnsureOpaqueAlpha();
    return true;
}

bool ShapeTool::OnModifierChanged(bool shiftPressed)
{
    if (!m_isDragging)
    {
        return false;
    }

    const CPoint updatedEnd =
        shiftPressed ? ApplyShiftConstraint(m_shapeType, m_startPt, m_rawEndPt) : m_rawEndPt;
    if (updatedEnd == m_endPt)
    {
        return false;
    }

    m_endPt = updatedEnd;
    return true;
}

void ShapeTool::RenderPreview(CDC& dc, const PaintSettings& settings) const
{
    if (!m_isDragging)
    {
        return;
    }

    DrawShape(dc, m_shapeType, m_startPt, m_endPt, settings);
}

void ShapeTool::Cancel()
{
    m_isDragging = false;
}

CPoint ShapeTool::ApplyShiftConstraint(ToolType type, CPoint startPt, CPoint endPt) noexcept
{
    const int dx = endPt.x - startPt.x;
    const int dy = endPt.y - startPt.y;
    const int adx = std::abs(dx);
    const int ady = std::abs(dy);

    if (type == ToolType::Line)
    {
        // Exact 22.5-degree octant threshold: cot(22.5 deg) = sqrt(2) + 1 ~= 2.414
        if (adx * 1000 > ady * 2414)
        {
            return CPoint(endPt.x, startPt.y);
        }
        if (ady * 1000 > adx * 2414)
        {
            return CPoint(startPt.x, endPt.y);
        }

        const int side = (std::max)(adx, ady);
        return CPoint(
            startPt.x + (dx >= 0 ? side : -side),
            startPt.y + (dy >= 0 ? side : -side));
    }

    const int side = (std::max)(adx, ady);
    return CPoint(
        startPt.x + (dx >= 0 ? side : -side),
        startPt.y + (dy >= 0 ? side : -side));
}

void ShapeTool::DrawShape(
    CDC& dc,
    ToolType type,
    CPoint startPt,
    CPoint endPt,
    const PaintSettings& settings)
{
    const int safeWidth = (settings.strokeWidth < 1) ? 1 : settings.strokeWidth;

    LOGBRUSH logBrush{};
    logBrush.lbStyle = BS_SOLID;
    logBrush.lbColor = settings.color;
    logBrush.lbHatch = 0;

    CPen pen;
    pen.CreatePen(
        PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
        safeWidth,
        &logBrush);

    CPen* const oldPen = dc.SelectObject(&pen);
    CBrush* const oldBrush = static_cast<CBrush*>(dc.SelectStockObject(NULL_BRUSH));

    if (type == ToolType::Line)
    {
        dc.MoveTo(startPt);
        dc.LineTo(endPt);
        if (safeWidth <= 1)
        {
            dc.SetPixelV(endPt.x, endPt.y, settings.color);
        }
    }
    else
    {
        CRect rect(startPt, endPt);
        rect.NormalizeRect();
        if (type == ToolType::Rectangle)
        {
            dc.Rectangle(rect);
        }
        else if (type == ToolType::Ellipse)
        {
            dc.Ellipse(rect);
        }
    }

    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);
}
