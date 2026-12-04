#pragma once

#include "SceneModel.h"

#include <expected>
#include <filesystem>
#include <string>

namespace scenemodel
{
    // Reads a scene file (readSceneJson): the model, or an error naming the file
    [[nodiscard]] std::expected<SceneModel, std::string> loadSceneFile(const std::filesystem::path& path);

    // Writes the model to a scene file (writeSceneJson), or returns an error naming the file
    [[nodiscard]] std::expected<void, std::string>
    saveSceneFile(const std::filesystem::path& path, const SceneModel& model);
}
