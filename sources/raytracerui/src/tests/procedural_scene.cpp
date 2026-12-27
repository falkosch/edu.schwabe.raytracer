#include "tests/procedural_scene.h"
#include "../stdafx.h"

#include "tests/CityBuilder.h"

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        // A park in front of the camera, the avenue beside it and towers of several heights behind
        constexpr UInt_32 CatalogSeed = 6;
    }

    SceneModel proceduralScene(const UInt_32 seed)
    {
        SceneModel scene;
        scene.name = "Procedural";
        scene.description =
            "A city at night that a seed generates: streets by cutting the ground in two again and again, "
            "buildings by a few rules (tiers with setbacks, wings, roofs with tanks, coolers and masts), windows lit "
            "by chance, parks with trees at a least distance, cars and signs, and a street lamp every few steps, each "
            "a point light, in a haze";
        scene.background.color =
            Color::linearSRGB(static_cast<Float>(0.008), static_cast<Float>(0.014), static_cast<Float>(0.032));
        scene.camera.position = Float3(static_cast<Float>(-4.2), static_cast<Float>(3.4), static_cast<Float>(17.4));
        scene.camera.lookAt = Float3(static_cast<Float>(0.3), static_cast<Float>(1.2), NegativeTwo<Float>());
        scene.camera.fieldOfView = static_cast<Float>(40);

        // for the roofs, and for the haze beyond the city
        auto& moon = scene.lights.emplace_back();
        moon.name = "moon";
        moon.type = LightType::Directional;
        moon.color = Color::linearSRGB(static_cast<Float>(0.6), static_cast<Float>(0.75), One<Float>());
        moon.brightness = static_cast<Float>(0.1);
        moon.direction = Float3(static_cast<Float>(-0.6), static_cast<Float>(0.7), static_cast<Float>(-0.6));

        auto& haze = scene.fogs.emplace_back();
        haze.name = "haze";
        haze.distance = static_cast<Float>(14);
        haze.color = Color::grey(static_cast<Float>(0.9));
        haze.anisotropy = Half<Float>();
        haze.falloffHeight = OneHalf<Float>();

        CityBuilder(scene, seed).build();
        return scene;
    }

    SceneModel proceduralScene()
    {
        return proceduralScene(CatalogSeed);
    }
}
