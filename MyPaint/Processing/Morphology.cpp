#include "pch.h"
#include "Morphology.h"

#include <utility>

namespace Processing
{
    namespace
    {
        inline int ClampIndex(int value, int maxInclusive) noexcept
        {
            if (value < 0)
            {
                return 0;
            }
            if (value > maxInclusive)
            {
                return maxInclusive;
            }
            return value;
        }

        inline int NormalizeKernelRadius(int kernelSize) noexcept
        {
            return (kernelSize >= 5) ? 2 : 1;
        }

        inline int NormalizeIterations(int iterations) noexcept
        {
            if (iterations < 1)
            {
                return 1;
            }
            if (iterations > 3)
            {
                return 3;
            }
            return iterations;
        }

        void HorizontalMin(const GrayImage& src, GrayImage& dst, int radius)
        {
            const int maxX = src.width - 1;
            for (int y = 0; y < src.height; ++y)
            {
                const std::uint8_t* const srcRow = src.RowPtr(y);
                std::uint8_t* const dstRow = dst.RowPtr(y);
                for (int x = 0; x < src.width; ++x)
                {
                    std::uint8_t minVal = 255u;
                    for (int dx = -radius; dx <= radius; ++dx)
                    {
                        const std::uint8_t v = srcRow[ClampIndex(x + dx, maxX)];
                        if (v < minVal)
                        {
                            minVal = v;
                        }
                    }
                    dstRow[x] = minVal;
                }
            }
        }

        void VerticalMin(const GrayImage& src, GrayImage& dst, int radius)
        {
            const int maxY = src.height - 1;
            for (int y = 0; y < src.height; ++y)
            {
                std::uint8_t* const dstRow = dst.RowPtr(y);
                for (int x = 0; x < src.width; ++x)
                {
                    std::uint8_t minVal = 255u;
                    for (int dy = -radius; dy <= radius; ++dy)
                    {
                        const std::uint8_t v = src.RowPtr(ClampIndex(y + dy, maxY))[x];
                        if (v < minVal)
                        {
                            minVal = v;
                        }
                    }
                    dstRow[x] = minVal;
                }
            }
        }

        void HorizontalMax(const GrayImage& src, GrayImage& dst, int radius)
        {
            const int maxX = src.width - 1;
            for (int y = 0; y < src.height; ++y)
            {
                const std::uint8_t* const srcRow = src.RowPtr(y);
                std::uint8_t* const dstRow = dst.RowPtr(y);
                for (int x = 0; x < src.width; ++x)
                {
                    std::uint8_t maxVal = 0u;
                    for (int dx = -radius; dx <= radius; ++dx)
                    {
                        const std::uint8_t v = srcRow[ClampIndex(x + dx, maxX)];
                        if (v > maxVal)
                        {
                            maxVal = v;
                        }
                    }
                    dstRow[x] = maxVal;
                }
            }
        }

        void VerticalMax(const GrayImage& src, GrayImage& dst, int radius)
        {
            const int maxY = src.height - 1;
            for (int y = 0; y < src.height; ++y)
            {
                std::uint8_t* const dstRow = dst.RowPtr(y);
                for (int x = 0; x < src.width; ++x)
                {
                    std::uint8_t maxVal = 0u;
                    for (int dy = -radius; dy <= radius; ++dy)
                    {
                        const std::uint8_t v = src.RowPtr(ClampIndex(y + dy, maxY))[x];
                        if (v > maxVal)
                        {
                            maxVal = v;
                        }
                    }
                    dstRow[x] = maxVal;
                }
            }
        }

        bool RunSeparableMorph(
            const GrayImage& src,
            GrayImage& dst,
            bool isDilate,
            int kernelSize,
            int iterations)
        {
            if (!src.IsValid())
            {
                dst.Resize(0, 0);
                return false;
            }

            const int radius = NormalizeKernelRadius(kernelSize);
            const int iters = NormalizeIterations(iterations);

            GrayImage ping = src;
            GrayImage pong;
            pong.Resize(src.width, src.height);

            for (int i = 0; i < iters; ++i)
            {
                if (isDilate)
                {
                    HorizontalMax(ping, pong, radius);
                    VerticalMax(pong, ping, radius);
                }
                else
                {
                    HorizontalMin(ping, pong, radius);
                    VerticalMin(pong, ping, radius);
                }
            }

            dst = std::move(ping);
            return true;
        }
    }

    bool Erode(const GrayImage& src, GrayImage& dst, int kernelSize, int iterations)
    {
        return RunSeparableMorph(src, dst, false, kernelSize, iterations);
    }

    bool Dilate(const GrayImage& src, GrayImage& dst, int kernelSize, int iterations)
    {
        return RunSeparableMorph(src, dst, true, kernelSize, iterations);
    }

    bool Opening(const GrayImage& src, GrayImage& dst, int kernelSize, int iterations)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        const int radius = NormalizeKernelRadius(kernelSize);
        const int iters = NormalizeIterations(iterations);

        GrayImage ping = src;
        GrayImage pong;
        pong.Resize(src.width, src.height);

        for (int i = 0; i < iters; ++i)
        {
            HorizontalMin(ping, pong, radius);
            VerticalMin(pong, ping, radius);
        }
        for (int i = 0; i < iters; ++i)
        {
            HorizontalMax(ping, pong, radius);
            VerticalMax(pong, ping, radius);
        }

        dst = std::move(ping);
        return true;
    }

    bool Closing(const GrayImage& src, GrayImage& dst, int kernelSize, int iterations)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        const int radius = NormalizeKernelRadius(kernelSize);
        const int iters = NormalizeIterations(iterations);

        GrayImage ping = src;
        GrayImage pong;
        pong.Resize(src.width, src.height);

        for (int i = 0; i < iters; ++i)
        {
            HorizontalMax(ping, pong, radius);
            VerticalMax(pong, ping, radius);
        }
        for (int i = 0; i < iters; ++i)
        {
            HorizontalMin(ping, pong, radius);
            VerticalMin(pong, ping, radius);
        }

        dst = std::move(ping);
        return true;
    }

    bool ApplyMorphology(
        const GrayImage& src,
        GrayImage& dst,
        MorphOp op,
        int kernelSize,
        int iterations)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        switch (op)
        {
        case MorphOp::None:
            if (&src != &dst)
            {
                dst = src;
            }
            return true;
        case MorphOp::Erode:
            return Erode(src, dst, kernelSize, iterations);
        case MorphOp::Dilate:
            return Dilate(src, dst, kernelSize, iterations);
        case MorphOp::Open:
            return Opening(src, dst, kernelSize, iterations);
        case MorphOp::Close:
            return Closing(src, dst, kernelSize, iterations);
        default:
            if (&src != &dst)
            {
                dst = src;
            }
            return true;
        }
    }
}
