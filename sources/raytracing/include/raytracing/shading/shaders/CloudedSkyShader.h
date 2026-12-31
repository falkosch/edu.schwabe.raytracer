#pragma once

#include "EnvironmentLight.h"
#include "SkyShader.h"

#include "../LightInfo.h"
#include "../LightShade.h"
#include "../sky/clouds/CloudLayer.h"
#include "../sky/clouds/CloudMap.h"
#include "../sky/AirVeil.h"
#include "../sky/clouds/Clouds.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A clear sky (SkyShader) with clouds before it (sky::Clouds), as the background and as a light. The rays that
    // show the sky march through the clouds; those that gather its light, and its sampler, read a map of it
    // (sky::CloudMap), so that they all see the same light. The clouds dim what stands behind them, stars, moons and
    // the suns' discs, and shade the suns' and moons' light in the scene (LightInfo::shade); the ground below the
    // horizon is as bright as what is left lights it
    class CloudedSkyShader final : public EnvironmentLight
    {
        using BandBlocks = sky::HosekWilkieSky::BandBlocks;

        // What takes long to build, shared by shaders of the same clouds in the same light
        struct Built
        {
            std::shared_ptr<const sky::Clouds> clouds;
            sky::CloudMap map;
            // what the clouds send up on average, with what the ground does between them
            BandBlocks fromAbove;
            // of each of the sky's lights; none for one that lights nothing
            std::vector<std::shared_ptr<const LightShade>> shades;
            Float unitsPerMeter;
        };

        std::unique_ptr<const SkyShader> clearSky;
        std::shared_ptr<const Built> built;
        // The ground's radiance
        BandBlocks ground;

        // The share of a light that the clouds let through on average
        [[nodiscard]] Float passedOf(ASizeT light) const noexcept;

        // Light per band at a context's wavelengths, of which the clouds have the share (to a sensor more like the
        // sun's)
        [[nodiscard]] static Float8
        spectrumOf(const BandBlocks& bands, Float ofClouds, const SpectralContext& context) noexcept;

    public:
        // layers: one at least; unitsPerMeter: how large the scene is, for the clouds' shadows in it; previous: a
        // shader whose map and shades it takes over where they are the same (nullptr: none)
        CloudedSkyShader(
            std::unique_ptr<const SkyShader> clearSky, std::vector<std::shared_ptr<const sky::CloudLayer>> layers,
            Float unitsPerMeter, const CloudedSkyShader* previous = nullptr
        );

        ~CloudedSkyShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        [[nodiscard]] bool samplesImage() const noexcept override;

        // Clouds have shapes to see behind glass
        [[nodiscard]] bool showsPoints() const noexcept override;

        // What the clouds and the air do to the light of a surface at the end of the way (SkyShader::veil)
        [[nodiscard]] AirVeil
        veil(const sky::AirPath& path, const SpectralContext& context, Float spread) const noexcept;

        [[nodiscard]] Float passesDiscs(const BackgroundQuery& query, Float distance) const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;

        // The sky behind the clouds
        [[nodiscard]] const SkyShader& getClearSky() const noexcept;
        [[nodiscard]] const sky::Clouds& getClouds() const noexcept;

        // The same, for one that keeps them, and the shades of its lights (directionalLights), null for one that lights
        // nothing
        [[nodiscard]] std::shared_ptr<const sky::Clouds> shareClouds() const noexcept;
        [[nodiscard]] const std::vector<std::shared_ptr<const LightShade>>& getShades() const noexcept;

        // The clear sky's lights in the clouds' shade (SkyShader::directionalLights)
        [[nodiscard]] std::vector<LightInfo> directionalLights() const;

        // The luminance of the irradiance on a surface facing the unit direction, the suns' light as much of it as the
        // clouds let through on average (SkyShader::daylight)
        [[nodiscard]] Float daylight(const Float4& normal) const noexcept;
    };
}
