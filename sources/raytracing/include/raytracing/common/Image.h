#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    template <typename ImageElementType>
    class Image
    {
    public:
        virtual ~Image() = default;

        [[nodiscard]] virtual ImageElementType& operator[](ASizeT index) noexcept = 0;

        [[nodiscard]] virtual const ImageElementType& operator[](ASizeT index) const noexcept = 0;

        [[nodiscard]] virtual const Size2 getResolution() const noexcept = 0;
    };
}
