#include "raytracing/shading/brdf/BurleyProfile.h"
#include "../../../stdafx.h"

#include "raytracing/shading/spectral/spectrum.h"

namespace raytracer::brdf
{
    namespace
    {
        // the narrowest width per the widest
        constexpr auto MinWidthShare = static_cast<Float>(1.0 / 256.0);

        // Newton's steps to a radius of the mean profile: they at least halve the bracket
        constexpr int RadiusSteps = 12;
    }

    BurleyProfile::BurleyProfile(
        const spectral::SpectralVector& albedo, const spectral::SpectralVector& meanFreePaths
    ) noexcept
    {
        const auto given = max(meanFreePaths, Zero<spectral::SpectralVector>()) / scale(albedo);
        widths = max(given, spectral::SpectralVector(spectral::spectralMax(given) * MinWidthShare));
    }

    spectral::SpectralVector BurleyProfile::scale(const spectral::SpectralVector& albedo) noexcept
    {
        // 1.9 - A + 3.5 (A - 0.8)^2
        const auto A = clamp(albedo, Zero<spectral::SpectralVector>(), One<spectral::SpectralVector>());
        const auto offset = A - spectral::SpectralVector(static_cast<Float>(0.8));
        return multiplyAdd(
            spectral::SpectralVector(static_cast<Float>(3.5)), sqr(offset),
            spectral::SpectralVector(static_cast<Float>(1.9)) - A
        );
    }

    bool BurleyProfile::scatters() const noexcept
    {
        return spectral::spectralMax(widths) > Zero<Float>();
    }

    Float BurleyProfile::reach() const noexcept
    {
        return spectral::spectralMax(widths) * static_cast<Float>(Truncation);
    }

    spectral::SpectralVector BurleyProfile::evaluate(const Float r) const noexcept
    {
        // the profile has a pole at 0, which the area around it integrates
        const auto distance = spectral::SpectralVector(max(r, std::numeric_limits<Float>::min()));
        const auto wide = vectorization::exp(-distance / (widths * spectral::SpectralVector(static_cast<Float>(3))));
        const auto narrow = wide * wide * wide;
        const auto norm = spectral::SpectralVector(static_cast<Float>(8) * Pi<Float>() * TruncatedShare);
        const auto profile = (narrow + wide) / (norm * widths * distance);
        const auto within = distance < widths * spectral::SpectralVector(static_cast<Float>(Truncation));
        return select(within, profile, Zero<spectral::SpectralVector>());
    }

    Float BurleyProfile::density(const Float r) const noexcept
    {
        return horizontalSum(evaluate(r)) / static_cast<Float>(spectral::SpectralVector::SIZE);
    }

    Float8 BurleyProfile::sampleRadii(const Float8& xi) const noexcept
    {
        alignas(YMM_ALIGNMENT) Float laneWidths[spectral::SpectralVector::SIZE];
        store(widths, laneWidths);
        const auto count = Float8(static_cast<Float>(spectral::SpectralVector::SIZE));
        const auto share = Float8(TruncatedShare);
        const auto quarter = Float8(static_cast<Float>(0.25));
        const auto threeQuarters = Float8(static_cast<Float>(0.75));
        const auto third = Float8(static_cast<Float>(1.0 / 3.0));

        // from the radius of the mean width's profile, between 0 and the reach
        auto low = Zero<Float8>();
        auto high = Float8(reach());
        auto radii = min(sampleRadii(Float8(horizontalSum(widths)) / count, xi), high);
        for (auto step = 0; step < RadiusSteps; ++step)
        {
            // the mean cdf at the radii and its slope, the wavelengths one by one over the lanes of the radii
            auto cdf = Zero<Float8>();
            auto slope = Zero<Float8>();
            for (const auto laneWidth : laneWidths)
            {
                const auto width = Float8(laneWidth);
                const auto wide = vectorization::exp(-radii * third / width);
                const auto narrow = wide * wide * wide;
                const auto within = radii < width * Float8(static_cast<Float>(Truncation));
                cdf += select(
                    within, (One<Float8>() - quarter * narrow - threeQuarters * wide) / share, One<Float8>()
                );
                slope += select(within, (narrow + wide) * quarter / (width * share), Zero<Float8>());
            }
            const auto excess = cdf / count - xi;
            const auto above = excess > Zero<Float8>();
            high = select(above, radii, high);
            low = select(above, low, radii);
            const auto newton = radii - excess * count / slope;
            // a step that stays at an end of the bracket has arrived: no bisection away from it
            const auto bracketed = (slope > Zero<Float8>()) & (newton >= low) & (newton <= high);
            radii = select(bracketed, newton, (low + high) * Half<Float8>());
        }
        return radii;
    }

    Float8 BurleyProfile::sampleRadii(const Float8& widths, const Float8& xi) noexcept
    {
        // c - 1 / c with c = e^(asinh(y) / 3) is 2 sinh(asinh(y) / 3)
        const auto y = negativeMultiplyAdd(Two<Float8>() * Float8(TruncatedShare), xi, Two<Float8>());
        const auto third = Float8(static_cast<Float>(1.0 / 3.0));
        const auto c = vectorization::exp(vectorization::log(y + sqrt(multiplyAdd(y, y, One<Float8>()))) * third);
        const auto root = c - reciprocal(c);
        const auto three = Float8(static_cast<Float>(3));
        const auto radii = -three * widths * vectorization::log(root);
        return clamp(radii, Zero<Float8>(), widths * Float8(static_cast<Float>(Truncation)));
    }
}
