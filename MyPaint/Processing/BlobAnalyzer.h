#pragma once

#include "GrayImage.h"
#include "VisionTypes.h"
#include <vector>

namespace Processing
{
    struct BlobAnalysisResult
    {
        std::vector<BlobFeature> blobs;
        bool limitReached = false;
    };

    BlobAnalysisResult ExtractBlobs(
        const GrayImage& binaryMask,
        int minBlobArea = 30,
        int maxBlobCount = 2000);
}
