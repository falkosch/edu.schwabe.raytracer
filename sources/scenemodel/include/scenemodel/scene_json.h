#pragma once

#include "SceneModel.h"

#include <expected>
#include <string>
#include <string_view>

namespace scenemodel
{
    // Reads a scene file's text (data/scenes/scene.schema.json describes the format; comments and trailing commas are
    // allowed): the model, or the first error with where it is (e.g. "lights[2].color: unknown colour space 'rgb'")
    [[nodiscard]] std::expected<SceneModel, std::string> readSceneJson(std::string_view text);

    // Writes the model as a scene file's text: indented, short arrays and objects on one line, values left out where
    // they are the defaults; reading it back gives the same model
    [[nodiscard]] std::string writeSceneJson(const SceneModel& model);
}
