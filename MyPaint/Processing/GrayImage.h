#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Processing
{
    struct GrayImage
    {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> pixels;

        bool IsValid() const noexcept
        {
            return width > 0 && height > 0 &&
                   pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        }

        void Resize(int w, int h, std::uint8_t fillValue = 0u)
        {
            if (w <= 0 || h <= 0)
            {
                width = 0;
                height = 0;
                pixels.clear();
                return;
            }

            width = w;
            height = h;
            pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), fillValue);
        }

        std::uint8_t* RowPtr(int y) noexcept
        {
            return pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        }

        const std::uint8_t* RowPtr(int y) const noexcept
        {
            return pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        }

        std::uint8_t& At(int x, int y) noexcept
        {
            return RowPtr(y)[x];
        }

        std::uint8_t At(int x, int y) const noexcept
        {
            return RowPtr(y)[x];
        }
    };
}
