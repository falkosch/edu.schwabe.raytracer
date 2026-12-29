#include "scenemodel/scene_file.h"
#include "../stdafx.h"

#include "scenemodel/scene_json.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace scenemodel
{
    std::expected<SceneModel, std::string> loadSceneFile(const std::filesystem::path& path)
    {
        std::ifstream file{path, std::ios::binary};
        if (!file)
        {
            return std::unexpected(path.generic_string() + ": cannot be opened");
        }
        const std::string text{std::istreambuf_iterator{file}, std::istreambuf_iterator<char>{}};
        auto scene = readSceneJson(text);
        if (!scene)
        {
            return std::unexpected(path.generic_string() + ": " + scene.error());
        }
        return scene;
    }

    std::expected<void, std::string> saveSceneFile(const std::filesystem::path& path, const SceneModel& model)
    {
        // into a file beside it, which takes its place once it is written whole: a full disk leaves the old one
        const auto text = writeSceneJson(model);
        auto written = path;
        written += ".saving";
        std::ofstream file{written, std::ios::binary | std::ios::trunc};
        file.write(text.data(), static_cast<std::streamsize>(text.size()));
        // (what the stream still holds may fail to be written too)
        file.close();
        std::error_code error;
        if (file)
        {
            std::filesystem::rename(written, path, error);
        }
        if (!file || error)
        {
            std::error_code ignored;
            std::filesystem::remove(written, ignored);
            return std::unexpected(
                path.generic_string() + ": cannot be written" + (error ? " (" + error.message() + ")" : std::string())
            );
        }
        return {};
    }
}
