#pragma once

#include "GrayImage.h"

namespace Processing
{
    int ComputeOtsuThreshold(const GrayImage& src);
    bool ApplyThreshold(const GrayImage& src, GrayImage& dst, int threshold, bool invertForeground);
}
