#include "raytracerui_tests.h"

#include <set>
#include <string>
#include <string_view>

namespace raytracerui::test
{
    namespace
    {
        [[nodiscard]] std::wstring wide(const std::string_view text)
        {
            return {text.begin(), text.end()};
        }
    }

    TEST_CLASS (SceneCatalogTest)
    {
        public
        :
        // The first scene is the app's default, and the regression baselines are its renders
        TEST_METHOD(startsWithTheCornellBox)
        {
            Assert::AreEqual("cornell-box", sceneCatalog()[0].id, L"the first scene", LINE_INFO());
        }

        // The dropdown has a heading where the group changes: a group in two pieces would have two
        TEST_METHOD(keepsEachGroupInOnePiece)
        {
            std::set<std::string_view> groups;
            std::string_view group;
            for (const auto& entry : sceneCatalog())
            {
                if (group != entry.group)
                {
                    group = entry.group;
                    Assert::IsTrue(groups.insert(group).second, wide(group).c_str(), LINE_INFO());
                }
            }
        }

        TEST_METHOD(findsEverySceneByItsOwnId)
        {
            const auto catalog = sceneCatalog();
            for (auto index = Zero<ASizeT>(); index < catalog.size(); ++index)
            {
                const auto found = findScene(catalog[index].id);
                Assert::IsTrue(found == index, wide(catalog[index].id).c_str(), LINE_INFO());
            }
            Assert::IsFalse(findScene("no such scene").has_value(), L"an unknown id", LINE_INFO());
        }

        // A scene is called in its file as in the dropdown, and has no ambient light: what lights it are its lights,
        // its background and what glows in it
        TEST_METHOD(namesItsScenesAndGivesThemNoAmbientLight)
        {
            enterDataDirectory();
            for (const auto& entry : sceneCatalog())
            {
                SceneModel model;
                if (entry.generate != nullptr)
                {
                    model = entry.generate();
                }
                else
                {
                    auto read = loadSceneFile(entry.file);
                    Assert::IsTrue(read.has_value(), wide(entry.id).c_str(), LINE_INFO());
                    model = std::move(*read);
                }
                Assert::AreEqual(std::string{entry.label}, model.name, wide(entry.id).c_str(), LINE_INFO());
                Assert::AreEqual(Zero<Float>(), model.ambient.brightness, wide(entry.id).c_str(), LINE_INFO());
            }
        }
    };
}
