#include "raytracing/geometry/forms/tree/LaneVectors.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    void LaneVectors::resize(const ASizeT count)
    {
        xs.resize(count);
        ys.resize(count);
        zs.resize(count);
    }

    Float3x8 LaneVectors::at(const ASizeT place) const noexcept
    {
        return Float3x8(Float8(xs.data() + place), Float8(ys.data() + place), Float8(zs.data() + place));
    }

    void LaneVectors::set(const ASizeT place, const Float3x8& vectors) noexcept
    {
        store(vectors.soaX, xs.data() + place);
        store(vectors.soaY, ys.data() + place);
        store(vectors.soaZ, zs.data() + place);
    }

    Float3x8 LaneVectors::gathered(const Int8& places) const noexcept
    {
        return Float3x8(gather(xs.data(), places), gather(ys.data(), places), gather(zs.data(), places));
    }

    Float4 LaneVectors::one(const ASizeT place) const noexcept
    {
        return Float4(xs[place], ys[place], zs[place], Zero<Float>());
    }

    void LaneVectors::setOne(const ASizeT place, const Float4& vector) noexcept
    {
        xs[place] = x(vector);
        ys[place] = y(vector);
        zs[place] = z(vector);
    }
}
