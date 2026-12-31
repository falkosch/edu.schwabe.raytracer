#pragma once

#include "EnvironmentLight.h"

#include "../LightInfo.h"
#include "../heat/Daylight.h"
#include "../sky/HosekWilkieSky.h"
#include "../sky/Heavens.h"
#include "../sky/SkyLight.h"

#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    namespace spectral
    {
        struct CumulativeSpectrum;
    }

    // Background of a clear sky with its sun (sky::HosekWilkieSky), spectral by itself: evaluated at the context's
    // wavelengths, not upsampled from RGB. It lights the scene as a light too (EnvironmentLight): its sampler picks
    // directions by the sky's luminance, the ground's below the horizon, without the sun, which is a directional light
    // of its own (sun(): its spectrum and angular radius, its disc shown in the background). The sun's azimuth turns
    // the sky's frame about the vertical, so a shader of the same sky with another azimuth or brightness shares the
    // model and the sampler. The brightness is an exposure of the model's absolute radiances: 1 shows a white surface
    // facing up white under WhiteIlluminance, so the light falls with the sun as it does outdoors. Below the horizon
    // the sun is off and the sky is that of the sun at the horizon, dimmed by e per degree: the model has no twilight,
    // and its sky would light the scene to the last as at sunset.
    // Several suns, and moons bright enough at night (sky::SkyLight), each light a sky of their own, and the skies add
    // up (Wilkie and Hosek 2013): the model's bands scaled by the light per the Sun's, one sampler for all of them.
    // Lights that would give less than a thousandth of the sky are left out.
    // Behind the air the heavens may stand (setHeavens: stars, moons, planets), dimmed and reddened towards the
    // horizon: by day the sky outshines the stars, and at night they are what lights the scene. The sampler doesn't
    // know them: its sky is dark then, but nowhere black above the horizon.
    class SkyShader final : public EnvironmentLight
    {
        // A light's sky: its model, a direction of the shader's frame in the model's, and the factor of its bands
        struct Source
        {
            std::shared_ptr<const sky::HosekWilkieSky> model;
            MFloat4x4 toItsFrame;
            sky::HosekWilkieSky::BandBlocks weights;
        };

        // The lights as given, whether each counts for the sky, and its model (the first one's for a light without a
        // sky of its own)
        std::vector<sky::SkyLight> skyLights;
        std::vector<bool> lightsSky;
        std::vector<std::shared_ptr<const sky::HosekWilkieSky>> models;
        // The skies that count; none for the Sun's alone, which is the first model's as it is
        std::vector<Source, AlignedAllocator<Source>> sources;
        // Whether a light above the horizon counts: the ground's light is then the sun's most of all
        bool sunlit;
        // The brightness of what no twilight dims: a light above the horizon
        Float exposed;
        sky::Heavens heavens;
        // whether the stars' glow counts beside the sky's light, for the rays that gather it
        bool starsLight;

        // The radiance per band towards a unit direction of the shader's frame, unbrightened
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks radianceTowards(const Float4& direction) const noexcept;

        // The light's as a directional light (sun)
        [[nodiscard]] LightInfo directionalLight(ASizeT index) const;

        // The light of the stars, moons and planets through the air in the direction (none below the horizon)
        [[nodiscard]] Float8 lightOfHeavens(const BackgroundQuery& query) const noexcept;

        // The luminance of the irradiance by the stars' glow on a surface facing the unit direction, and the linear
        // sRGB of its radiance averaged over all directions (of a sky with stars)
        [[nodiscard]] Float starIrradiance(const Float4& normal) const noexcept;
        [[nodiscard]] Float4 meanStarRGB() const noexcept;

        // sampled: whether shadow rays look for it (else it has no sampler)
        SkyShader(
            std::span<const sky::SkyLight> lights, Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness, const SkyShader* previous,
            bool sampled
        );

    public:
        // The illuminance (lux) that brightness 1 shows white on a white surface facing up: about a clear sky's at
        // noon with the sun overhead
        static constexpr double WhiteIlluminance = 100000.0;

        // elevation: the sun's above the horizon (radians, within [-pi / 2, pi / 2], below it negative); azimuth: the
        // sun's about the vertical (radians: 0 towards -z, the start camera's view, pi / 2 towards +x); turbidity: the
        // haze, within [1, 10]; groundAlbedo: the ground's linear sRGB reflectance, within [0, 1]; brightness: the
        // exposure (WhiteIlluminance)
        SkyShader(Float elevation, Float azimuth, Float turbidity, const Float4& groundAlbedo, Float brightness);
        // The same with the ground's albedo per band (groundAlbedo)
        SkyShader(
            Float elevation, Float azimuth, Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness
        );

        // The same under the lights, one at least, a sun first; previous: a shader whose models and sampler it takes
        // over where they are the same (nullptr: none)
        SkyShader(
            std::span<const sky::SkyLight> lights, Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness,
            const SkyShader* previous = nullptr
        );

        // The ground's albedo per band of the model (320 nm on, 40 nm apart): from its linear sRGB, a reflectance
        // spectrum (spectral::rgbToReflectance) at the bands' wavelengths; from a measured reflectance, its mean over
        // each band's tent, as wide as the bands lie apart (the tents that the model's linear interpolation between the
        // bands has), within [0, 1]
        [[nodiscard]] static std::array<double, sky::HosekWilkieBands> groundAlbedo(const Float4& rgb) noexcept;
        [[nodiscard]] static std::array<double, sky::HosekWilkieBands>
        groundAlbedo(const spectral::CumulativeSpectrum& reflectance) noexcept;

        // The shader's sky with the sun at another azimuth and another brightness, and at another elevation where that
        // gives the same model (shows: both below the horizon)
        SkyShader(const SkyShader& shader, Float elevation, Float azimuth, Float brightness);

        ~SkyShader() override;

        // What stands behind the air, its brightness beside a sky of brightness 1
        void setHeavens(sky::Heavens behindTheAir) noexcept;
        [[nodiscard]] const sky::Heavens& getHeavens() const noexcept;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The stars are spread over the ray's footprint, as an image is filtered over it
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;

        // A moon before the sun hides its disc
        [[nodiscard]] Float passesDiscs(const BackgroundQuery& query, Float distance) const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;

        // Whether it is the sky of that elevation, turbidity and ground (its model and sampler would be the same: below
        // the horizon the sky of the sun at the horizon)
        [[nodiscard]] bool shows(Float elevation, Float turbidity, const Float4& groundAlbedo) const noexcept;
        [[nodiscard]] bool shows(
            Float elevation, Float turbidity, const std::array<double, sky::HosekWilkieBands>& groundAlbedo
        ) const noexcept;

        // The sun as a directional light: its direction, angular radius and spectrum, brightened as the sky, its disc
        // shown in the background (LightInfo::showsDisc); dark and without a disc below the horizon
        [[nodiscard]] LightInfo sun() const;

        // All its lights as directional lights, in the order given; one that counts for nothing (a moon by day) dark
        [[nodiscard]] std::vector<LightInfo> directionalLights() const;

        // The luminance of the irradiance by the sky and the sun on a surface facing the unit direction, without
        // shadows (pi times what a white surface there reflects)
        [[nodiscard]] Float daylight(const Float4& normal) const noexcept;

        // The light of the sky under the sun and the sun's own at the context's wavelengths, without a shader's sampler
        // (SkyCourse): as much less of both as something hides of it
        [[nodiscard]] static std::pair<Daylight, DaylightSun> daylightAt(
            const sky::SkyLight& sun, Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness,
            const SpectralContext& context
        );

        // The first light's
        [[nodiscard]] const sky::HosekWilkieSky& getModel() const noexcept;

        // Its parts, for what stands before it (CloudedSkyShader), all brightened:
        // the radiance per band towards a unit direction of the world, the ground's below the horizon, without what
        // stands behind the air
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks clearSky(const Float4& direction) const noexcept;
        // what stands behind the air, as a ray finds it through the air
        [[nodiscard]] Float8 behindTheAir(const BackgroundQuery& query) const noexcept;
        // the lights as given, and the exposure of their light outside the air
        [[nodiscard]] std::span<const sky::SkyLight> getLights() const noexcept;
        [[nodiscard]] Float getExposure() const noexcept;
        // whether a light above the horizon lights the ground
        [[nodiscard]] bool isSunlit() const noexcept;
        // the irradiance per band by the sky on a surface facing up, and by a light on one facing it (none by one below
        // the horizon or one that doesn't count)
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks skyIrradiance() const noexcept;
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks sunlightFacing(ASizeT index) const noexcept;
        // the stars' part of daylight and of meanRGB, 0 without stars
        [[nodiscard]] Float starlight(const Float4& normal) const noexcept;
        [[nodiscard]] Float4 meanStarlight() const noexcept;

        // The linear sRGB of band values, no channel below 0
        [[nodiscard]] static Float4 displayRGB(const sky::HosekWilkieSky::BandBlocks& bands) noexcept;
    };
}
