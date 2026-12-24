#pragma once

#include "ImageView.h"
#include <windows.h>

enum class ToolType
{
    Pen = 0,
    Eraser,
    Line,
    Rectangle,
    Ellipse,
    Fill
};

struct PaintSettings
{
    ToolType tool = ToolType::Pen;
    COLORREF color = RGB(0, 0, 0);
    COLORREF bgColor = RGB(255, 255, 255);
    int strokeWidth = 3;
};

inline std::uint32_t ColorRefToBgra(COLORREF color, std::uint8_t alpha = 255u) noexcept
{
    return MakeBgra(GetRValue(color), GetGValue(color), GetBValue(color), alpha);
}

inline COLORREF BgraToColorRef(std::uint32_t bgra) noexcept
{
    return RGB(GetBgraR(bgra), GetBgraG(bgra), GetBgraB(bgra));
}

namespace CtrlId
{
    constexpr UINT kToolPen = 2001;
    constexpr UINT kToolEraser = 2002;
    constexpr UINT kToolLine = 2003;
    constexpr UINT kToolRect = 2004;
    constexpr UINT kToolEllipse = 2005;
    constexpr UINT kToolFill = 2006;

    constexpr UINT kColorSelect = 2010;
    constexpr UINT kColorPreview = 2011;

    constexpr UINT kWidthLabel = 2020;
    constexpr UINT kWidthSlider = 2021;

    constexpr UINT kUndo = 2030;
    constexpr UINT kRedo = 2031;
    constexpr UINT kClear = 2032;
    constexpr UINT kOpen = 2033;
    constexpr UINT kSave = 2034;

    constexpr UINT kCanvas = 2040;
    constexpr UINT kStatusLabel = 2041;

    constexpr UINT kPaletteBase = 2100;
    constexpr int kPaletteCount = 12;
}
