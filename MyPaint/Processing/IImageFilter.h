#pragma once

#include "../Core/ImageView.h"

namespace Processing
{
    class IImageFilter
    {
    public:
        virtual ~IImageFilter() = default;
        virtual void Apply(const ImageView& src, ImageView& dst) const = 0;
    };
}
