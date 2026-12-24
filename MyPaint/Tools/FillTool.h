#pragma once

#include "ITool.h"

class FillTool : public ITool
{
public:
    bool OnLButtonDown(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings) override;

    bool OnMouseMove(
        CanvasBuffer& buffer,
        CPoint pt,
        const PaintSettings& settings) override;

    bool OnLButtonUp(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings) override;
};
