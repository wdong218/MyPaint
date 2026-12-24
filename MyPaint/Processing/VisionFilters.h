#pragma once

#include "../Core/ImageView.h"
#include "GrayImage.h"

namespace Processing
{
    bool ToGrayscale(const ImageView& src, GrayImage& dst);
    bool GrayToBgra(const GrayImage& src, ImageView& dst);
    bool GaussianBlur3x3(const GrayImage& src, GrayImage& dst);
    bool MedianBlur3x3(const GrayImage& src, GrayImage& dst);
    bool SobelEdge(const GrayImage& src, GrayImage& dst);
}
