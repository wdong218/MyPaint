#pragma once

#include "../Core/ImageView.h"
#include <cstdint>

namespace Processing
{
    bool FloodFill(ImageView& view, int startX, int startY, std::uint32_t fillBgra);
}
