#pragma once

#include "ChannelModel.h"
#include "MaterialChannel.h"
#include "MaterialType.h"

#include <array>
#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // A material: its type sets the channels from the parameters that apply to it, and channels can be overridden,
    // e.g. the diffusion by a texture. The type's channels (the raytracer combines them per hit, brdf::applyBRDF):
    //   Matte:      diffusion color, roughness 1
    //   Plastic:    diffusion color, reflectance 1, specular F0 `specular` (grey), roughness
    //   Metal:      reflectance 1, specular F0 color, roughness
    //   Dielectric: reflectance 1, specular F0 of the ior, roughness, transmittance `absorption` (lengths per channel)
    //   Subsurface: plastic's channels, subsurface `scattering` (mean free paths per channel, in scene units)
    //   Emissive:   emittance color, roughness 1
    // and zero elsewhere. The refraction indices go from vacuum into the ior (1: vacuum, opaque materials ignore it).
    struct MaterialModel
    {
        Color color{Color::grey(static_cast<Float>(0.8))};
        MaterialType type{MaterialType::Matte};
        Float specular{static_cast<Float>(0.04)};
        Float roughness{static_cast<Float>(0.2)};
        Float ior{One<Float>()};
        Float3 absorption{static_cast<Float>(10)};
        Float3 scattering{static_cast<Float>(0.1)};

        // Overrides of the type's channels, by MaterialChannel
        std::array<std::optional<ChannelModel>, MaterialChannelCount> channels{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const MaterialModel& other) const;

        // The channel's override, or the type's constant
        [[nodiscard]] ChannelModel effectiveChannel(MaterialChannel channel) const;

        // The type's constant for the channel
        [[nodiscard]] ChannelModel typeChannel(MaterialChannel channel) const;

        [[nodiscard]] std::optional<ChannelModel>& channelOverride(MaterialChannel channel) noexcept;
        [[nodiscard]] const std::optional<ChannelModel>& channelOverride(MaterialChannel channel) const noexcept;
    };
}
