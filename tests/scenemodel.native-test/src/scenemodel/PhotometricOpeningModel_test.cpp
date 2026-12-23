#include "scenemodel_tests.h"

#include <functional>

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (PhotometricOpeningModelTest)
    {
        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const PhotometricOpeningModel given{
                PhotometricOpeningKind::Rectangle, Two<Float>(),
                Float2(static_cast<Float>(1.2), static_cast<Float>(0.3))
            };
            const auto copy = given;
            Assert::IsTrue(copy == given, L"equal", LINE_INFO());
            Assert::IsFalse(copy != given, L"not unequal", LINE_INFO());
            Assert::IsTrue(PhotometricOpeningModel{} == PhotometricOpeningModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(isAPointByDefault)
        {
            const PhotometricOpeningModel opening;
            Assert::IsTrue(opening.kind == PhotometricOpeningKind::Point, L"no opening", LINE_INFO());
            Assert::AreEqual(One<Float>(), opening.scale, L"the scene in metres", LINE_INFO());
        }

        TEST_METHOD(differsByEveryMember)
        {
            const std::pair<const wchar_t*, std::function<void(PhotometricOpeningModel&)>> changes[]{
                {L"kind", [](PhotometricOpeningModel& opening) { opening.kind = PhotometricOpeningKind::Ellipse; }},
                {L"scale", [](PhotometricOpeningModel& opening) { opening.scale += One<Float>(); }},
                {L"size u", [](PhotometricOpeningModel& opening) { opening.size[0] += One<Float>(); }},
                {L"size v", [](PhotometricOpeningModel& opening) { opening.size[1] += One<Float>(); }},
                {L"height", [](PhotometricOpeningModel& opening) { opening.height += One<Float>(); }},
                {L"glow", [](PhotometricOpeningModel& opening) { opening.glow += One<Float>(); }},
            };
            for (const auto& [name, change] : changes)
            {
                PhotometricOpeningModel changed;
                change(changed);
                Assert::IsFalse(changed == PhotometricOpeningModel{}, name, LINE_INFO());
                Assert::IsTrue(changed != PhotometricOpeningModel{}, name, LINE_INFO());
            }
        }
    };
}
