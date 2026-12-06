#include "raytracerui_tests.h"

#include <image_file_format.h>

namespace raytracerui::test
{
    TEST_CLASS(ImageFileFormatTest)
    {
    public:
        TEST_METHOD(knowsTheExtensionsInAnyCase)
        {
            Assert::IsTrue(imageFileFormat("ray-traced.png") == ImageFileFormat::PNG, L"png", LINE_INFO());
            Assert::IsTrue(imageFileFormat("C:/images/ray-traced.BMP") == ImageFileFormat::BMP, L"BMP", LINE_INFO());
            Assert::IsTrue(imageFileFormat("render.Pfm") == ImageFileFormat::PFM, L"Pfm", LINE_INFO());
            Assert::IsTrue(imageFileFormat("render.hdr") == ImageFileFormat::RadianceHDR, L"hdr", LINE_INFO());
            Assert::IsTrue(imageFileFormat(R"(D:\renders\a.b\render.exr)") == ImageFileFormat::OpenEXR, L"exr",
                           LINE_INFO());
        }

        TEST_METHOD(othersAreUnknown)
        {
            Assert::IsTrue(imageFileFormat("render") == ImageFileFormat::Unknown, L"no extension", LINE_INFO());
            Assert::IsTrue(imageFileFormat("render.jpg") == ImageFileFormat::Unknown, L"jpg", LINE_INFO());
            Assert::IsTrue(imageFileFormat("renders.exr/render") == ImageFileFormat::Unknown, L"a directory's",
                           LINE_INFO());
            Assert::IsTrue(imageFileFormat("render.exr.txt") == ImageFileFormat::Unknown, L"the last one counts",
                           LINE_INFO());
        }

        TEST_METHOD(theFloatFormatsAreHighDynamicRange)
        {
            Assert::IsFalse(isHighDynamicRange(ImageFileFormat::Unknown), L"unknown", LINE_INFO());
            Assert::IsFalse(isHighDynamicRange(ImageFileFormat::PNG), L"png", LINE_INFO());
            Assert::IsFalse(isHighDynamicRange(ImageFileFormat::BMP), L"bmp", LINE_INFO());
            Assert::IsTrue(isHighDynamicRange(ImageFileFormat::PFM), L"pfm", LINE_INFO());
            Assert::IsTrue(isHighDynamicRange(ImageFileFormat::RadianceHDR), L"hdr", LINE_INFO());
            Assert::IsTrue(isHighDynamicRange(ImageFileFormat::OpenEXR), L"exr", LINE_INFO());
        }
    };
}
