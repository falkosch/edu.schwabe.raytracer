#include "scenemodel/clouds_compilation.h"
#include "../stdafx.h"

#include <cmath>

namespace scenemodel
{
    raytracer::sky::CloudLayerParameters
    compileClouds(const CloudsModel& clouds, const BackgroundModel& background) noexcept
    {
        // (a centimetre: below, the noises have no digits left)
        constexpr auto Least = static_cast<Float>(0.01);
        constexpr auto SecondsPerHour = static_cast<Float>(3600);
        raytracer::sky::CloudLayerParameters parameters;
        parameters.kind = clouds.kind;
        parameters.seed = static_cast<UInt_32>(clouds.seed);
        parameters.cover = clamp(clouds.cover, Zero<Float>(), One<Float>());
        parameters.height = max(clouds.height, Zero<Float>());
        parameters.thickness = max(clouds.thickness, Least);
        parameters.size = max(clouds.size, Least);
        parameters.distance = max(clouds.distance, Least);
        // (it blows to the other side than it comes from)
        const auto towards =
            (background.north + clouds.windDirection + static_cast<Float>(180)) * Pi<Float>() / static_cast<Float>(180);
        parameters.wind = Float2(std::sin(towards), -std::cos(towards));
        parameters.drift = clouds.windSpeed * background.time * SecondsPerHour;
        parameters.rain = max(clouds.rain, Zero<Float>());
        parameters.windSpeed = max(clouds.windSpeed, Zero<Float>());
        return parameters;
    }
}
