#include "pch.h"
#include "VisionPipeline.h"

#include "BlobAnalyzer.h"
#include "Morphology.h"
#include "Threshold.h"
#include "VisionFilters.h"

#include <chrono>
#include <utility>

namespace Processing
{
    namespace
    {
        using SteadyClock = std::chrono::steady_clock;

        double ElapsedMilliseconds(SteadyClock::time_point start, SteadyClock::time_point end) noexcept
        {
            return std::chrono::duration<double, std::milli>(end - start).count();
        }

        int ClampInt(int value, int minVal, int maxVal) noexcept
        {
            if (value < minVal)
            {
                return minVal;
            }
            if (value > maxVal)
            {
                return maxVal;
            }
            return value;
        }
    }

    PipelineResult VisionPipeline::Run(const ImageView& src, const PipelineConfig& config)
    {
        PipelineResult result{};
        if (!src.IsValid())
        {
            return result;
        }

        const SteadyClock::time_point totalStart = SteadyClock::now();

        const int clampedThreshold = ClampInt(config.threshold, 0, 255);
        const int normalizedKernel = (config.morphKernelSize >= 5) ? 5 : 3;
        const int clampedIterations = ClampInt(config.morphIterations, 1, 3);
        const int clampedMinArea = ClampInt(config.minBlobArea, 1, 50000);
        const int safeMaxBlobs = (config.maxBlobCount < 1) ? 1 : config.maxBlobCount;

        // Stage 1: Preprocess (BT.601 Grayscale + optional 3x3 Denoise)
        const SteadyClock::time_point s1Start = SteadyClock::now();
        GrayImage gray;
        if (!ToGrayscale(src, gray))
        {
            return result;
        }

        GrayImage preprocessed;
        if (config.denoiseMode == DenoiseMode::Gaussian3x3)
        {
            if (!GaussianBlur3x3(gray, preprocessed))
            {
                return result;
            }
        }
        else if (config.denoiseMode == DenoiseMode::Median3x3)
        {
            if (!MedianBlur3x3(gray, preprocessed))
            {
                return result;
            }
        }
        else
        {
            preprocessed = std::move(gray);
        }
        const SteadyClock::time_point s1End = SteadyClock::now();
        result.timings.preprocessMs = ElapsedMilliseconds(s1Start, s1End);

        // Stage 2: Segment (Binarize or Sobel Edge + Threshold)
        const SteadyClock::time_point s2Start = SteadyClock::now();
        GrayImage segmented;
        if (config.segmentMode == SegmentMode::SobelEdge)
        {
            GrayImage edgeMag;
            if (!SobelEdge(preprocessed, edgeMag))
            {
                return result;
            }

            result.appliedThreshold = config.useOtsu
                ? ComputeOtsuThreshold(edgeMag)
                : clampedThreshold;

            // Sobel edges are bright (255) on dark (0) background; never invert.
            if (!ApplyThreshold(edgeMag, segmented, result.appliedThreshold, false))
            {
                return result;
            }
        }
        else
        {
            result.appliedThreshold = config.useOtsu
                ? ComputeOtsuThreshold(preprocessed)
                : clampedThreshold;

            if (!ApplyThreshold(preprocessed, segmented, result.appliedThreshold, config.invertForeground))
            {
                return result;
            }
        }
        const SteadyClock::time_point s2End = SteadyClock::now();
        result.timings.segmentMs = ElapsedMilliseconds(s2Start, s2End);

        if (config.viewMode == PipelineViewMode::Preprocess)
        {
            result.previewGray = std::move(preprocessed);
        }

        // Stage 3: Morphology (Erode / Dilate / Open / Close)
        GrayImage morphed;
        if (config.morphOp == MorphOp::None)
        {
            morphed = std::move(segmented);
            result.timings.morphologyMs = 0.0;
        }
        else
        {
            const SteadyClock::time_point s3Start = SteadyClock::now();
            if (!ApplyMorphology(segmented, morphed, config.morphOp, normalizedKernel, clampedIterations))
            {
                return result;
            }
            const SteadyClock::time_point s3End = SteadyClock::now();
            result.timings.morphologyMs = ElapsedMilliseconds(s3Start, s3End);

            if (config.viewMode == PipelineViewMode::Segment)
            {
                result.previewGray = std::move(segmented);
            }
        }

        // Stage 4: Feature Extraction (Non-recursive 2-Pass CCL)
        if (config.enableCcl)
        {
            const SteadyClock::time_point s4Start = SteadyClock::now();
            BlobAnalysisResult cclResult = ExtractBlobs(morphed, clampedMinArea, safeMaxBlobs);
            const SteadyClock::time_point s4End = SteadyClock::now();

            result.blobs = std::move(cclResult.blobs);
            result.blobLimitReached = cclResult.limitReached;
            result.timings.cclMs = ElapsedMilliseconds(s4Start, s4End);
        }
        else
        {
            result.timings.cclMs = 0.0;
        }

        if (config.viewMode == PipelineViewMode::Morphology ||
            (config.viewMode == PipelineViewMode::Segment && config.morphOp == MorphOp::None))
        {
            result.previewGray = std::move(morphed);
        }

        const SteadyClock::time_point totalEnd = SteadyClock::now();
        result.timings.totalMs = ElapsedMilliseconds(totalStart, totalEnd);
        result.success = true;
        return result;
    }

    bool VisionPipeline::RenderGrayToBgra(const GrayImage& gray, ImageView& dst)
    {
        return GrayToBgra(gray, dst);
    }
}
