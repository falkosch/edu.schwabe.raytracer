#pragma once

namespace raytracer
{
    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class Shader
    {
    public:
        virtual ~Shader() = default;

        [[nodiscard]] virtual OutputType
        sample(const ContainmentType& containment, const IntersectionType& intersection) const noexcept = 0;

        // Whether it samples an image, by the intersection's texture coordinates and footprint
        [[nodiscard]] virtual bool samplesImage() const noexcept
        {
            return false;
        }
    };
}
