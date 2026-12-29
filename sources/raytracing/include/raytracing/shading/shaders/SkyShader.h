#pragma once

#include "EnvironmentLight.h"

#include "../LightInfo.h"
#include "../heat/Daylight.h"
#include "../sky/HosekWilkieSky.h"
#include "../sky/PlacedStars.h"

#include <memory>
#include <optional>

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
    // Behind the air stars may stand (setStars), dimmed and reddened towards the horizon: by day the sky outshines
    // them, and at night they are what lights the scene. The sampler doesn't know them: its sky is dark then, but
    // nowhere black above the horizon.
    class SkyShader final : public EnvironmentLight
    {
        std::shared_ptr<const sky::HosekWilkieSky> model;
        Float elevationRadians;
        Float azimuthRadians;
        std::optional<sky::PlacedStars> stars;
        // whether the stars' glow counts beside the sky's light, for the rays that gather it
        bool starsLight;

        // The light of the stars through the air in the direction (none below the horizon)
        [[nodiscard]] Float8 starlight(const BackgroundQuery& query) const noexcept;

        // The luminance of the irradiance by the stars' glow on a surface facing the unit direction, and the linear
        // sRGB of its radiance averaged over all directions
        [[nodiscard]] Float starIrradiance(const Float4& normal) const noexcept;
        [[nodiscard]] Float4 meanStarRGB() const noexcept;

        SkyShader(
            std::shared_ptr<const sky::HosekWilkieSky> model, std::shared_ptr<const EnvironmentSampler> directions,
            Float elevation, Float azimuth, Float brightness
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

        // The stars behind the air (none: a sky without), their brightness beside a sky of brightness 1
        void setStars(std::optional<sky::PlacedStars> placedStars) noexcept;
        [[nodiscard]] const std::optional<sky::PlacedStars>& getStars() const noexcept;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The stars are spread over the ray's footprint, as an image is filtered over it
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;

        // Whether it is the sky of that elevation, turbidity and ground (its model and sampler would be the same: below
        // the horizon the sky of the sun at the horizon)
        [[nodiscard]] bool shows(Float elevation, Float turbidity, const Float4& groundAlbedo) const noexcept;
        [[nodiscard]] bool shows(
            Float elevation, Float turbidity, const std::array<double, sky::HosekWilkieBands>& groundAlbedo
        ) const noexcept;

        // The sun as a directional light: its direction, angular radius and spectrum, brightened as the sky, its disc
        // shown in the background (LightInfo::showsDisc); dark and without a disc below the horizon
        [[nodiscard]] LightInfo sun() const noexcept;

        // The luminance of the irradiance by the sky and the sun on a surface facing the unit direction, without
        // shadows (pi times what a white surface there reflects)
        [[nodiscard]] Float daylight(const Float4& normal) const noexcept;

        // The light of the sky with its sun at a place (elevation, azimuth) at the context's wavelengths, without a
        // shader's sampler (SkyCourse)
        [[nodiscard]] static Daylight daylightAt(
            Float elevation, Float azimuth, Float turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness,
            const SpectralContext& context
        );

        [[nodiscard]] const sky::HosekWilkieSky& getModel() const noexcept;
    };
}
