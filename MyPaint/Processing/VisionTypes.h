#pragma once

#include "GrayImage.h"
#include <cstdint>
#include <vector>

namespace Processing
{
    enum class DenoiseMode
    {
        None = 0,
        Gaussian3x3,
        Median3x3
    };

    enum class SegmentMode
    {
        Binarize = 0,
        SobelEdge
    };

    enum class MorphOp
    {
        None = 0,
        Erode,
        Dilate,
        Open,
        Close
    };

    enum class PipelineViewMode
    {
        OriginalWithOverlay = 0,
        Preprocess,
        Segment,
        Morphology
    };

    struct PipelineConfig
    {
        DenoiseMode denoiseMode = DenoiseMode::None;

        SegmentMode segmentMode = SegmentMode::Binarize;
        bool useOtsu = true;
        int threshold = 128;
        bool invertForeground = true;

        MorphOp morphOp = MorphOp::None;
        int morphKernelSize = 3;
        int morphIterations = 1;

        bool enableCcl = true;
        int minBlobArea = 30;
        int maxBlobCount = 2000;

        PipelineViewMode viewMode = PipelineViewMode::OriginalWithOverlay;
        bool showOverlay = true;
    };

    struct BlobFeature
    {
        int id = 0;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        int area = 0;
        double centroidX = 0.0;
        double centroidY = 0.0;
    };

    struct StageTimings
    {
        double preprocessMs = 0.0;
        double segmentMs = 0.0;
        double morphologyMs = 0.0;
        double cclMs = 0.0;
        double totalMs = 0.0;
    };

    struct PipelineResult
    {
        bool success = false;
        int appliedThreshold = 0;
        bool blobLimitReached = false;
        GrayImage previewGray;
        std::vector<BlobFeature> blobs;
        StageTimings timings;
    };
}
