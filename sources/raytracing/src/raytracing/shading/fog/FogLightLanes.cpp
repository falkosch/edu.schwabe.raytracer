#include "raytracing/shading/fog/FogLightLanes.h"
#include "../../../stdafx.h"

#include <shading/henyey_greenstein.h>

#include <algorithm>
#include <limits>
#include <utility>

namespace raytracer
{
    namespace
    {
        [[nodiscard]] Float meanDensity(const FogWay::Segments& segments, const ASizeT segment) noexcept
        {
            return segments.depths[segment]
                / std::max(segments.tos[segment] - segments.froms[segment], std::numeric_limits<Float>::min());
        }
    }

    FogLightLanes::FogLightLanes(
        std::vector<FogLight> lightsIn, const Float scatteringIn, const Float evenShareIn,
        Spectra spectraIn
    )
        : lights(std::move(lightsIn)), blocks((lights.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE),
          spectra(std::move(spectraIn)), scattering(scatteringIn), evenShare(evenShareIn)
    {
        spectra.resize(lights.size());
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto& light = lights[index];
            auto& block = blocks[index / Float8::SIZE];
            const auto lane = index % Float8::SIZE;
            block.centers.soaX[lane] = x(light.center);
            block.centers.soaY[lane] = y(light.center);
            block.centers.soaZ[lane] = z(light.center);
            block.sizesSquared[lane] = light.sizeSquared;
            block.brightness[lane] = light.brightness;
            estimated += estimated == index && light.isEstimated();
            guessed += guessed == index && light.isGuessed();
            block.estimatedBrightness[lane] = index < estimated ? light.brightness : Zero<Float>();
        }
    }

    ASizeT FogLightLanes::size() const noexcept
    {
        return lights.size();
    }

    const FogLight& FogLightLanes::operator[](const ASizeT index) const noexcept
    {
        return lights[index];
    }

    FogLightLanes::Distances FogLightLanes::distancesOf(const Block& block, const Ray& ray) noexcept
    {
        const auto direction = Float3x8(convert<Float3>(ray.direction));
        const auto toCenters = block.centers - Float3x8(convert<Float3>(ray.origin));
        const auto nearest = dot(toCenters, direction);
        const auto across = toCenters - direction * nearest;
        return {
            vectorization::sqrt(
                max(dot(across, across) + block.sizesSquared, Float8(std::numeric_limits<Float>::min()))
            ),
            nearest
        };
    }

