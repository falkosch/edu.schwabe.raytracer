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
            SceneEntry{"Reference", "cornell-box", "Cornell Box", "scenes/cornell-box.json", nullptr},
            SceneEntry{"Reference", "studio", "Studio", "scenes/studio.json", nullptr},
            SceneEntry{"Showcases", "space-station", "Space Station", "scenes/space-station.json", nullptr},
            SceneEntry{"Showcases", "interior", "Interior", "scenes/interior.json", nullptr},
            SceneEntry{"Showcases", "halloween", "Halloween", "scenes/halloween.json", nullptr},
            SceneEntry{"Geometry", "forms", "Forms", "scenes/forms.json", nullptr},
            SceneEntry{"Geometry", "meshes", "Meshes", nullptr, &meshesScene},
            SceneEntry{"Geometry", "procedural", "Procedural", nullptr, &proceduralScene},
            SceneEntry{"Materials", "materials", "Materials & Noise", "scenes/materials.json", nullptr},
            SceneEntry{"Materials", "textures", "Textures", "scenes/textures.json", nullptr},
            SceneEntry{"Materials", "scattering", "Scattering", "scenes/scattering.json", nullptr},
            SceneEntry{"Materials", "dispersion", "Dispersion", "scenes/dispersion.json", nullptr},
            SceneEntry{"Materials", "thin-films", "Thin Films", "scenes/thin-films.json", nullptr},
            SceneEntry{"Light Color", "light-colors", "Light Colors", "scenes/light-colors.json", nullptr},
            SceneEntry{"Light Color", "color-rendering", "Color Rendering", "scenes/color-rendering.json", nullptr},
            SceneEntry{"Light Sources", "light-shapes", "Light Shapes", "scenes/light-shapes.json", nullptr},
            SceneEntry{"Light Sources", "light-textures", "Light Textures", "scenes/light-textures.json", nullptr},
            SceneEntry{"Light Sources", "form-lights", "Form Lights", "scenes/form-lights.json", nullptr},
            SceneEntry{"Light Sources", "mesh-lights", "Mesh Lights", "scenes/mesh-lights.json", nullptr},
            SceneEntry{"Light Sources", "neon", "Neon", "scenes/neon.json", nullptr},
            SceneEntry{"Spots", "spots", "Spots", "scenes/spots.json", nullptr},
            SceneEntry{"Spots", "spot-optics", "Spot Optics", "scenes/spot-optics.json", nullptr},
            SceneEntry{"Spots", "spot-projections", "Spot Projections", "scenes/spot-projections.json", nullptr},
            SceneEntry{"Spots", "spot-reflectors", "Spot Reflectors", "scenes/spot-reflectors.json", nullptr},
            SceneEntry{"Photometric Lights", "photometric", "Photometric", "scenes/photometric.json", nullptr},
            SceneEntry{"Photometric Lights", "luminaires", "Luminaires", "scenes/luminaires.json", nullptr},
            SceneEntry{"Sky & Air", "outdoors", "Outdoors", "scenes/outdoors.json", nullptr},
            SceneEntry{"Sky & Air", "alien-sky", "Alien Sky", "scenes/alien-sky.json", nullptr},
            SceneEntry{"Sky & Air", "fog-shapes", "Fog Shapes", "scenes/fog-shapes.json", nullptr},
            SceneEntry{"Camera", "lens", "Lens", "scenes/lens.json", nullptr},
            SceneEntry{"Camera", "portrait", "Portrait", "scenes/portrait.json", nullptr},
            SceneEntry{"Sensors", "night-yard", "Night Yard", "scenes/night-yard.json", nullptr},
            SceneEntry{"Sensors", "infrared-garden", "Infrared Garden", "scenes/infrared-garden.json", nullptr},
            SceneEntry{"Sensors", "thermal-kitchen", "Thermal Kitchen", "scenes/thermal-kitchen.json", nullptr},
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
