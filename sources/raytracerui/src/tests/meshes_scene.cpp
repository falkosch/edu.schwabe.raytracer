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
        constexpr auto Cell = 0.45f;
        constexpr auto Size = 0.38f;
        constexpr auto Depth = -0.3f;

        LightModel directional(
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
        scene.ambient.brightness = 0.0093f;
        scene.lights.push_back(directional("key", Float{5000.f}, Float{0.4f}, Float3(-2.f, 2.5f, 3.5f)));
        scene.lights.push_back(directional("fill", Float{8000.f}, Float{0.12f}, Float3(2.5f, 0.f, 3.f)));

        ObjectModel backdrop;
        backdrop.name = "backdrop";
        backdrop.form.kind = FormKind::Plane;
        backdrop.placement.translation = Float3(Zero<Float>(), Zero<Float>(), Float{-1.5f});
        backdrop.material.type = MaterialType::Matte;
        backdrop.material.color = Color::linearSRGB(0.18f, 0.18f, 0.2f);
        scene.objects.push_back(std::move(backdrop));

        struct MeshPose
        {
            std::string_view name;
            Float3 rotation;
        };
        const std::array meshes{
            MeshPose{"auto_high", Float3(0.f, 90.f, 0.f)}, MeshPose{"auto_low", Zero<Float3>()},
            MeshPose{"bunny_high", Zero<Float3>()}, MeshPose{"bunny_low", Zero<Float3>()},
            MeshPose{"camel_head", Zero<Float3>()}, MeshPose{"chair", Zero<Float3>()},
            MeshPose{"chessfigure", Zero<Float3>()}, MeshPose{"cone", Zero<Float3>()}, MeshPose{"cow", Zero<Float3>()},
            MeshPose{"cowboyhat", Zero<Float3>()}, MeshPose{"cup", Zero<Float3>()},
            MeshPose{"cup_fluted", Zero<Float3>()}, MeshPose{"dragon1", Float3(-90.f, 0.f, 0.f)},
            MeshPose{"dragon2", Zero<Float3>()}, MeshPose{"eight", Zero<Float3>()},
            MeshPose{"europemap", Zero<Float3>()}, MeshPose{"heptoroid", Float3(-60.f, 0.f, 0.f)},
            MeshPose{"mannequin", Float3(-90.f, 0.f, 0.f)}, MeshPose{"pistol", Zero<Float3>()},
            MeshPose{"spaceshuttle", Zero<Float3>()}, MeshPose{"sphere_high", Zero<Float3>()},
            MeshPose{"sphere_low", Zero<Float3>()}, MeshPose{"spikey_sphere", Zero<Float3>()},
            MeshPose{"tank", Float3(0.f, 90.f, 0.f)}, MeshPose{"teapot", Zero<Float3>()},
            MeshPose{"teapot_branch", Zero<Float3>()}, MeshPose{"teapot_clean", Zero<Float3>()},
            MeshPose{"teapot_gem", Zero<Float3>()}, MeshPose{"teapot_hex", Zero<Float3>()},
            MeshPose{"teapot_honey", Zero<Float3>()}, MeshPose{"teapot_leaf", Zero<Float3>()},
            MeshPose{"temple", Zero<Float3>()}, MeshPose{"tire", Float3(0.f, 90.f, 0.f)},
        };

        MaterialModel clay;
        clay.type = MaterialType::Plastic;
        clay.color = Color::linearSRGB(0.6f, 0.57f, 0.53f);
        clay.specular = Float{0.04f};
        clay.roughness = Float{0.5f};

        const auto rows = (static_cast<int>(meshes.size()) + Columns - 1) / Columns;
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
                (static_cast<Float>(column) - 0.5f * static_cast<Float>(Columns - 1)) * Cell,
                (0.5f * static_cast<Float>(rows - 1) - static_cast<Float>(row)) * Cell, Depth
            );
            object.material = clay;
            scene.objects.push_back(std::move(object));
        }
        return scene;
    }
}
