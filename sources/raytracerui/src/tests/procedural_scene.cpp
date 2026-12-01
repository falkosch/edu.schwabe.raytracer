#include "tests/procedural_scene.h"
#include "../stdafx.h"

#include <cmath>
#include <string>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr int LightsPerAxis = 3;
        constexpr int ObjectsPerAxis = 10;

        std::string triple(const int x, const int y, const int z)
        {
            return std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z);
        }
    }

    SceneModel proceduralScene()
    {
        SceneModel scene;
        scene.name = "Procedural";
        scene.description = "A parametric grid of point lights and marble spheres and boxes";
        scene.background.color = Color::grey(Zero<Float>());
        // the light of the untraced bounces: where a Whitted render matches the default render in mean brightness
        scene.ambient.brightness = 0.015f;

        // each light's emittance grows with its distance from the center, in all lights about as bright as the former
        // linear falloff 1 / (1 + d) lit the objects (times pi: a white surface facing a light reflects its
        // irradiance / pi, Lambert; times 4 for the inverse square falloff). The divisor is LightsPerAxis^3 + 1 = 28,
        // the brightness the scene was composed with, not the number of lights plus 1: 344 made it 12 times darker.
        constexpr auto ComposedDivisor = LightsPerAxis * LightsPerAxis * LightsPerAxis + 1;
        const auto emittanceScale = Float{4.f} * Pi<Float>() / static_cast<Float>(ComposedDivisor);
        for (auto z = -LightsPerAxis; z <= LightsPerAxis; ++z)
        {
            for (auto y = -LightsPerAxis; y <= LightsPerAxis; ++y)
            {
                for (auto x = -LightsPerAxis; x <= LightsPerAxis; ++x)
                {
                    LightModel light;
                    light.name = "light " + triple(x, y, z);
                    light.type = LightType::Point;
                    light.position = Float3(
                        static_cast<Float>(x) * Float{4.f}, static_cast<Float>(y) * Float{4.f},
                        static_cast<Float>(z) * Float{4.f}
                    );
                    const Float3 emittance{
                        std::abs(static_cast<Float>(x) * emittanceScale) + emittanceScale,
                        std::abs(static_cast<Float>(y) * emittanceScale) + emittanceScale,
                        std::abs(static_cast<Float>(z) * emittanceScale) + emittanceScale
                    };
                    light.color = {ColorSpace::LinearSRGB, emittance};
                    // the brightness of a point light of this intensity (LightModel)
                    light.brightness = luminance(emittance) / Pi<Float>();
                    scene.lights.push_back(std::move(light));
                }
            }
        }

        // glossy marble: a specular lobe of F0 0.2, the refraction indices of water (opaque, so they don't count)
        MaterialModel marble;
        marble.type = MaterialType::Plastic;
        marble.specular = Float{0.2f};
        marble.roughness = Float{0.3f};
        marble.ior = RefractionIndices::Water;
        marble.channelOverride(MaterialChannel::Diffusion) = ChannelModel::image("marble");

        for (auto z = -ObjectsPerAxis; z < ObjectsPerAxis; ++z)
        {
            for (auto y = -ObjectsPerAxis; y < ObjectsPerAxis; ++y)
            {
                for (auto x = -ObjectsPerAxis; x < ObjectsPerAxis; ++x)
                {
                    ObjectModel object;
                    object.name = triple(z, y, x);
                    object.form.kind = ((x + y + z) & 1) != 0 ? FormKind::Box : FormKind::Sphere;
                    const Float3 position{static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z)};
                    object.placement.scale = Float3(Float{0.25f});
                    object.placement.rotation = zxy(position) * Float3(Float{30.f});
                    object.placement.translation = position + Half<Float3>();
                    object.material = marble;
                    scene.objects.push_back(std::move(object));
                }
            }
        }
        return scene;
    }
}
