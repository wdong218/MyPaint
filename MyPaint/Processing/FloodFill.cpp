#include "pch.h"
#include "FloodFill.h"

#include <vector>

namespace Processing
{
    bool FloodFill(ImageView& view, int startX, int startY, std::uint32_t fillBgra)
    {
        if (!view.IsValid() || !view.InBounds(startX, startY))
        {
            return false;
        }

        constexpr std::uint32_t kRgbMask = 0x00FFFFFFu;
        const std::uint32_t targetRgb = view.PixelAt(startX, startY) & kRgbMask;
        const std::uint32_t normalizedFill = (fillBgra & kRgbMask) | 0xFF000000u;
        const std::uint32_t fillRgb = normalizedFill & kRgbMask;

        if (targetRgb == fillRgb)
        {
            return false;
        }

        struct Seed
        {
            int x;
            int y;
        };

        std::vector<Seed> stack;
        stack.reserve(1024);
        stack.push_back({ startX, startY });

        while (!stack.empty())
        {
            const Seed seed = stack.back();
            stack.pop_back();

            std::uint32_t* const row = view.PixelRow32(seed.y);
            if ((row[seed.x] & kRgbMask) != targetRgb)
            {
                continue;
            }

            int left = seed.x;
            while (left > 0 && (row[left - 1] & kRgbMask) == targetRgb)
            {
                --left;
            }

            int right = seed.x;
            while (right + 1 < view.width && (row[right + 1] & kRgbMask) == targetRgb)
            {
                ++right;
            }

            for (int x = left; x <= right; ++x)
            {
                row[x] = normalizedFill;
            }

            const int neighborRows[2] = { seed.y - 1, seed.y + 1 };
            for (int ny : neighborRows)
            {
                if (ny < 0 || ny >= view.height)
                {
                    continue;
                }

                const std::uint32_t* const neighborRow = view.PixelRow32(ny);
                bool inSpan = false;
                for (int x = left; x <= right; ++x)
                {
                    if ((neighborRow[x] & kRgbMask) == targetRgb)
                    {
                        if (!inSpan)
                        {
                            stack.push_back({ x, ny });
                            inSpan = true;
                        }
                    }
                    else
                    {
                        inSpan = false;
                    }
                }
            }
        }

        return true;
    }
}
