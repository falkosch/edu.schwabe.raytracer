#include "scenemodel_tests.h"

#include <scenemodel/celsius.h>

namespace scenemodel::test
{
    TEST_CLASS (CelsiusTest)
    {
        public
        :
        TEST_METHOD(countsFromAbsoluteZero)
        {
            constexpr auto Tolerance = static_cast<Float>(1e-4);
            Assert::AreEqual(static_cast<Float>(293.15), kelvinOf(static_cast<Float>(20)), Tolerance, L"20 degrees",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-40), celsiusOf(kelvinOf(static_cast<Float>(-40))), Tolerance,
                             L"there and back", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), kelvinOf(AbsoluteZero), L"absolute zero", LINE_INFO());
        }
    };
}
