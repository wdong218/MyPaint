#pragma once

#include <cstddef>
#include <cstdint>

struct ImageView
{
    std::uint8_t* bits = nullptr;
    int width = 0;
    int height = 0;
    int pitch = 0;
    int bytesPerPixel = 4;

    bool IsValid() const noexcept
    {
        return bits != nullptr && width > 0 && height > 0 && bytesPerPixel == 4;
    }

    bool InBounds(int x, int y) const noexcept
    {
        return x >= 0 && x < width && y >= 0 && y < height;
    }

    std::uint8_t* RowPtr(int y) noexcept
    {
        return bits + static_cast<std::ptrdiff_t>(y) * static_cast<std::ptrdiff_t>(pitch);
    }

    const std::uint8_t* RowPtr(int y) const noexcept
    {
        return bits + static_cast<std::ptrdiff_t>(y) * static_cast<std::ptrdiff_t>(pitch);
    }

    std::uint32_t* PixelRow32(int y) noexcept
    {
        return reinterpret_cast<std::uint32_t*>(RowPtr(y));
    }

    const std::uint32_t* PixelRow32(int y) const noexcept
    {
        return reinterpret_cast<const std::uint32_t*>(RowPtr(y));
    }

    std::uint32_t& PixelAt(int x, int y) noexcept
    {
        return PixelRow32(y)[x];
    }

    std::uint32_t PixelAt(int x, int y) const noexcept
    {
        return PixelRow32(y)[x];
    }
};

constexpr std::uint32_t MakeBgra(
    std::uint8_t r,
    std::uint8_t g,
    std::uint8_t b,
    std::uint8_t a = 255u) noexcept
{
    return (static_cast<std::uint32_t>(a) << 24) |
           (static_cast<std::uint32_t>(r) << 16) |
           (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(b);
}

constexpr std::uint8_t GetBgraB(std::uint32_t bgra) noexcept
{
    return static_cast<std::uint8_t>(bgra & 0xFFu);
}

constexpr std::uint8_t GetBgraG(std::uint32_t bgra) noexcept
{
    return static_cast<std::uint8_t>((bgra >> 8) & 0xFFu);
}

constexpr std::uint8_t GetBgraR(std::uint32_t bgra) noexcept
{
    return static_cast<std::uint8_t>((bgra >> 16) & 0xFFu);
}

constexpr std::uint8_t GetBgraA(std::uint32_t bgra) noexcept
{
    return static_cast<std::uint8_t>((bgra >> 24) & 0xFFu);
}
