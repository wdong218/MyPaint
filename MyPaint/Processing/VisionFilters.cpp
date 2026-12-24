#include "pch.h"
#include "VisionFilters.h"

#include <cstdlib>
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

        inline void Sort2(std::uint8_t& a, std::uint8_t& b) noexcept
        {
            if (a > b)
            {
                const std::uint8_t tmp = a;
                a = b;
                b = tmp;
            }
        }

        inline void Sort3(std::uint8_t& a, std::uint8_t& b, std::uint8_t& c) noexcept
        {
            Sort2(a, b);
            Sort2(b, c);
            Sort2(a, b);
        }

        inline std::uint8_t MedianOf9(std::uint8_t w[9]) noexcept
        {
            // Paeth's exact 9-element median network (19 compare-swaps)
            Sort3(w[0], w[1], w[2]);
            Sort3(w[3], w[4], w[5]);
            Sort3(w[6], w[7], w[8]);

            // Max of minimums -> w[6]
            Sort2(w[0], w[3]);
            Sort2(w[3], w[6]);

            // Min of maximums -> w[2]
            Sort2(w[2], w[5]);
            Sort2(w[2], w[8]);

            // Median of medians -> w[4]
            Sort3(w[1], w[4], w[7]);

            // Median of remaining 3 candidates
            Sort3(w[2], w[4], w[6]);
            return w[4];
        }
    }

    bool ToGrayscale(const ImageView& src, GrayImage& dst)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        dst.Resize(src.width, src.height);
        for (int y = 0; y < src.height; ++y)
        {
            const std::uint32_t* const srcRow = src.PixelRow32(y);
            std::uint8_t* const dstRow = dst.RowPtr(y);
            for (int x = 0; x < src.width; ++x)
            {
                const std::uint32_t px = srcRow[x];
                const std::uint32_t r = GetBgraR(px);
                const std::uint32_t g = GetBgraG(px);
                const std::uint32_t b = GetBgraB(px);
                dstRow[x] = static_cast<std::uint8_t>((77u * r + 150u * g + 29u * b) >> 8);
            }
        }

        return true;
    }

    bool GrayToBgra(const GrayImage& src, ImageView& dst)
    {
        if (!src.IsValid() || !dst.IsValid() ||
            src.width != dst.width || src.height != dst.height)
        {
            return false;
        }

        for (int y = 0; y < src.height; ++y)
        {
            const std::uint8_t* const srcRow = src.RowPtr(y);
            std::uint32_t* const dstRow = dst.PixelRow32(y);
            for (int x = 0; x < src.width; ++x)
            {
                const std::uint8_t v = srcRow[x];
                dstRow[x] = MakeBgra(v, v, v, 255u);
            }
        }

        return true;
    }

    bool GaussianBlur3x3(const GrayImage& src, GrayImage& dst)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        GrayImage temp;
        GrayImage& out = (&src == &dst) ? temp : dst;
        out.Resize(src.width, src.height);

        const int maxX = src.width - 1;
        const int maxY = src.height - 1;

        for (int y = 0; y < src.height; ++y)
        {
            const std::uint8_t* const r0 = src.RowPtr(ClampIndex(y - 1, maxY));
            const std::uint8_t* const r1 = src.RowPtr(y);
            const std::uint8_t* const r2 = src.RowPtr(ClampIndex(y + 1, maxY));
            std::uint8_t* const outRow = out.RowPtr(y);

            for (int x = 0; x < src.width; ++x)
            {
                const int xm = ClampIndex(x - 1, maxX);
                const int xp = ClampIndex(x + 1, maxX);

                const std::uint32_t sum =
                    static_cast<std::uint32_t>(r0[xm]) +
                    (static_cast<std::uint32_t>(r0[x]) << 1) +
                    static_cast<std::uint32_t>(r0[xp]) +
                    (static_cast<std::uint32_t>(r1[xm]) << 1) +
                    (static_cast<std::uint32_t>(r1[x]) << 2) +
                    (static_cast<std::uint32_t>(r1[xp]) << 1) +
                    static_cast<std::uint32_t>(r2[xm]) +
                    (static_cast<std::uint32_t>(r2[x]) << 1) +
                    static_cast<std::uint32_t>(r2[xp]);

                outRow[x] = static_cast<std::uint8_t>((sum + 8u) >> 4);
            }
        }

        if (&src == &dst)
        {
            dst = std::move(temp);
        }
        return true;
    }

    bool MedianBlur3x3(const GrayImage& src, GrayImage& dst)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        GrayImage temp;
        GrayImage& out = (&src == &dst) ? temp : dst;
        out.Resize(src.width, src.height);

        const int maxX = src.width - 1;
        const int maxY = src.height - 1;

        for (int y = 0; y < src.height; ++y)
        {
            const std::uint8_t* const r0 = src.RowPtr(ClampIndex(y - 1, maxY));
            const std::uint8_t* const r1 = src.RowPtr(y);
            const std::uint8_t* const r2 = src.RowPtr(ClampIndex(y + 1, maxY));
            std::uint8_t* const outRow = out.RowPtr(y);

            for (int x = 0; x < src.width; ++x)
            {
                const int xm = ClampIndex(x - 1, maxX);
                const int xp = ClampIndex(x + 1, maxX);

                std::uint8_t window[9] = {
                    r0[xm], r0[x], r0[xp],
                    r1[xm], r1[x], r1[xp],
                    r2[xm], r2[x], r2[xp]
                };
                outRow[x] = MedianOf9(window);
            }
        }

        if (&src == &dst)
        {
            dst = std::move(temp);
        }
        return true;
    }

    bool SobelEdge(const GrayImage& src, GrayImage& dst)
    {
        if (!src.IsValid())
        {
            dst.Resize(0, 0);
            return false;
        }

        GrayImage temp;
        GrayImage& out = (&src == &dst) ? temp : dst;
        out.Resize(src.width, src.height);

        const int maxX = src.width - 1;
        const int maxY = src.height - 1;

        for (int y = 0; y < src.height; ++y)
        {
            const std::uint8_t* const r0 = src.RowPtr(ClampIndex(y - 1, maxY));
            const std::uint8_t* const r1 = src.RowPtr(y);
            const std::uint8_t* const r2 = src.RowPtr(ClampIndex(y + 1, maxY));
            std::uint8_t* const outRow = out.RowPtr(y);

            for (int x = 0; x < src.width; ++x)
            {
                const int xm = ClampIndex(x - 1, maxX);
                const int xp = ClampIndex(x + 1, maxX);

                const int p00 = static_cast<int>(r0[xm]);
                const int p01 = static_cast<int>(r0[x]);
                const int p02 = static_cast<int>(r0[xp]);
                const int p10 = static_cast<int>(r1[xm]);
                const int p12 = static_cast<int>(r1[xp]);
                const int p20 = static_cast<int>(r2[xm]);
                const int p21 = static_cast<int>(r2[x]);
                const int p22 = static_cast<int>(r2[xp]);

                const int gx = (-p00 + p02) + 2 * (-p10 + p12) + (-p20 + p22);
                const int gy = (-p00 - 2 * p01 - p02) + (p20 + 2 * p21 + p22);

                const int mag = std::abs(gx) + std::abs(gy);
                outRow[x] = static_cast<std::uint8_t>(mag > 255 ? 255 : mag);
            }
        }

        if (&src == &dst)
        {
            dst = std::move(temp);
        }
        return true;
    }
}
