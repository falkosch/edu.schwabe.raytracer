#include "scenemodel_tests.h"

#include <filesystem>
#include <fstream>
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

        // A save takes the old file's place once it is written whole, and one that fails leaves the old one
        TEST_METHOD(aFailedSaveKeepsTheFileThatIsThere)
        {
            const auto folder = std::filesystem::temp_directory_path() / "scenemodel-native-test-save";
            std::filesystem::create_directory(folder);
            const auto file = folder / "scene.json";
            const auto beside = folder / "scene.json.saving";
            SceneModel model;
            model.name = "first";
            const auto first = saveSceneFile(file, model);
            Assert::IsTrue(first.has_value(), L"a new file", LINE_INFO());
            model.name = "second";
            const auto second = saveSceneFile(file, model);
            Assert::IsTrue(second.has_value(), L"over the old one", LINE_INFO());
            Assert::IsFalse(std::filesystem::exists(beside), L"nothing left beside it", LINE_INFO());

            // a folder where the new file would be written: it can't be
            std::filesystem::create_directory(beside);
            std::ofstream{beside / "in the way"} << "x";
            model.name = "third";
            const auto third = saveSceneFile(file, model);
            Assert::IsFalse(third.has_value(), L"an error", LINE_INFO());
            Assert::IsTrue(third.error().find("scene.json") != std::string::npos, L"with the file", LINE_INFO());
            const auto kept = loadSceneFile(file);
            Assert::IsTrue(kept.has_value() && kept->name == "second", L"the old one stays", LINE_INFO());

            std::filesystem::remove(beside / "in the way");
            std::filesystem::remove(beside);
            std::filesystem::remove(file);
            std::filesystem::remove(folder);
        }
    };
}
