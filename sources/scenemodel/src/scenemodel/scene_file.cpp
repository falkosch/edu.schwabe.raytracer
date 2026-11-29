#include "scenemodel/scene_file.h"
#include "../stdafx.h"

#include "scenemodel/scene_json.h"

#include <fstream>
#include <iterator>

namespace scenemodel
{
    std::expected<SceneModel, std::string> loadSceneFile(const std::filesystem::path& path)
    {
        std::ifstream file{path, std::ios::binary};
        if (!file)
        {
            return std::unexpected(path.generic_string() + ": cannot be opened");
        }
        const std::string text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        auto scene = readSceneJson(text);
        if (!scene)
        {
            return std::unexpected(path.generic_string() + ": " + scene.error());
        }
        return scene;
    }

    std::expected<void, std::string> saveSceneFile(const std::filesystem::path& path, const SceneModel& model)
    {
        const auto text = writeSceneJson(model);
        std::ofstream file{path, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!file)
        {
            return std::unexpected(path.generic_string() + ": cannot be written");
        }
        return {};
    }
}
