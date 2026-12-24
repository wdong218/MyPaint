#pragma once

#include "GrayImage.h"
#include "VisionTypes.h"

namespace Processing
{
    bool Erode(const GrayImage& src, GrayImage& dst, int kernelSize = 3, int iterations = 1);
    bool Dilate(const GrayImage& src, GrayImage& dst, int kernelSize = 3, int iterations = 1);
    bool Opening(const GrayImage& src, GrayImage& dst, int kernelSize = 3, int iterations = 1);
    bool Closing(const GrayImage& src, GrayImage& dst, int kernelSize = 3, int iterations = 1);
    bool ApplyMorphology(
        const GrayImage& src,
        GrayImage& dst,
        MorphOp op,
        int kernelSize,
        int iterations);
}
