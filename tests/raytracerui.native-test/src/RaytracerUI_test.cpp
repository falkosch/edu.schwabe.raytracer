#include "raytracerui_tests.h"

#include <RaytracerUI.h>

#include <raytracing/shading/color/palette_color.h>
#include <raytracing/shading/color/view_transform.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>

#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <system_error>

namespace raytracerui::test
{
    namespace
    {
        // The UI without a window: counts the renders it asks for, shows what it would display
        class OutputsUI final : public RaytracerUI
        {
        public:
            using RaytracerUI::RaytracerUI;

            int renders{};

            void triggerRaytracing(bool) override
            {
                ++renders;
            }

            [[nodiscard]] const raytracer::HDRImage* sceneLinear() const
            {
                return outputSceneLinear.get();
            }

            [[nodiscard]] const raytracer::HDRImage* displayed() const
            {
                return outputHDR.get();
            }

            using RaytracerUI::temperatureAt;

            [[nodiscard]] bool hasBitmap() const
            {
                return shownBitmap() != nullptr;
            }

            [[nodiscard]] bool rendersSpectra() const
            {
                return parameters.spectralOutput;
            }

            // The window's client size (reshape, without its render)
            void setWindowSize(const Size2& size)
            {
                screenSize = size;
            }
        };

        // A render's outputs of 2 x 1 pixels, each with values of its own
        [[nodiscard]] raytracer::RaytraceConfiguration renderOutputs()
        {
            raytracer::RaytraceConfiguration configuration{};
            configuration.runId = 1;
            configuration.resolution = Size2{2, 1};
            configuration.image = std::make_shared<raytracer::HDRImage>(Size2{2, 1});
            (*configuration.image)[0] = Float4(static_cast<Float>(4), Two<Float>(), Half<Float>(), Zero<Float>());
            (*configuration.image)[1] = Float4(static_cast<Float>(0.25), One<Float>(), Two<Float>(), Zero<Float>());
            configuration.timingMap = std::make_shared<raytracer::HDRImage>(Size2{2, 1});
            (*configuration.timingMap)[0] = Float4(One<Float>(), Two<Float>(), static_cast<Float>(4), Zero<Float>());
            configuration.depthMap = std::make_shared<raytracer::HDRImage>(Size2{2, 1});
            (*configuration.depthMap)[1] = Float4(Half<Float>(), Half<Float>(), Half<Float>(), Zero<Float>());
            configuration.spectralImage = std::make_shared<raytracer::SpectralImage>(Size2{2, 1});
            (*configuration.spectralImage)[0] = One<Float8>();
            (*configuration.spectralImage)[1] = Float8(Zero<Float4>(), Two<Float4>());
            return configuration;
        }

        // A file in the temp directory, removed before the test and when it goes
        struct TempFile
        {
            std::filesystem::path path;

            explicit TempFile(const std::string& name)
                : path(std::filesystem::temp_directory_path() / ("raytracerui_test_outputs_" + name))
            {
                std::error_code error;
                std::filesystem::remove(path, error);
            }

            ~TempFile()
            {
                std::error_code error;
                std::filesystem::remove(path, error);
            }

            TempFile(const TempFile&) = delete;
            TempFile& operator=(const TempFile&) = delete;
        };

        // The two pixels' colours are the same (a loaded image: null where it didn't load)
        // The map as a display mode shows and saves it: scaled to [0, 1] per channel (the renders' maps are as
        // measured)
        [[nodiscard]] std::unique_ptr<raytracer::HDRImage> scaled(const raytracer::HDRImage& map)
        {
            auto result = std::make_unique<raytracer::HDRImage>(map.getResolution());
            std::copy_n(map.getData(), 2, result->getData());
            result->normalizeEachChannel();
            return result;
        }

        void assertSamePixels(
            const raytracer::HDRImage& expected, const raytracer::HDRImage* const actual, const wchar_t* message
        )
        {
            Assert::IsNotNull(actual, message, LINE_INFO());
            for (auto i = Zero<ASizeT>(); i < 2; ++i)
            {
                Assert::AreEqual(Zero<Float>(), max3(abs(expected[i] - (*actual)[i])), message, LINE_INFO());
            }
        }
    }

