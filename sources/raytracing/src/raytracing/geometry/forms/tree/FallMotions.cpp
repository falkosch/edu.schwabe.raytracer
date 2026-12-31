#include "raytracing/geometry/forms/tree/FallMotions.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    FallMotions::FallMotions(const Float direction)
        : cosineOfWay(vectorization::cos(direction * Pi<Float>() / static_cast<Float>(180))),
          sineOfWay(vectorization::sin(direction * Pi<Float>() / static_cast<Float>(180)))
    {
        add(Zero<Float>(), Zero<Float2>(), Zero<Float2>());
    }

    Float4 FallMotions::inFall(const Float4& vector) const noexcept
    {
        return Float4(
            dot3(vector, Float4(cosineOfWay, Zero<Float>(), sineOfWay, Zero<Float>())), y(vector),
            dot3(vector, Float4(-sineOfWay, Zero<Float>(), cosineOfWay, Zero<Float>())), Zero<Float>()
        );
    }

    Int FallMotions::add(const Float angle, const Float2& pivot, const Float2& offset)
    {
        const auto radians = angle * Pi<Float>() / static_cast<Float>(180);
        const auto sine = vectorization::sin(radians);
        const auto cosine = vectorization::cos(radians);
        sines.push_back(sine);
        cosines.push_back(cosine);
        shiftsX.push_back(x(pivot) + x(offset) - (cosine * x(pivot) + sine * y(pivot)));
        shiftsY.push_back(y(pivot) + y(offset) - (cosine * y(pivot) - sine * x(pivot)));
        return static_cast<Int>(sines.size()) - One<Int>();
    }

    Float3x8 FallMotions::moved(const Int8& motions, const Float3x8& points) const noexcept
    {
        const auto turnedPoints = turned(motions, points);
        const auto shift = gather(shiftsX.data(), motions);
        return Float3x8(
            turnedPoints.soaX + shift * Float8(cosineOfWay), turnedPoints.soaY + gather(shiftsY.data(), motions),
            turnedPoints.soaZ + shift * Float8(sineOfWay)
        );
    }

    Float3x8 FallMotions::turned(const Int8& motions, const Float3x8& directions) const noexcept
    {
        const auto sine = gather(sines.data(), motions);
        const auto cosine = gather(cosines.data(), motions);
        const auto wayX = Float8(cosineOfWay);
        const auto wayZ = Float8(sineOfWay);
        const auto along = directions.soaX * wayX + directions.soaZ * wayZ;
        // what the turn adds along the way that they fell
        const auto change = (cosine - One<Float8>()) * along + sine * directions.soaY;
        return Float3x8(
            directions.soaX + change * wayX, cosine * directions.soaY - sine * along, directions.soaZ + change * wayZ
        );
    }
}
