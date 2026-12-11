#include "scenemodel_tests.h"

#include <filesystem>
#include <string>

namespace scenemodel::test
{
    namespace
    {
        std::wstring wide(const std::string& text)
        {
            return {text.begin(), text.end()};
        }
    }

    TEST_CLASS (SceneFileTest)
    {
        public
        :
        // Every scene file of data/scenes reads, and writes back as the same model
        TEST_METHOD(scenesOfTheDataDirectoryRead)
        {
            // in data/, where the scenes' spectrum files are read from
            const auto previous = std::filesystem::current_path();
            std::filesystem::current_path(std::filesystem::path{SCENES_DIRECTORY}.parent_path());
            auto count = Zero<ASizeT>();
            for (const auto& entry : std::filesystem::directory_iterator{SCENES_DIRECTORY})
            {
                if (entry.path().extension() != ".json" || entry.path().filename() == "scene.schema.json")
                {
                    continue;
                }
                const auto scene = loadSceneFile(entry.path());
                if (!scene)
                {
                    Assert::Fail(wide(scene.error()).c_str(), LINE_INFO());
                }
                Assert::IsFalse(scene->name.empty(), wide(entry.path().string()).c_str(), LINE_INFO());
                const auto again = readSceneJson(writeSceneJson(*scene));
                Assert::IsTrue(again.has_value() && *again == *scene, wide(entry.path().string()).c_str(), LINE_INFO());
                ++count;
            }
            std::filesystem::current_path(previous);
            Assert::IsTrue(count >= ASizeT{6}, L"the scene files", LINE_INFO());
        }

        TEST_METHOD(missingFilesReportTheirName)
        {
            const auto scene = loadSceneFile("no/such/scene.json");
            Assert::IsFalse(scene.has_value(), L"an error", LINE_INFO());
            Assert::IsTrue(scene.error().find("no/such/scene.json") != std::string::npos, L"the file", LINE_INFO());
        }
    };
}
