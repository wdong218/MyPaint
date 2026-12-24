#include "pch.h"
#include "Threshold.h"

#include <array>
#include <cmath>
#include <cstddef>

namespace Processing
{
    int ComputeOtsuThreshold(const GrayImage& src)
    {
        if (!src.IsValid())
        {
            return 128;
        }

        std::array<std::uint64_t, 256> hist{};
        for (std::uint8_t v : src.pixels)
        {
            ++hist[v];
        }

        const std::uint64_t totalPixels = static_cast<std::uint64_t>(src.pixels.size());
        if (totalPixels == 0u)
        {
            return 128;
        }

        const double total = static_cast<double>(totalPixels);
        double sumTotal = 0.0;
        for (int i = 0; i < 256; ++i)
        {
            sumTotal += static_cast<double>(i) * static_cast<double>(hist[static_cast<std::size_t>(i)]);
        }

        std::uint64_t weightBg = 0u;
        double sumBg = 0.0;
        double bestVariance = -1.0;
        int firstBest = -1;
        int lastBest = -1;

        for (int t = 0; t < 256; ++t)
        {
            const std::uint64_t count = hist[static_cast<std::size_t>(t)];
            weightBg += count;
            if (weightBg == 0u)
            {
                continue;
            }

            const std::uint64_t weightFg = totalPixels - weightBg;
            if (weightFg == 0u)
            {
                break;
            }

            sumBg += static_cast<double>(t) * static_cast<double>(count);
            const double meanBg = sumBg / static_cast<double>(weightBg);
            const double meanFg = (sumTotal - sumBg) / static_cast<double>(weightFg);
            const double diff = meanBg - meanFg;
            const double probBg = static_cast<double>(weightBg) / total;
            const double probFg = static_cast<double>(weightFg) / total;
            const double betweenVar = probBg * probFg * diff * diff;

            if (betweenVar > bestVariance + 1e-9)
            {
                bestVariance = betweenVar;
                firstBest = t;
                lastBest = t;
            }
            else if (std::fabs(betweenVar - bestVariance) <= 1e-9)
            {
                lastBest = t;
            }
        }

        if (firstBest < 0)
        {
            return 128;
        }

        return (firstBest + lastBest) / 2;
    }

    bool ApplyThreshold(const GrayImage& src, GrayImage& dst, int threshold, bool invertForeground)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        int clamped = threshold;
        if (clamped < 0)
        {
            clamped = 0;
        }
        else if (clamped > 255)
        {
            clamped = 255;
        }
        const std::uint8_t threshByte = static_cast<std::uint8_t>(clamped);

        if (&src != &dst)
        {
            dst.Resize(src.width, src.height);
        }

        const std::size_t count = src.pixels.size();
        const std::uint8_t* const srcData = src.pixels.data();
        std::uint8_t* const dstData = dst.pixels.data();

        if (invertForeground)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                dstData[i] = (srcData[i] <= threshByte) ? 255u : 0u;
            }
        }
        else
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                dstData[i] = (srcData[i] > threshByte) ? 255u : 0u;
            }
        }

        return true;
    }
}
