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
            std::string name, const Float kelvin, const Float brightness, const Vector3& direction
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
        scene.lights.push_back(directional("key", Float{5000.f}, Float{0.4f}, {-2.f, 2.5f, 3.5f}));
        scene.lights.push_back(directional("fill", Float{8000.f}, Float{0.12f}, {2.5f, 0.f, 3.f}));

        ObjectModel backdrop;
        backdrop.name = "backdrop";
        backdrop.form.kind = FormKind::Plane;
        backdrop.placement.translation = {Zero<Float>(), Zero<Float>(), Float{-1.5f}};
        backdrop.material.type = MaterialType::Matte;
        backdrop.material.color = Color::linearSRGB(0.18f, 0.18f, 0.2f);
        scene.objects.push_back(std::move(backdrop));

        struct MeshPose
        {
            std::string_view name;
            Vector3 rotation;
        };
        const std::array meshes{
            MeshPose{"auto_high", {0.f, 90.f, 0.f}}, MeshPose{"auto_low", {}}, MeshPose{"bunny_high", {}},
            MeshPose{"bunny_low", {}}, MeshPose{"camel_head", {}}, MeshPose{"chair", {}},
            MeshPose{"chessfigure", {}}, MeshPose{"cone", {}}, MeshPose{"cow", {}}, MeshPose{"cowboyhat", {}},
            MeshPose{"cup", {}}, MeshPose{"cup_fluted", {}}, MeshPose{"dragon1", {-90.f, 0.f, 0.f}},
            MeshPose{"dragon2", {}}, MeshPose{"eight", {}}, MeshPose{"europemap", {}},
            MeshPose{"heptoroid", {-60.f, 0.f, 0.f}}, MeshPose{"mannequin", {-90.f, 0.f, 0.f}}, MeshPose{"pistol", {}},
            MeshPose{"spaceshuttle", {}}, MeshPose{"sphere_high", {}}, MeshPose{"sphere_low", {}},
            MeshPose{"spikey_sphere", {}}, MeshPose{"tank", {0.f, 90.f, 0.f}}, MeshPose{"teapot", {}},
            MeshPose{"teapot_branch", {}}, MeshPose{"teapot_clean", {}}, MeshPose{"teapot_gem", {}},
            MeshPose{"teapot_hex", {}}, MeshPose{"teapot_honey", {}}, MeshPose{"teapot_leaf", {}},
            MeshPose{"temple", {}}, MeshPose{"tire", {0.f, 90.f, 0.f}},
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
            object.placement.translation = {
                (static_cast<Float>(column) - 0.5f * static_cast<Float>(Columns - 1)) * Cell,
                (0.5f * static_cast<Float>(rows - 1) - static_cast<Float>(row)) * Cell, Depth
            };
            object.material = clay;
            scene.objects.push_back(std::move(object));
        }
        return scene;
    }
}
