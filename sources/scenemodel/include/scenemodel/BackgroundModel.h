#pragma once

#include "BackgroundKind.h"
#include "CelestialBodyModel.h"
#include "CloudsModel.h"
#include "Color.h"
#include "PortalModel.h"
#include "StarsModel.h"
#include "SunModel.h"

#include <raytracing/shading/shaders/EnvironmentProjection.h>

#include <optional>
#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    struct BackgroundModel
    {
        BackgroundKind kind{BackgroundKind::Color};

        // Environment: the image in data/textures (Resources::getTexture: a .ppm without the extension, a scene-linear
        // .pfm, .hdr or .exr with it), its projection and, for AllSkyFisheye, the radius of its horizon in the image
        // (half its width covers 0.5)
        std::string texture;
        raytracer::EnvironmentProjection projection{raytracer::EnvironmentProjection::FisheyeDome};
        Float horizonRadius{Half<Float>()};
        // Environment: the image turned by the angles in degrees about x, y and z (as an object's rotation), and the
        // factor of its radiance (1: the image as it is). Sky: its exposure (1: a white surface facing up under the
        // sun and the sky of raytracer::SkyShader::WhiteIlluminance, 100000 lux, shows white). Color: the factor of
        // its radiance (a lamp's, a narrow band's or a measured emission's light has luminance 1, as their colours)
        Float3 rotation{};
        Float brightness{One<Float>()};

        // Color: the radiance it shows, as picked (not normalized), times the brightness
        Color color{Color::grey(Zero<Float>())};
        // Color: whether it lights the scene as an environment light, as an image and a sky do (shadow rays to it,
        // weighed against the diffuse and glossy rays; portals; its light in the fog), else by the diffuse and glossy
        // rays that find it alone. A sky without air likewise
        bool environmentLight{false};

        // Sky: the place on the planet and the time, which put the sun where it is (sunPosition): the latitude
        // (degrees, -90 to 90, north positive), the day of the year (from 1, January 1) and the local mean solar time
        // (hours, 0 to 24: the planet's turn, 12 when the mean sun culminates), the planet's axial tilt (degrees, 0 to
        // 180: the Earth's 23.44) and where north lies in the scene (degrees about the vertical: 0 towards -z, the
        // start camera's view, 90 towards +x); the haze (turbidity, 1 to 10) and the ground's colour (its albedo,
        // which brightens the sky and fills the lower hemisphere)
        Float latitude{static_cast<Float>(45)};
        Float day{static_cast<Float>(172)};
        Float time{static_cast<Float>(10)};
        Float axialTilt{static_cast<Float>(23.44)};
        Float north{};
        Float turbidity{static_cast<Float>(3)};
        Color ground{Color::grey(static_cast<Float>(0.2))};
        // Sky: whether it has air, which scatters the light of its suns; without air it is black but for what stands
        // in it, all around: space, or a moon's sky
        bool air{true};
        // Sky: the sun that the planet circles, further suns around it, and moons and planets (celestialPlaces)
        SunModel sun{SunModel::earths()};
        std::vector<SunModel> suns;
        std::vector<CelestialBodyModel> bodies;
        // Sky: the stars behind the air (none: a sky without)
        std::optional<StarsModel> stars;
        // Sky: the brightness of the air's own glow at night per the Earth's, about as bright as all its stars; it
        // counts under air alone. 0: none
        Float airglow{One<Float>()};
        // Sky with air: its layers of clouds
        std::vector<CloudsModel> clouds;

        // The portals an environment light comes into rooms through (PortalModel): an image's, a sky's or a colour's
        // that lights as one (isEnvironmentLight). Another colour's don't count: it lights by the diffuse rays alone.
        std::vector<PortalModel> portals;

        // Whether it is a sky with air
        [[nodiscard]] bool hasAir() const noexcept;

        // Whether it lights the scene as an environment light: an image, a sky with air, a colour or a sky without
        // that says so
        [[nodiscard]] bool isEnvironmentLight() const noexcept;

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const BackgroundModel& other) const noexcept;
    };
}