    Float8 FogLightLanes::passesTo(
        const Block& block, const Ray& ray, const Fog& fog, const Float8& distances
    ) noexcept
    {
        const auto points = multiplyAdd(
            Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin))
        );
        const auto toLights = block.centers - points;
        const auto lengths =
            vectorization::sqrt(max(dot(toLights, toLights), Float8(std::numeric_limits<Float>::min())));
        return fog.smoothTransmittances(points, toLights / lengths, lengths);
    }

    Float8 FogLightLanes::brings(const ASizeT first, const Ray& ray, const FogWay::Segments& segments) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        const auto [offsets, nearest] = distancesOf(block, ray);
        // the falloff's integral over each segment (the angle that it is seen under, per the offset) times its mean
        // density
        auto sum = Zero<Float8>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            const auto from = segments.froms[segment];
            const auto to = segments.tos[segment];
            // (the library's atan2 takes x first)
            const auto angles = vectorization::atan2(offsets, Float8(to) - nearest)
                - vectorization::atan2(offsets, Float8(from) - nearest);
            sum = multiplyAdd(max(angles, Zero<Float8>()), Float8(meanDensity(segments, segment)), sum);
        }
        return sum * block.brightness / offsets * Float8(scattering);
    }

    Float8 FogLightLanes::expects(
        const ASizeT first, const Ray& ray, const FogWay& way, const Float8& brought
    ) const noexcept
    {
        const auto nearest = distancesOf(blocks[first / Float8::SIZE], ray).along;
        return brought * Float8(evenShare)
            * way.smoothTransmittances(clamp(nearest, Float8(way.from()), Float8(way.to())));
    }

    Float8 FogLightLanes::guesses(
        const ASizeT first, const Ray& ray, const Fog& fog, const FogWay& way, const Float8& brought
    ) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        const auto nearest = clamp(distancesOf(block, ray).along, Float8(way.from()), Float8(way.to()));
        return brought * Float8(evenShare) * way.smoothTransmittances(nearest) * passesTo(block, ray, fog, nearest);
    }

    Float8 FogLightLanes::estimates(
        const ASizeT first, const Ray& ray, const Fog& fog, const FogWay& way, const FogWay::Segments& segments,
        const std::span<const Float> albedos
    ) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        const auto [offsets, nearest] = distancesOf(block, ray);
        // The points by the angle under which each light sees a segment, whose density cancels its falloff: one in the
        // middle of each segment, but the two of Gauss's quadrature in the deepest, which scatters the most. (Two in
        // each: as slow as a sample's shadow ray in the Fog Shapes scene, one in each: 40 % off for lamps in a cloud)
        constexpr auto Gauss = static_cast<Float>(0.21132487);
        auto deepest = Zero<ASizeT>();
        for (auto segment = One<ASizeT>(); segment < segments.count; ++segment)
        {
            deepest = segments.depths[segment] > segments.depths[deepest] ? segment : deepest;
        }
        auto sum = Zero<Float8>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            const auto from = Float8(segments.froms[segment]);
            const auto to = Float8(segments.tos[segment]);
            // (the library's atan2 takes x first)
            const auto start = vectorization::atan2(offsets, from - nearest);
            const auto angles = max(vectorization::atan2(offsets, to - nearest) - start, Zero<Float8>());
            const auto points = segment == deepest ? ASizeT{2} : One<ASizeT>();
            const auto step = angles / Float8(static_cast<Float>(points));
            for (auto point = Zero<ASizeT>(); point < points; ++point)
            {
                const auto place = points == One<ASizeT>() ? Half<Float>()
                    : point == Zero<ASizeT>() ? Gauss
                                              : One<Float>() - Gauss;
                Float8 sines, cosines;
                sincos(multiplyAdd(angles, Float8(place), start), sines, cosines);
                const auto distances = clamp(multiplyAdd(sines / cosines, offsets, nearest), from, to);
                auto scattered = Zero<Float8>();
                for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
                {
                    // (the light goes on towards the ray's origin)
                    scattered += way.smoothDensities(index, distances) * Float8(albedos[index])
                        * henyeyGreenstein(-sines, Float8(fog.volume(index).anisotropy));
                }
                sum += scattered * step * way.smoothTransmittances(distances) * passesTo(block, ray, fog, distances);
            }
        }
        return sum * block.estimatedBrightness / offsets;
    }

    ASizeT FogLightLanes::estimatedCount() const noexcept
    {
        return estimated;
    }

    ASizeT FogLightLanes::guessedCount() const noexcept
    {
        return guessed;
    }

    spectral::SpectralVector FogLightLanes::spectrumOf(const ASizeT first, const Float8& brought) const noexcept
    {
        auto sum = Zero<spectral::SpectralVector>();
        const auto count = std::min(lights.size() - first, Float8::SIZE);
        for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
        {
            sum = multiplyAdd(spectra[first + lane], spectral::SpectralVector(brought[lane]), sum);
        }
        return sum;
    }

    const spectral::SpectralVector& FogLightLanes::spectrumOf(const FogLight& light) const noexcept
    {
        return spectra[static_cast<ASizeT>(&light - lights.data())];
    }

    Float8 FogLightLanes::bringsAtMost(const ASizeT first, const Ray& ray, const Float density) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        return Float8(density * scattering) * block.brightness / distancesOf(block, ray).across;
    }

    Float FogLightLanes::densityOf(const FogWay::Segments& segments) noexcept
    {
        // (the angles over all segments add up to at most a half turn, so the densest one's density is what counts; a
        // little more for the rounding)
        constexpr auto Margin = static_cast<Float>(1.001);
        auto densest = Zero<Float>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            densest = std::max(densest, meanDensity(segments, segment));
        }
        return Margin * Pi<Float>() * densest;
    }
}
