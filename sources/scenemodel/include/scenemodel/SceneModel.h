#pragma once

#include "AmbientLightModel.h"
#include "BackgroundModel.h"
#include "CameraModel.h"
#include "FogModel.h"
#include "HeatModel.h"
#include "LightModel.h"
#include "ObjectModel.h"

#include <string>
#include <vector>

namespace scenemodel
{
    // A scene as the user sees and edits it, and as scene files store it (scene_json.h): what the explorer shows.
    // SceneCompiler turns it into the raytracer's scene.
    struct SceneModel
    {
        std::string name;
        std::string description;
        CameraModel camera{};
        BackgroundModel background{};
        AmbientLightModel ambient{};
        HeatModel heat{};
        std::vector<FogModel> fogs;
        std::vector<LightModel> lights;
        std::vector<ObjectModel> objects;

        [[nodiscard]] bool operator==(const SceneModel&) const = default;
    };
}
