#pragma once

#include "../Core/CanvasBuffer.h"
#include "../Core/HistoryManager.h"
#include "../Core/PaintTypes.h"
#include <afxwin.h>

class ITool
{
public:
    virtual ~ITool() = default;

    virtual bool OnLButtonDown(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) = 0;

    virtual bool OnMouseMove(
        CanvasBuffer& buffer,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) = 0;

    virtual bool OnLButtonUp(
        CanvasBuffer& buffer,
        HistoryManager& history,
        CPoint pt,
        const PaintSettings& settings,
        bool shiftPressed = false) = 0;

    virtual bool OnModifierChanged(bool shiftPressed)
    {
        UNREFERENCED_PARAMETER(shiftPressed);
        return false;
    }

    virtual void RenderPreview(CDC& dc, const PaintSettings& settings) const
    {
        UNREFERENCED_PARAMETER(dc);
        UNREFERENCED_PARAMETER(settings);
    }

    virtual void Cancel() {}
    virtual bool IsActive() const noexcept { return false; }
};
