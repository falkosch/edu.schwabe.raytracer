#pragma once

#include "EnvironmentLight.h"

#include "../LightInfo.h"
#include "../heat/Daylight.h"
#include "../sky/AirPath.h"
#include "../sky/AirVeil.h"
#include "../sky/HosekWilkieSky.h"
#include "../sky/Heavens.h"
#include "../sky/SkyLight.h"
#include "../sky/Twilight.h"
#include "../sky/air_depth.h"
#include "../sky/clouds/CloudLight.h"

#include <array>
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
    // the sun is off and the sky is that of the sun at the horizon times what the twilight leaves of it by direction
    // and band (sky::Twilight), as the model ends at the horizon.
    // Several suns, and moons bright enough at night (sky::SkyLight), each light a sky of their own, and the skies add
    // up (Wilkie and Hosek 2013): the model's bands scaled by the light per the Sun's, one sampler for all of them.
    // Lights that would give less than a thousandth of the sky are left out.
    // Behind the air the heavens may stand (setNight: stars, moons, planets), dimmed and reddened towards the horizon,
    // and high up the air glows by itself (sky::airglow): by day the sky outshines them, and at night they are what
    // lights the scene and the ground beyond it, and the sampler knows them.
    class SkyShader final : public EnvironmentLight
    {
        // A light's sky: its model, a direction of the shader's frame in the model's, and the factor of its bands
        struct Source
        {
            std::shared_ptr<const sky::HosekWilkieSky> model;
            MFloat4x4 toItsFrame;
            sky::HosekWilkieSky::BandBlocks weights;
            // what is left of the model's light where the light stands below the horizon; null above it
            std::shared_ptr<const sky::Twilight> twilight;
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
        // The air at the bands' wavelengths, what lights it: the lights that shine at all, by their brightness, as they
        // are outside it, and the light of the sky and the ground on average
        std::array<sky::AirDepth, 2> air;
        std::vector<sky::CloudLight> outside;
        sky::HosekWilkieSky::BandBlocks around;
        // The brightness of what no twilight dims: a light above the horizon
        Float exposed;
        sky::Heavens heavens;
        // whether the stars' glow counts beside the sky's light, for the rays that gather it
        bool starsLight;
        // the factor of the air's own glow, 0 where it doesn't count beside the sky's light, and its layer's light
        // times it (sky::airglowLayer); null there
        Float airglow;
        std::shared_ptr<const spectral::TabulatedSpectrum> airglowLayer;
        // the ground's light by what counts of the stars and the airglow; null where nothing does
        std::shared_ptr<const spectral::TabulatedSpectrum> groundAtNight;
        // and their light per band on average over the sky, and the ground's by it
        sky::HosekWilkieSky::BandBlocks aroundAtNight;
        sky::HosekWilkieSky::BandBlocks belowAtNight;

        // The radiance per band towards a unit direction of the shader's frame, unbrightened
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks radianceTowards(const Float4& direction) const noexcept;

        // Sets the light around the air
        void measureAround() noexcept;

        // The light of a unit depth of the air along a way that falls to the ground: near the start that of the lights
        // which reach the air there and of the sky and the ground around it, far off, and close to the level, that of
        // the horizon's sky (at dusk the air far away still has sun). atNight: what that has besides (the stars' light)
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks
        lightOfAir(const sky::AirPath& path, const sky::HosekWilkieSky::BandBlocks& atNight) const noexcept;

        // The light's as a directional light (sun)
        [[nodiscard]] LightInfo directionalLight(ASizeT index) const;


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

        // The shader's sky with the sun at another place and another brightness, its model kept where it is the same
        // (both below the horizon)
        SkyShader(const SkyShader& shader, Float elevation, Float azimuth, Float brightness);

        ~SkyShader() override;

        // What stands behind the air, its brightness beside a sky of brightness 1, and the factor of the air's own glow
        // (1: the Earth's; 0: none)
        void setNight(sky::Heavens behindTheAir, Float airglowBrightness);
        [[nodiscard]] const sky::Heavens& getHeavens() const noexcept;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The stars are spread over the ray's footprint, as an image is filtered over it
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;

        // A moon before the sun hides its disc
        [[nodiscard]] Float passesDiscs(const BackgroundQuery& query, Float distance) const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;

        // Whether it is the sky of the Sun at that elevation, not below the horizon, of that turbidity and ground (its
        // model and sampler would be the same)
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
        // the same as a ray from a height (m) finds it, that misses the ground or meets it: the less air is left above,
        // the darker the sky, and the ground lies behind the air before it, which has the light of the sky at the
        // horizon. The model's sky is that of the ground
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks clearSky(const sky::AirPath& path) const noexcept;
        [[nodiscard]] const std::array<sky::AirDepth, 2>& getAir() const noexcept;
        // the light of the air along a way, where all of it is before it: the clear sky's, or that of the air over the
        // ground
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks airLight(const sky::AirPath& path) const noexcept;
        // what the air does to the light of a surface at the end of the way: it takes some of it and has its own, and
        // the same without its own (AirVeil::light is black)
        [[nodiscard]] AirVeil veil(const sky::AirPath& path, const SpectralContext& context) const noexcept;
        [[nodiscard]] static AirVeil passageOf(const sky::AirPath& path, const SpectralContext& context) noexcept;
        // sets a context's air to the sky's, which the two ask for
        void giveAir(SpectralContext& context) const noexcept;
        // how far (m) a surface on the ground shows without the air before it: where that takes a share of the light
        // that no step of an image shows
        [[nodiscard]] Float clearDistance() const noexcept;
        // its lights that shine at all, as they are outside the air, the brightest first
        [[nodiscard]] const std::vector<sky::CloudLight>& lightsOutside() const noexcept;
        // what stands behind the air and the glow high up in it, as a ray finds them through the air, below the horizon
        // the ground's light by them, from high up through the air before it; and its luminance for the rays that
        // gather light, by what counts
        [[nodiscard]] Float8 behindTheAir(const BackgroundQuery& query) const noexcept;
        [[nodiscard]] Float nightLuminance(const Float4& direction) const noexcept;
        // the mean radiance per band of what counts of the stars and the airglow, and the ground's by it
        [[nodiscard]] const sky::HosekWilkieSky::BandBlocks& skyAtNight() const noexcept;
        [[nodiscard]] const sky::HosekWilkieSky::BandBlocks& groundBelowNight() const noexcept;
        // the lights as given
        [[nodiscard]] std::span<const sky::SkyLight> getLights() const noexcept;
        // whether a light above the horizon lights the ground
        [[nodiscard]] bool isSunlit() const noexcept;
        // the irradiance per band by the sky on a surface facing up, and by a light on one facing it (none by one below
        // the horizon or one that doesn't count)
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks skyIrradiance() const noexcept;
        [[nodiscard]] sky::HosekWilkieSky::BandBlocks sunlightFacing(ASizeT index) const noexcept;
        // the stars' and the airglow's part of daylight and of meanRGB, 0 without them
        [[nodiscard]] Float starlight(const Float4& normal) const noexcept;
        [[nodiscard]] Float4 meanStarlight() const noexcept;

        // The linear sRGB of band values, no channel below 0
        [[nodiscard]] static Float4 displayRGB(const sky::HosekWilkieSky::BandBlocks& bands) noexcept;
    };
}
