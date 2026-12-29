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

        // Whether it shows points of light smaller than a pixel (stars): behind glass, the denoiser takes them for
        // noise, unless they are in its guides
        [[nodiscard]] virtual bool showsPoints() const noexcept
        {
            return false;
        }
    };
}
