#pragma once

#include "../Core/ImageView.h"
#include "VisionTypes.h"

namespace Processing
{
    class VisionPipeline
    {
    public:
        static PipelineResult Run(const ImageView& src, const PipelineConfig& config);
        static bool RenderGrayToBgra(const GrayImage& gray, ImageView& dst);
    };
}