    TEST_CLASS(RaytracerUITest)
    {
    public:
        // The render keeps its four outputs: each display mode shows its own, and switching renders nothing
        TEST_METHOD(displayModesShowTheRendersOutputsWithoutRendering)
        {
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            // no ray-traced.png: the first image would be saved after so many more
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            Assert::IsTrue(ui.rendersSpectra(), L"every render keeps its spectra", LINE_INFO());
            const auto configuration = renderOutputs();
            ui.notifyUpdate(configuration);

            Assert::IsTrue(ui.getDisplayMode() == DisplayMode::Image, L"the image first", LINE_INFO());
            Assert::IsTrue(ui.sceneLinear() == configuration.image.get(), L"the image", LINE_INFO());
            Assert::IsTrue(ui.displayed() != configuration.image.get(), L"displayed view-transformed", LINE_INFO());
            Assert::IsTrue(ui.hasBitmap(), L"a bitmap", LINE_INFO());

            ui.setDisplayMode(DisplayMode::TimingMap);
            assertSamePixels(*scaled(*configuration.timingMap), ui.sceneLinear(), L"the timing map, scaled");
            Assert::IsTrue(x((*ui.sceneLinear())[0]) == One<Float>(), L"its largest value 1", LINE_INFO());
            Assert::IsTrue(z((*configuration.timingMap)[0]) == static_cast<Float>(4), L"the render's own as it was",
                           LINE_INFO());
            Assert::IsTrue(ui.displayed() == ui.sceneLinear(), L"shown as that", LINE_INFO());

            ui.setDisplayMode(DisplayMode::DepthMap);
            assertSamePixels(*scaled(*configuration.depthMap), ui.sceneLinear(), L"the depth map, scaled");
            Assert::IsTrue(ui.displayed() == ui.sceneLinear(), L"shown as that", LINE_INFO());

            ui.setDisplayMode(DisplayMode::SpectralImage);
            assertSamePixels(*configuration.spectralImage->colours(), ui.sceneLinear(), L"the bins' colours");
            Assert::IsTrue(ui.displayed() != ui.sceneLinear(), L"displayed view-transformed", LINE_INFO());
            Assert::IsTrue(ui.hasBitmap(), L"a bitmap", LINE_INFO());

            ui.setDisplayMode(DisplayMode::Image);
            Assert::IsTrue(ui.sceneLinear() == configuration.image.get(), L"the image again", LINE_INFO());
            Assert::AreEqual(0, ui.renders, L"no render", LINE_INFO());
        }

        // What an infrared camera saw shows in the palette, the observer's image never does; another palette or the
        // automatic gain shows the last render again without rendering
        TEST_METHOD(aSensorsImageShowsInItsPalette)
        {
            using raytracer::color::Palette;
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            const auto configuration = renderOutputs();
            const auto dim = zeroW(Float4(static_cast<Float>(0.01)));
            const auto bright = zeroW(Float4(static_cast<Float>(0.1)));
            (*configuration.image)[0] = dim;
            (*configuration.image)[1] = bright;
            const auto assertShown = [&](const Float4& expected, const ASizeT pixel, const wchar_t* message)
            {
                Assert::IsTrue(
                    max3(abs(expected - (*ui.displayed())[pixel])) < static_cast<Float>(1e-5), message, LINE_INFO()
                );
            };
            const auto iron = [](const Float4& linear)
            {
                return raytracer::color::paletteColor(Palette::Iron, y(raytracer::color::agx(linear)));
            };

            ui.setSensorDisplay(Palette::Iron, false);
            ui.notifyUpdate(configuration);
            assertShown(raytracer::color::agx(bright), 1, L"the observer's own colours");

            const auto infrared = raytracer::spectral::builtInSensor(raytracer::spectral::Sensor::Infrared);
            ui.setSensor(infrared);
            auto seen = configuration;
            seen.sensor = infrared;
            ui.notifyUpdate(seen);
            assertShown(iron(dim), 0, L"iron, dim");
            assertShown(iron(bright), 1, L"iron, bright");
            Assert::IsTrue(ui.sceneLinear() == configuration.image.get(), L"the signal itself is kept", LINE_INFO());

            // the brightest becomes white: 1 / 0.1
            ui.setSensorDisplay(Palette::Iron, true);
            ui.showDisplaySettings();
            assertShown(iron(dim * Float4(static_cast<Float>(10))), 0, L"brightened");
            ui.setSensorDisplay(Palette::WhiteHot, false);
            ui.showDisplaySettings();
            assertShown(oneW(yyyy(raytracer::color::agx(dim))), 0, L"greys");
            Assert::AreEqual(0, ui.renders, L"no render", LINE_INFO());
        }

        // What the device around a sensor adds shows in the image, the same for each look at a render; the signal,
        // which files save and the temperatures are read from, stays the sensor's
        TEST_METHOD(devicesAddTheirNoiseToWhatShows)
        {
            using raytracer::color::Palette;
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            const auto tube =
                raytracer::spectral::builtInSensor(raytracer::spectral::Sensor::GalliumArsenideIntensifier);
            auto configuration = renderOutputs();
            configuration.sensor = tube;
            configuration.runId = One<ASizeT>();
            ui.setSensor(tube);
            ui.setSensorDisplay(Palette::WhiteHot, false);
            ui.notifyUpdate(configuration);
            const auto count = x(configuration.image->getResolution()) * y(configuration.image->getResolution());
            const auto pixels = [&]
            {
                return std::vector<Float4>(ui.displayed()->getData(), ui.displayed()->getData() + count);
            };
            const auto same = [&pixels](const std::vector<Float4>& other)
            {
                return std::ranges::equal(
                    pixels(), other, [](const Float4& a, const Float4& b) { return allTrue(a == b); }
                );
            };
            const auto plain = pixels();

            raytracer::DeviceLook look;
            look.electrons = static_cast<Float>(1e4);
            ui.setDeviceLook(look);
            ui.showDisplaySettings();
            Assert::IsFalse(same(plain), L"noise", LINE_INFO());
            Assert::IsTrue(ui.sceneLinear() == configuration.image.get(), L"the signal is kept", LINE_INFO());
            const auto noisy = pixels();
            ui.showDisplaySettings();
            Assert::IsTrue(same(noisy), L"the same noise for the same render", LINE_INFO());
            configuration.runId = Two<ASizeT>();
            ui.notifyUpdate(configuration);
            Assert::IsFalse(same(noisy), L"another render's", LINE_INFO());

            ui.setDeviceLook(std::nullopt);
            ui.showDisplaySettings();
            Assert::IsTrue(same(plain), L"none", LINE_INFO());
            Assert::AreEqual(0, ui.renders, L"no render", LINE_INFO());
        }

        // A thermal camera's image: the palette between two temperatures, its own coldest and warmest or those given,
        // whatever the exposure; and the temperature at a pixel
        TEST_METHOD(thermalImagesShowTemperatures)
        {
            using raytracer::color::Palette;
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            const auto thermal = raytracer::spectral::builtInSensor(raytracer::spectral::Sensor::Thermal);
            const auto& temperatures = *thermal->getTemperatures();
            auto configuration = renderOutputs();
            configuration.sensor = thermal;
            const auto cold = static_cast<Float>(280);
            const auto warm = static_cast<Float>(320);
            auto& image = *configuration.image;
            const auto resolution = image.getResolution();
            const auto count = x(resolution) * y(resolution);
            for (auto pixel = Zero<ASizeT>(); pixel < count; ++pixel)
            {
                image[pixel] = zeroW(Float4(temperatures.signal(pixel % 2 == Zero<ASizeT>() ? cold : warm)));
            }
            const auto assertShown = [&](const Float share, const ASizeT pixel, const wchar_t* message)
            {
                const auto expected = raytracer::color::paletteColor(Palette::Iron, share);
                Assert::IsTrue(
                    max3(abs(expected - (*ui.displayed())[pixel])) < static_cast<Float>(0.01), message, LINE_INFO()
                );
            };
            ui.setSensor(thermal);
            ui.setExposure(static_cast<Float>(3));
            ui.setSensorDisplay(Palette::Iron, true);
            ui.notifyUpdate(configuration);
            assertShown(Zero<Float>(), 0, L"the coldest");
            assertShown(One<Float>(), 1, L"the warmest");
            Assert::AreEqual(warm, ui.temperatureAt(Size2{1, 0}).value(), static_cast<Float>(0.05), L"at a pixel",
                             LINE_INFO());
            Assert::IsFalse(ui.temperatureAt(resolution).has_value(), L"none beside the image", LINE_INFO());

            ui.setSensorDisplay(
                Palette::Iron, false,
                raytracer::color::TemperatureSpan{static_cast<Float>(270), static_cast<Float>(370)}
            );
            ui.showDisplaySettings();
            assertShown(static_cast<Float>(0.1), 0, L"cold in a range");
            assertShown(Half<Float>(), 1, L"warm in a range");
        }

        // Save As saves what the display mode shows: the image or a map by the extension, the spectral image as a
        // spectral OpenEXR file only
        TEST_METHOD(savingSavesWhatTheDisplayModeShows)
        {
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            const auto configuration = renderOutputs();
            ui.notifyUpdate(configuration);

            const TempFile image{"image.pfm"};
            Assert::IsTrue(ui.saveShownOutput(image.path.string(), raytracer::EXRPixelType::Float), L"saved",
                           LINE_INFO());
            const auto savedImage = raytracer::HDRImage::loadPFM(image.path.string());
            assertSamePixels(*configuration.image, savedImage.get(), L"the image");

            ui.setDisplayMode(DisplayMode::TimingMap);
            const TempFile timing{"timing.pfm"};
            Assert::IsTrue(ui.saveShownOutput(timing.path.string(), raytracer::EXRPixelType::Float), L"saved",
                           LINE_INFO());
            assertSamePixels(*scaled(*configuration.timingMap), raytracer::HDRImage::loadPFM(timing.path.string()).get(),
                             L"the timing map");

            ui.setDisplayMode(DisplayMode::SpectralImage);
            const TempFile png{"spectra.png"};
            Assert::IsFalse(ui.saveShownOutput(png.path.string(), raytracer::EXRPixelType::Float), L"not as PNG",
                            LINE_INFO());
            Assert::IsFalse(std::filesystem::exists(png.path), L"no file", LINE_INFO());
            const TempFile spectra{"spectra.exr"};
            Assert::IsTrue(ui.saveShownOutput(spectra.path.string(), raytracer::EXRPixelType::Half), L"saved",
                           LINE_INFO());
            // its R, G and B are the render's image (the bins beside them: SpectralImage's tests)
            assertSamePixels(*configuration.image, raytracer::HDRImage::loadEXR(spectra.path.string()).get(),
                             L"beside the render's image");
            const TempFile plain{"plain.exr"};
            ui.setDisplayMode(DisplayMode::Image);
            Assert::IsTrue(ui.saveShownOutput(plain.path.string(), raytracer::EXRPixelType::Float), L"saved",
                           LINE_INFO());
            Assert::IsTrue(std::filesystem::file_size(spectra.path) > std::filesystem::file_size(plain.path),
                           L"the spectral file holds more channels", LINE_INFO());
            Assert::AreEqual(0, ui.renders, L"no render", LINE_INFO());
        }

        // A fast preview is smaller than the window (stretched over it as it shows): Save As saves the output at its
        // own resolution, whatever the window's size
        TEST_METHOD(savingKeepsTheOutputsResolution)
        {
            raytracer::Raytracer raytracer;
            OutputsUI ui{raytracer, raytracer::RaytraceParameters{}, Size2{64, 64}};
            ui.setCameraMoves(std::numeric_limits<ASizeT>::max() - One<ASizeT>());
            const auto configuration = renderOutputs();
            ui.notifyUpdate(configuration);
            ui.setWindowSize(Size2{1024, 768});

            const TempFile image{"resolution.pfm"};
            Assert::IsTrue(ui.saveShownOutput(image.path.string(), raytracer::EXRPixelType::Float), L"saved",
                           LINE_INFO());
            const auto saved = raytracer::HDRImage::loadPFM(image.path.string());
            Assert::IsNotNull(saved.get(), L"loads", LINE_INFO());
            Assert::AreEqual(static_cast<Size2::ValueType>(2), x(saved->getResolution()), L"the output's width",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Size2::ValueType>(1), y(saved->getResolution()), L"the output's height",
                             LINE_INFO());

            ui.setDisplayMode(DisplayMode::SpectralImage);
            const TempFile spectra{"resolution.exr"};
            Assert::IsTrue(ui.saveShownOutput(spectra.path.string(), raytracer::EXRPixelType::Float), L"saved",
                           LINE_INFO());
            const auto rgb = raytracer::HDRImage::loadEXR(spectra.path.string());
            Assert::IsNotNull(rgb.get(), L"loads", LINE_INFO());
            Assert::AreEqual(static_cast<Size2::ValueType>(2), x(rgb->getResolution()), L"the output's width",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Size2::ValueType>(1), y(rgb->getResolution()), L"the output's height",
                             LINE_INFO());
            Assert::AreEqual(0, ui.renders, L"no render", LINE_INFO());
        }
    };
}
