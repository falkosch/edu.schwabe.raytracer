#include "raytracerui_tests.h"

#include <preview_resolution.h>

namespace raytracerui::test
{
    namespace
    {
        void assertResolution(const Size2& expected, const Size2& actual, const wchar_t* message)
        {
            Assert::AreEqual(x(expected), x(actual), message, LINE_INFO());
            Assert::AreEqual(y(expected), y(actual), message, LINE_INFO());
        }
    }

    TEST_CLASS(PreviewResolutionTest)
    {
    public:
        TEST_METHOD(keepsTheWindowsAspectRatioWithinTheMaximum)
        {
            const Size2 maximum{512, 512};
            assertResolution(Size2{512, 384}, previewResolution(Size2{1024, 768}, maximum), L"landscape");
            assertResolution(Size2{384, 512}, previewResolution(Size2{768, 1024}, maximum), L"portrait");
            assertResolution(Size2{512, 288}, previewResolution(Size2{1920, 1080}, maximum), L"16:9");
            assertResolution(Size2{512, 358}, previewResolution(Size2{1000, 700}, maximum), L"rounded");
            assertResolution(Size2{512, 512}, previewResolution(Size2{2000, 2000}, maximum), L"square");
            assertResolution(Size2{171, 512}, previewResolution(Size2{300, 900}, maximum), L"one side fits");
        }

        TEST_METHOD(isTheWindowWhereItFits)
        {
            const Size2 maximum{512, 512};
            assertResolution(Size2{512, 512}, previewResolution(Size2{512, 512}, maximum), L"the maximum");
            assertResolution(Size2{300, 200}, previewResolution(Size2{300, 200}, maximum), L"smaller");
            assertResolution(Size2{1, 1}, previewResolution(Size2{0, 0}, maximum), L"no window");
            assertResolution(Size2{64, 1}, previewResolution(Size2{4096, 1}, Size2{64, 64}), L"at least a row");
        }
    };
}
