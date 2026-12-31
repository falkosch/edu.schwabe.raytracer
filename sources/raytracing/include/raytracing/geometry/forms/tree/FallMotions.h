#pragma once

#include "TreeStems.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How the parts of a tree fell, all the same way: each motion turns what stood towards it, about an axis across it,
    // and moves what it turned. The first one, 0, leaves everything where it stood
    class FallMotions
    {
    public:
        // direction: the way they fell, in degrees from +x towards +z
        explicit FallMotions(Float direction);

        // A point or a direction by how far it lies that way (x), up (y) and across it (z)
        [[nodiscard]] Float4 inFall(const Float4& vector) const noexcept;

        // Its number. angle: in degrees, 90 lays down what stood; pivot: where the axis is that way and up; offset:
        // that way and up
        Int add(Float angle, const Float2& pivot, const Float2& offset);

        // 8 points and directions, each by the motion of its number
        Float3x8 moved(const Int8& motions, const Float3x8& points) const noexcept;
        Float3x8 turned(const Int8& motions, const Float3x8& directions) const noexcept;

    private:
        Float cosineOfWay{};
        Float sineOfWay{};
        TreeStems::Values sines;
        TreeStems::Values cosines;
        TreeStems::Values shiftsX;
        TreeStems::Values shiftsY;
    };
}
