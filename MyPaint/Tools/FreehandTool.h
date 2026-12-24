#pragma once

#include "ITool.h"

class FreehandTool : public ITool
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

    void Cancel() override;
    bool IsActive() const noexcept override { return m_isDrawing; }

private:
    static void DrawStrokeSegment(
        CanvasBuffer& buffer,
        CPoint fromPt,
        CPoint toPt,
        COLORREF color,
        int width);

    bool m_isDrawing = false;
    CPoint m_lastPt{};
};
