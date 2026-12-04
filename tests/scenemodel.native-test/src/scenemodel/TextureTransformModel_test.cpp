#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (TextureTransformModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const TextureTransformModel given{
                Float2(Two<Float>(), Half<Float>()), static_cast<Float>(30), Float2(Half<Float>(), One<Float>())
            };
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(TextureTransformModel{} == TextureTransformModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(TextureTransformModel&)>> changes[]{
                {L"scale u", [](TextureTransformModel& transform) { transform.scale[0] += One<Float>(); }},
                {L"scale v", [](TextureTransformModel& transform) { transform.scale[1] += One<Float>(); }},
                {L"rotation", [](TextureTransformModel& transform) { transform.rotation += One<Float>(); }},
                {L"translation u", [](TextureTransformModel& transform) { transform.translation[0] += One<Float>(); }},
                {L"translation v", [](TextureTransformModel& transform) { transform.translation[1] += One<Float>(); }},
            };
            for (const auto& [name, change] : changes)
            {
                TextureTransformModel changed;
                change(changed);
                Assert::IsFalse(changed == TextureTransformModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != TextureTransformModel{}, name, LINE_INFO());
            }
        }
    };
}
