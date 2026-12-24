#pragma once

#include "ITool.h"

class ShapeTool : public ITool
{
public:
    bool OnLButtonDown(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) override;

    bool OnMouseMove(
        CanvasBuffer& buffer,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) override;

    bool OnLButtonUp(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) override;

    bool OnModifierChanged(bool shiftPressed) override;
    void RenderPreview(CDC& dc, const PaintSettings& settings) const override;
    void Cancel() override;
    bool IsActive() const noexcept override { return m_isDragging; }

private:
    static CPoint ApplyShiftConstraint(ToolType type, CPoint startPt, CPoint endPt) noexcept;
    static void DrawShape(
        CDC& dc,
        ToolType type,
        CPoint startPt,
        CPoint endPt,
        const PaintSettings& settings);

    bool m_isDragging = false;
    ToolType m_shapeType = ToolType::Line;
    CPoint m_startPt{};
    CPoint m_rawEndPt{};
    CPoint m_endPt{};
};
