#include "shading/LambertLobe.h"

#include "shading/sample_lambert.h"

namespace shading
{
    LambertLobe::LambertLobe(const Float4& N) noexcept
        : N(N)
    {
    }

    Float8 LambertLobe::evaluate(const Float3x8& directions) const noexcept
    {
        return max(dot(directions, convert<Float3>(N)), Zero<Float8>()) * ReciprocalPi<Float8>();
    }

    Float8 LambertLobe::density(const Float3x8& directions) const noexcept
    {
        return evaluate(directions);
    }

    Float8 LambertLobe::value(const Float3x8& directions, const Float) const noexcept
    {
        return select(dot(directions, convert<Float3>(N)) > Zero<Float8>(), ReciprocalPi<Float8>(), Zero<Float8>());
    }

    Float LambertLobe::spreadNormalization(const Float) const noexcept
    {
        return One<Float>();
    }

    Float8 LambertLobe::fresnelCosines(const Float3x8& directions) const noexcept
    {
        return dot(directions, convert<Float3>(N));
    }

    LobeSamples LambertLobe::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        const auto directions = sampleLambert(N, xiX, xiY);
        const auto cosines = dot(directions, convert<Float3>(N));
        // the value times the cosine per the density: 1
        return {directions, One<Float8>(), max(cosines, Zero<Float8>()) * ReciprocalPi<Float8>(), cosines};
    }
}
