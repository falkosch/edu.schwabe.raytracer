#include "float_pixels.h"
#include "stdafx.h"

#include <cassert>
#include <concepts>

namespace raytracerui
{
    using namespace vectorization;

    const Float_32* floatPixels(
        const raytracer::HDRImage& image, const ASizeT first, const ASizeT count, std::vector<Float4_32>& buffer
    )
    {
        assert(first + count <= x(image.getResolution()) * y(image.getResolution()));
        const auto* const pixels = image.getData() + first;
        if constexpr (std::same_as<Float4, Float4_32>)
        {
            return reinterpret_cast<const Float_32*>(pixels);
        }
        else
        {
            buffer.resize(count);
            const auto pixelCount = static_cast<int>(count);
#pragma omp parallel for
            for (int index = 0; index < pixelCount; ++index)
            {
                buffer[static_cast<ASizeT>(index)] = convert<Float4_32>(pixels[index]);
            }
            return reinterpret_cast<const Float_32*>(buffer.data());
        }
    }
}
