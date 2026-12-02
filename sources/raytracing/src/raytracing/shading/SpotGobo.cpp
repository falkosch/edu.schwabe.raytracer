#include "raytracing/shading/SpotGobo.h"
#include "../../stdafx.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        bool hasColors(const HDRImage& image) noexcept
        {
            const auto resolution = image.getResolution();
            const auto count = x(resolution) * y(resolution);
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                const auto& texel = image[index];
                if (anyTrue3(texel != xxxx(texel)))
                {
                    return true;
                }
            }
            return false;
        }
    }

    SpotGobo::SpotGobo(std::unique_ptr<const HDRImage> imageIn) : image(std::move(imageIn)), colored(hasColors(*image))
    {
    }

    const HDRImage& SpotGobo::getImage() const noexcept
    {
        return *image;
    }

    bool SpotGobo::isColored() const noexcept
    {
        return colored;
    }
}
