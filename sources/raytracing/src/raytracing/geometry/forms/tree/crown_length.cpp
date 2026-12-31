#include "raytracing/geometry/forms/tree/crown_length.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // Where a flame is widest, from its top
        constexpr auto FlameWidest = static_cast<Float>(0.7);
        // The least length of the shapes that end in a point
        constexpr auto Shortest = static_cast<Float>(0.2);

        // From the shortest where the value is 0 to the whole length where it is 1
        [[nodiscard]] Float8 lengthened(const Float8& value) noexcept
        {
            return Float8(Shortest) + Float8(One<Float>() - Shortest) * value;
        }

        [[nodiscard]] Float8 flame(const Float8& fromTop) noexcept
        {
            return min(
                fromTop / Float8(FlameWidest), (One<Float8>() - fromTop) / Float8(One<Float>() - FlameWidest)
            );
        }
    }

    Float8 crownLength(const CrownShape shape, const Float8& fromTop) noexcept
    {
        switch (shape)
        {
        case CrownShape::Cone: return lengthened(fromTop);
        case CrownShape::Sphere: return lengthened(sin(Float8(Pi<Float>()) * fromTop));
        case CrownShape::Hemisphere: return lengthened(sin(Float8(Half<Float>() * Pi<Float>()) * fromTop));
        case CrownShape::Cylinder: return One<Float8>();
        case CrownShape::TaperedCylinder: return Half<Float8>() + Half<Float8>() * fromTop;
        case CrownShape::Flame: return max(flame(fromTop), Zero<Float8>());
        case CrownShape::InverseCone:
            return One<Float8>() - Float8(One<Float>() - Shortest) * fromTop;
        case CrownShape::BluntFlame: return Half<Float8>() + Half<Float8>() * flame(fromTop);
        }
        return One<Float8>();
    }
}
