#include "tests/SceneCatalog.h"
#include "../stdafx.h"

#include "tests/meshes_scene.h"
#include "tests/procedural_scene.h"

#include <array>

namespace raytracerui
{
    namespace
    {
        constexpr std::array scenes{
            SceneEntry{"cornell-box", "Cornell Box", "scenes/cornell-box.json", nullptr},
            SceneEntry{"procedural", "Procedural", nullptr, &proceduralScene},
            SceneEntry{"forms", "Forms", "scenes/forms.json", nullptr},
            SceneEntry{"lighting", "Lighting", "scenes/lighting.json", nullptr},
            SceneEntry{"shading", "Shading", "scenes/shading.json", nullptr},
            SceneEntry{"materials", "Materials & Noise", "scenes/materials.json", nullptr},
            SceneEntry{"meshes", "Meshes", nullptr, &meshesScene},
            SceneEntry{"scattering", "Scattering", "scenes/scattering.json", nullptr},
            SceneEntry{"showcase", "Showcase", "scenes/showcase.json", nullptr},
            SceneEntry{"spots", "Spots", "scenes/spots.json", nullptr},
            SceneEntry{"spot-optics", "Spot Optics", "scenes/spot-optics.json", nullptr},
            SceneEntry{"spot-reflectors", "Spot Reflectors", "scenes/spot-reflectors.json", nullptr},
            SceneEntry{"spot-projections", "Spot Projections", "scenes/spot-projections.json", nullptr},
            SceneEntry{"light-shapes", "Light Shapes", "scenes/light-shapes.json", nullptr},
            SceneEntry{"light-textures", "Light Textures", "scenes/light-textures.json", nullptr},
            SceneEntry{"form-lights", "Form Lights", "scenes/form-lights.json", nullptr},
            SceneEntry{"mesh-lights", "Mesh Lights", "scenes/mesh-lights.json", nullptr},
            SceneEntry{"neon", "Neon", "scenes/neon.json", nullptr},
            SceneEntry{"photometric", "Photometric", "scenes/photometric.json", nullptr},
            SceneEntry{"luminaires", "Luminaires", "scenes/luminaires.json", nullptr},
            SceneEntry{"fog-shapes", "Fog Shapes", "scenes/fog-shapes.json", nullptr},
            SceneEntry{"halloween", "Halloween", "scenes/halloween.json", nullptr},
            SceneEntry{"outdoors", "Outdoors", "scenes/outdoors.json", nullptr},
            SceneEntry{"clear-sky", "Clear Sky", "scenes/clear-sky.json", nullptr},
            SceneEntry{"interior", "Interior", "scenes/interior.json", nullptr},
            SceneEntry{"lamps", "Lamps", "scenes/lamps.json", nullptr},
            SceneEntry{"dispersion", "Dispersion", "scenes/dispersion.json", nullptr},
        };
    }

    std::span<const SceneEntry> sceneCatalog() noexcept
    {
        return scenes;
    }

    std::optional<ASizeT> findScene(const std::string_view id) noexcept
    {
        for (auto index = Zero<ASizeT>(); index < scenes.size(); ++index)
        {
            if (id == scenes[index].id)
            {
                return index;
            }
        }
        return std::nullopt;
    }
}
