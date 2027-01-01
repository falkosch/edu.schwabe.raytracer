#pragma once

#include "BeyondVisibleModel.h"
#include "ChannelModel.h"
#include "MaterialChannel.h"
#include "MaterialHeatModel.h"
#include "MaterialType.h"
#include "ScatteringMethod.h"

#include <raytracing/shading/heat/HeatProperties.h>
#include <raytracing/shading/spectral/Dispersion.h>
#include <raytracing/shading/spectral/glass.h>
#include <raytracing/shading/spectral/metal.h>

#include <array>
#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // A material: its type sets the channels from the parameters that apply to it, and channels can be overridden,
    // e.g. the diffusion by a texture. The type's channels (the raytracer combines them per hit, brdf::applyBRDF):
    //   Matte:      diffusion color, roughness 1
    //   Plastic:    diffusion color, reflectance 1, specular F0 `specular` (grey), roughness, metalness `metalness`
    //   Metal:      reflectance 1, specular F0 color (a measured `metal`'s F0 spectrum and its edge instead), roughness
    //   Dielectric: reflectance 1, specular F0 of the ior, roughness, transmittance `absorptionLengths()` (per
    //               channel); with a `cloudiness` above 0 (milk glass) also diffusion color times the cloudiness and
    //               subsurface `scatteringLengths()`
    //   Subsurface: plastic's channels, subsurface `scatteringLengths()` (mean free paths per channel, in scene units)
    //   Emissive:   emittance color, roughness 1; the compiler scales the emittance (an override's too) by
    //               `brightness`
    //   Translucent: diffusion color, roughness 1, translucency `translucency` (grey); with a `transmitted` colour
    //               the diffusion is the sum of both colours and the translucency the transmitted one's share of it,
    //               per wavelength (twoSidedColors); with a `sheen` above 0 also reflectance 1, specular F0 `sheen`
    //               (grey) and the roughness
    //   Dielectric with a `filmThickness` above 0: film 1, which the compiler (an override's too) scales by it
    // and zero elsewhere. The refraction indices go from vacuum into the ior (1: vacuum, opaque materials ignore it);
    // a dielectric's at the d line (587.6 nm), around which a named `glass` or an `abbeNumber` disperses it.
    // Where the material scatters (a subsurface channel), `subsurfaceMethod` and `anisotropy` tell how.
    struct MaterialModel
    {
        Color color{Color::grey(static_cast<Float>(0.8))};
        MaterialType type{MaterialType::Matte};
        Float specular{static_cast<Float>(0.04)};
        Float roughness{static_cast<Float>(0.2)};
        Float ior{One<Float>()};
        // Dielectric: the colour white light has after the distance inside (scene units, above 0); white is clear
        Color absorptionColor{};
        Float absorptionDistance{One<Float>()};
        // Where it scatters: how far the light travels inside between two scatterings (scene units, 0: none), times
        // the tint per channel: the light of its colour travels the farthest
        Float scatteringDistance{static_cast<Float>(0.1)};
        Color scatteringTint{};
        // Translucent: the share of the diffuse light that passes to the other side, 0 to 1
        Float translucency{Half<Float>()};
        // Translucent: what it lets through to its other side as a colour of its own, beside the colour, which is then
        // what it reflects: a leaf against the light is yellow-green, from above dark green. Their sum stays within 1
        // at every wavelength (the compiler warns of more). None: the translucency's grey share of the colour
        std::optional<Color> transmitted;
        // Translucent: the specular F0 of a gloss on both of its sides (a leaf's wax: 0.03 to 0.04, an index of 1.4 to
        // 1.5), of the roughness (leaves 0.3 to 0.5); 0: none
        Float sheen{Zero<Float>()};
        // How the scattering lengths spread the light, and a random walk's Henyey-Greenstein g (forwards above 0,
        // backwards below), within MaxAnisotropy: at 1 the light only goes on, at -1 only back
        ScatteringMethod subsurfaceMethod{ScatteringMethod::Profile};
        Float anisotropy{Zero<Float>()};
        // Dielectric: the share of the color's diffusion in what the surface lets pass, 0 (clear) to 1 (milk glass)
        Float cloudiness{Zero<Float>()};
        // Emissive: the factor of what it emits, 0 or more: of the colour's light (a lamp's, a narrow band's or a
        // measured emission's has luminance 1, as their colours) or of an overridden emittance channel
        Float brightness{One<Float>()};
        // Metal: a measured metal in place of the colour, its reflectance by the exact equations of its index at every
        // wavelength (metal_spectra.h: F0 and the edge of F82-tint)
        std::optional<raytracer::spectral::Metal> metal;
        // Dielectric: a named glass (its Sellmeier equation, its index at the d line in place of the ior), or without
        // one the Abbe number (n_d - 1) / (n_F - n_C) of a Cauchy dispersion around the ior: above the least that
        // keeps every visible index above 0 (Dispersion::leastAbbeNumber of the ior: 0.22 for an ior of 1.5; smaller
        // numbers disperse more: crown glass 64, flint 36), 0 for none
        std::optional<raytracer::spectral::Glass> glass;
        Float abbeNumber{Zero<Float>()};
        // Dielectric: a thin film on its surface, whose two sides' light interferes (oil on water; a soap bubble is a
        // sphere of an ior of 1 with a film of water): its thickness in nanometres (0: none), which the film channel's
        // values multiply (an image or noise: bands of colour), and its refraction index
        Float filmThickness{Zero<Float>()};
        Float filmIor{static_cast<Float>(1.33)};
        // Plastic: how much of the surface is a metal of its colour, 0 (plastic alone) to 1 (the colour as F0, nothing
        // diffuse): an image in the metalness channel tells bare metal from paint and rust
        Float metalness{Zero<Float>()};
        // What a sensor sees of its colour beyond the visible: of the diffusion (also an overridden one's), of a
        // metal's F0 (a measured metal has its own, which this replaces) or of the light that a dielectric leaves after
        // its absorption distance (a filter that is black to the eye lets the near infrared through). Emissive ones
        // ignore it
        BeyondVisibleModel beyondVisible{};
        // How a thermal camera sees it
        MaterialHeatModel heat{};
        // How high the bump channel's 1 lies above its 0 (scene units), whatever the type: the light then falls as if
        // the surface rose and fell by it, while its outline stays smooth. Below 0 hollows where there were hills; 0:
        // no bumps. The channel is a solid noise, unless it is overridden; waves have a height of their own (wavy)
        Float bumpHeight{Zero<Float>()};

        // The largest anisotropy either way
        static constexpr auto MaxAnisotropy = static_cast<Float>(1);

        // The least share of the light a channel of the absorption colour keeps over the absorption distance, and how
        // much it loses at least: black is nearly opaque, white practically clear
        static constexpr auto MinTransmission = static_cast<Float>(1e-6);

        // Overrides of the type's channels, by MaterialChannel
        std::array<std::optional<ChannelModel>, MaterialChannelCount> channels{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const MaterialModel& other) const;

        // The channel's override, or the type's
        [[nodiscard]] ChannelModel effectiveChannel(MaterialChannel channel) const;

        // The type's values for the channel: a constant, but for the bumps, which are a solid noise
        [[nodiscard]] ChannelModel typeChannel(MaterialChannel channel) const;

        // The measured metal whose edge the specular channel takes: a Metal's own, unless the channel is overridden
        [[nodiscard]] std::optional<raytracer::spectral::Metal> measuredMetal() const;

        // The refraction index at the d line: a named glass's, else the ior
        [[nodiscard]] Float effectiveIor() const noexcept;

        // How a dielectric's index varies with the wavelength (none for the other types and without a glass or an
        // Abbe number, and where the Abbe number lies at or below the least the ior allows:
        // Dispersion::leastAbbeNumber, which the explorer and the reader keep it above)
        [[nodiscard]] raytracer::spectral::Dispersion dispersion() const noexcept;

        // Whether a thin film covers it: a Dielectric with a film thickness above 0
        [[nodiscard]] bool filmed() const noexcept;

        // Whether it is a thin surface with a colour for either side: a Translucent one with a transmitted colour
        [[nodiscard]] bool twoSided() const noexcept;

        // Whether a gloss lies on it: a Translucent one with a sheen above 0
        [[nodiscard]] bool glossy() const noexcept;

        // Whether it has bumps: a bump height, and a bump channel that isn't one value everywhere; or waves
        [[nodiscard]] bool bumpy() const noexcept;

        // Whether its bumps are a wind's waves on water (the bump channel's kind): as high as the wind makes them,
        // whatever the bump height
        [[nodiscard]] bool wavy() const noexcept;

        // Whether waves are in any of its channels (ChannelModel::hasWaves)
        [[nodiscard]] bool hasWaves() const noexcept;

        // The absorption lengths per linear sRGB channel (the light falls to 1/e over them): the absorption distance
        // over -ln of the absorption colour's channel, kept within MinTransmission and 1 - MinTransmission
        [[nodiscard]] Float3 absorptionLengths() const noexcept;

        // Whether a part of it is a metal of its colour: a Plastic with a metalness above 0, or with the metalness
        // channel overridden
        [[nodiscard]] bool partlyMetal() const noexcept;

        // The channel whose colour goes on as beyondVisible beyond the visible: none for an emissive material, one that
        // doesn't tell anything there, and a dielectric whose absorption lengths are overridden
        [[nodiscard]] std::optional<MaterialChannel> beyondVisibleChannel() const noexcept;

        // What it is made of: the substance given, or its type's: a measured metal itself, another metal steel, glass
        // or water a dielectric, skin what scatters, paper a thin translucent one, plaster what is matte, else plastic
        [[nodiscard]] Substance substance() const noexcept;

        // How it emits, reflects and conducts heat: the emissivity given or its substance's (a metal reflects the rest
        // as a mirror or in a glossy lobe, glass and water at their surface, the others diffusely but for the specular
        // reflectance), whether heat passes it, by the index given, and through diamond by its own, and what its
        // substance keeps of it
        [[nodiscard]] raytracer::HeatProperties heatProperties() const noexcept;

        // Whether the absorption colour takes light away: a linear sRGB channel below 1
        [[nodiscard]] bool absorbs() const noexcept;

        // The mean free paths per linear sRGB channel: the scattering distance times the tint (none below 0)
        [[nodiscard]] Float3 scatteringLengths() const noexcept;

        // Whether the type scatters the light below its surface (its subsurface channel): Subsurface, and a cloudy
        // Dielectric
        [[nodiscard]] bool scatters() const noexcept;

        [[nodiscard]] std::optional<ChannelModel>& channelOverride(MaterialChannel channel) noexcept;
        [[nodiscard]] const std::optional<ChannelModel>& channelOverride(MaterialChannel channel) const noexcept;
    };
}
