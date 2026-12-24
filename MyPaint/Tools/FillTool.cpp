#include "pch.h"
#include "FillTool.h"
#include "../Processing/FloodFill.h"

bool FillTool::OnLButtonDown(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(shiftPressed);

    const ImageView peekView = buffer.GetConstImageView();
    if (!peekView.IsValid() || !peekView.InBounds(pt.x, pt.y))
    {
        return false;
    }

    const std::uint32_t fillBgra = ColorRefToBgra(settings.color, 255u);
    constexpr std::uint32_t kRgbMask = 0x00FFFFFFu;
    if ((peekView.PixelAt(pt.x, pt.y) & kRgbMask) == (fillBgra & kRgbMask))
    {
        return false;
    }

    history.PushSnapshot(buffer);

    ImageView view = buffer.GetImageView();
    return Processing::FloodFill(view, pt.x, pt.y, fillBgra);
}

bool FillTool::OnMouseMove(
    CanvasBuffer& buffer,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(pt);
    UNREFERENCED_PARAMETER(settings);
    UNREFERENCED_PARAMETER(shiftPressed);
    return false;
}

bool FillTool::OnLButtonUp(
    CanvasBuffer& buffer,
    HistoryManager& history,
    CPoint pt,
    const PaintSettings& settings,
    bool shiftPressed)
{
    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(history);
    UNREFERENCED_PARAMETER(pt);
    UNREFERENCED_PARAMETER(settings);
    UNREFERENCED_PARAMETER(shiftPressed);
    return false;
}
