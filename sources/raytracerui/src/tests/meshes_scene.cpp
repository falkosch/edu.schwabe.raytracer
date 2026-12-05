#include "tests/meshes_scene.h"
#include "../stdafx.h"

#include <array>
#include <string_view>

namespace raytracerui
{
    using namespace scenemodel;

    namespace
    {
        constexpr auto Columns = 6;
        constexpr auto Cell = static_cast<Float>(0.45);
        constexpr auto Size = static_cast<Float>(0.38);
        constexpr auto Depth = static_cast<Float>(-0.3);

        [[nodiscard]] LightModel directional(
            std::string name, const Float kelvin, const Float brightness, const Float3& direction
        )
        {
            LightModel light;
            light.name = std::move(name);
            light.type = LightType::Directional;
            light.color = Color::blackbody(kelvin);
            light.brightness = brightness;
            light.direction = direction;
            return light;
        }
    }

    SceneModel meshesScene()
    {
        SceneModel scene;
        scene.name = "Meshes";
        scene.description = "Every mesh in data/meshes in a grid, each scaled to the same size by its largest extent and "
            "turned upright, in a light clay material in front of a dark backdrop";
        scene.background.color = Color::grey(Zero<Float>());
        // the light of the untraced bounces: where a Whitted render matches the default render in mean brightness
        scene.ambient.brightness = static_cast<Float>(0.0093);
        scene.lights.push_back(directional(
            "key", static_cast<Float>(5000), static_cast<Float>(0.4),
            Float3(NegativeTwo<Float>(), static_cast<Float>(2.5), static_cast<Float>(3.5))
        ));
        scene.lights.push_back(directional(
            "fill", static_cast<Float>(8000), static_cast<Float>(0.12),
            Float3(static_cast<Float>(2.5), Zero<Float>(), static_cast<Float>(3))
        ));

        ObjectModel backdrop;
        backdrop.name = "backdrop";
        backdrop.form.kind = FormKind::Plane;
        backdrop.placement.translation = Float3(Zero<Float>(), Zero<Float>(), -OneHalf<Float>());
        backdrop.material.type = MaterialType::Matte;
        backdrop.material.color =
            Color::linearSRGB(static_cast<Float>(0.18), static_cast<Float>(0.18), static_cast<Float>(0.2));
        scene.objects.push_back(std::move(backdrop));

        struct MeshPose
        {
            std::string_view name;
            Float3 rotation;
        };
        const std::array meshes{
            MeshPose{"auto_high", Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>())},
            MeshPose{"auto_low", Zero<Float3>()},
            MeshPose{"bunny_high", Zero<Float3>()},
            MeshPose{"bunny_low", Zero<Float3>()},
            MeshPose{"camel_head", Zero<Float3>()},
            MeshPose{"chair", Zero<Float3>()},
            MeshPose{"chessfigure", Zero<Float3>()},
            MeshPose{"cone", Zero<Float3>()},
            MeshPose{"cow", Zero<Float3>()},
            MeshPose{"cowboyhat", Zero<Float3>()},
            MeshPose{"cup", Zero<Float3>()},
            MeshPose{"cup_fluted", Zero<Float3>()},
            MeshPose{"dragon1", Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>())},
            MeshPose{"dragon2", Zero<Float3>()},
            MeshPose{"eight", Zero<Float3>()},
            MeshPose{"europemap", Zero<Float3>()},
            MeshPose{"heptoroid", Float3(static_cast<Float>(-60), Zero<Float>(), Zero<Float>())},
            MeshPose{"mannequin", Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>())},
            MeshPose{"pistol", Zero<Float3>()},
            MeshPose{"spaceshuttle", Zero<Float3>()},
            MeshPose{"sphere_high", Zero<Float3>()},
            MeshPose{"sphere_low", Zero<Float3>()},
            MeshPose{"spikey_sphere", Zero<Float3>()},
            MeshPose{"tank", Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>())},
            MeshPose{"teapot", Zero<Float3>()},
            MeshPose{"teapot_branch", Zero<Float3>()},
            MeshPose{"teapot_clean", Zero<Float3>()},
            MeshPose{"teapot_gem", Zero<Float3>()},
            MeshPose{"teapot_hex", Zero<Float3>()},
            MeshPose{"teapot_honey", Zero<Float3>()},
            MeshPose{"teapot_leaf", Zero<Float3>()},
            MeshPose{"temple", Zero<Float3>()},
            MeshPose{"tire", Float3(Zero<Float>(), static_cast<Float>(90), Zero<Float>())},
        };

        MaterialModel clay;
        clay.type = MaterialType::Plastic;
        clay.color = Color::linearSRGB(static_cast<Float>(0.6), static_cast<Float>(0.57), static_cast<Float>(0.53));
        clay.specular = static_cast<Float>(0.04);
        clay.roughness = Half<Float>();

        constexpr auto rows = (static_cast<int>(meshes.size()) + Columns - 1) / Columns;
        for (auto index = 0; index < static_cast<int>(meshes.size()); ++index)
        {
            const auto& [name, rotation] = meshes[static_cast<ASizeT>(index)];
            const auto column = index % Columns;
            const auto row = index / Columns;
            ObjectModel object;
            object.name = std::string{name};
            object.form.kind = FormKind::Mesh;
            object.form.mesh = std::string{name};
            object.form.fit = Size;
            object.placement.rotation = rotation;
            object.placement.translation = Float3(
                (static_cast<Float>(column) - Half<Float>() * static_cast<Float>(Columns - 1)) * Cell,
                (Half<Float>() * static_cast<Float>(rows - 1) - static_cast<Float>(row)) * Cell, Depth
            );
            object.material = clay;
            scene.objects.push_back(std::move(object));
        }
        return scene;
    }
}
