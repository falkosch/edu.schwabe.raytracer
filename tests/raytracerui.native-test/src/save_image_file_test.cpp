#include "raytracerui_tests.h"

#include <save_image_file.h>

#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

namespace raytracerui::test
{
    namespace
    {
        // A file in the temp directory, removed before and after the test
        [[nodiscard]] std::filesystem::path tempFile(const std::string& name)
        {
            auto path = std::filesystem::temp_directory_path() / ("raytracerui_test_" + name);
            std::error_code error;
            std::filesystem::remove(path, error);
            return path;
        }

        void removeFile(const std::filesystem::path& path)
        {
            std::error_code error;
            std::filesystem::remove(path, error);
        }

        // A scene-linear image of 2 x 1 pixels beyond the display's range, and a displayed bitmap that differs from it
        [[nodiscard]] std::unique_ptr<raytracer::HDRImage> sceneLinearImage()
        {
            auto image = std::make_unique<raytracer::HDRImage>(Size2{2, 1});
            (*image)[0] = Float4{static_cast<Float>(4), Two<Float>(), Half<Float>(), Zero<Float>()};
            (*image)[1] = Float4{static_cast<Float>(0.25), static_cast<Float>(16), One<Float>(), Zero<Float>()};
            return image;
        }

        [[nodiscard]] std::unique_ptr<raytracer::Bitmap> displayedBitmap()
        {
            auto bitmap = std::make_unique<raytracer::Bitmap>(Size2{2, 1});
            for (ASizeT i = 0; i < 6; ++i)
            {
                (*bitmap)[i] = static_cast<raytracer::Bitmap::VectorType::ValueType>(40 * i + 7);
            }
            return bitmap;
        }
    }

    TEST_CLASS(SaveImageFileTest)
    {
    public:
        TEST_METHOD(theFloatFormatsSaveTheSceneLinearImage)
        {
            const auto image = sceneLinearImage();
            const auto bitmap = displayedBitmap();
            for (const auto* const name : {"image.pfm", "image.hdr", "image.exr"})
            {
                const auto path = tempFile(name);
                Assert::IsTrue(saveImageFile(path.string(), *image, *bitmap, raytracer::EXRPixelType::Half), L"saved",
                               LINE_INFO());
                const auto extension = path.extension();
                const auto loaded = extension == ".pfm" ? raytracer::HDRImage::loadPFM(path.string())
                                    : extension == ".hdr" ? raytracer::HDRImage::loadHDR(path.string())
                                    : raytracer::HDRImage::loadEXR(path.string());
                removeFile(path);
                Assert::IsNotNull(loaded.get(), L"loads", LINE_INFO());
                for (ASizeT i = 0; i < 2; ++i)
                {
                    // exact but in RGBE: 2^-8 of the largest channel
                    const auto tolerance =
                        extension == ".hdr" ? max3((*image)[i]) / static_cast<Float>(256) : Zero<Float>();
                    Assert::IsTrue(max3(abs((*image)[i] - (*loaded)[i])) <= tolerance, L"the scene-linear values",
                                   LINE_INFO());
                }
            }
        }

        TEST_METHOD(pngAndBmpSaveTheDisplayedBitmap)
        {
            const auto image = sceneLinearImage();
            const auto bitmap = displayedBitmap();
            for (const auto* const name : {"image.png", "image.BMP"})
            {
                const auto path = tempFile(name);
                Assert::IsTrue(saveImageFile(path.string(), *image, *bitmap, raytracer::EXRPixelType::Half), L"saved",
                               LINE_INFO());
                const auto loaded = path.extension() == ".png" ? raytracer::Bitmap::loadPNG(path.string())
                                                               : raytracer::Bitmap::loadBMP(path.string());
                removeFile(path);
                Assert::IsNotNull(loaded.get(), L"loads", LINE_INFO());
                for (ASizeT i = 0; i < 6; ++i)
                {
                    Assert::AreEqual(
                        static_cast<int>((*bitmap)[i]), static_cast<int>((*loaded)[i]), L"the bitmap's bytes",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(otherExtensionsSaveNothing)
        {
            const auto path = tempFile("image.jpg");
            Assert::IsFalse(saveImageFile(path.string(), *sceneLinearImage(), *displayedBitmap(),
                                          raytracer::EXRPixelType::Float),
                            L"jpg", LINE_INFO());
            Assert::IsFalse(std::filesystem::exists(path), L"no file", LINE_INFO());
        }
    };
}
