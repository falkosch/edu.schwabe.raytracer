#include "raytracing_tests.h"

#include <raytracing/common/HDRImage.h>
#include <raytracing/common/SpectralImage.h>
#include <raytracing/shading/color/rgb_luminance.h>
#include <raytracing/shading/lens/diffract_image.h>

#include <vectorization.h>

#include <cmath>
#include <cstring>
#include <format>
#include <numbers>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        using shading::ApertureShape;

        constexpr ASizeT Side = 257;
        constexpr ASizeT Middle = Side / 2;

        // An f/2.8 lens before a 35 mm film's frame of 512 pixels: at 550 nm the phase 143 per pixel
        constexpr auto PixelPhase = static_cast<Float>(78600);

        // A dim grey image with one pixel of white light in its middle, so many times as bright
        struct PointOfLight
        {
            HDRImage image{Size2(Side, Side)};
            SpectralImage spectra{Size2(Side, Side)};

            explicit PointOfLight(const Float brightness, const Float8& colour = One<Float8>())
            {
                for (auto pixel = Zero<ASizeT>(); pixel < Side * Side; ++pixel)
                {
                    spectra[pixel] = Float8(static_cast<Float>(0.01));
                    image[pixel] = zeroW(spectra.getSignal().displayOf(spectral::Spectrum{spectra[pixel]}).value);
                }
                const auto middle = Middle * Side + Middle;
                spectra[middle] = colour * Float8(brightness);
                image[middle] = zeroW(spectra.getSignal().displayOf(spectral::Spectrum{spectra[middle]}).value);
            }
        };

        [[nodiscard]] double luminanceOf(const HDRImage& image)
        {
            auto sum = 0.0;
            for (auto pixel = Zero<ASizeT>(); pixel < Side * Side; ++pixel)
            {
                sum += static_cast<double>(color::rgbLuminance(image[pixel]));
            }
            return sum;
        }

        [[nodiscard]] double binSum(const SpectralImage& spectra, const ASizeT bin)
        {
            auto sum = 0.0;
            for (auto pixel = Zero<ASizeT>(); pixel < Side * Side; ++pixel)
            {
                sum += static_cast<double>(spectra[pixel][bin]);
            }
            return sum;
        }

        // The light that the filter brought to the pixels from a distance of the middle on, per channel
        [[nodiscard]] Float4 gainedBeyond(const HDRImage& image, const HDRImage& before, const double distance)
        {
            auto sum = Zero<Float4>();
            for (auto row = Zero<ASizeT>(); row < Side; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Side; ++column)
                {
                    const auto away = std::hypot(static_cast<double>(column) - static_cast<double>(Middle),
                                                 static_cast<double>(row) - static_cast<double>(Middle));
                    if (away >= distance)
                    {
                        sum += image[row * Side + column] - before[row * Side + column];
                    }
                }
            }
            return sum;
        }

        [[nodiscard]] std::vector<Float4, AlignedAllocator<Float4>> pixelsOf(const HDRImage& image)
        {
            return {image.getData(), image.getData() + Side * Side};
        }
    }

    TEST_CLASS(DiffractImageTest)
    {
    public:
        // The backlog item's measure: the image's light within 0.1 %. What goes beyond the image's edge is lost, less
        // than that here
        TEST_METHOD(theFilterKeepsTheImagesLight)
        {
            for (const auto blades : {0u, 6u, 7u})
            {
                auto point = PointOfLight(static_cast<Float>(1e6));
                const auto before = luminanceOf(point.image);
                const auto binBefore = binSum(point.spectra, 3);
                const auto result = diffractImage(point.image, &point.spectra, ApertureShape(blades), PixelPhase);
                Assert::IsTrue(result.sources >= One<ASizeT>() && result.reach >= ASizeT{100}, L"spread far",
                               LINE_INFO());
                Assert::AreEqual(before, luminanceOf(point.image), before * 1e-3, L"the image's light", LINE_INFO());
                Assert::AreEqual(binBefore, binSum(point.spectra, 3), binBefore * 1e-3, L"a bin's light",
                                 LINE_INFO());
                // and the light is out there: the share beyond 2 pixels, 2 / (pi x) of a round opening's
                const auto beyond = static_cast<double>(color::rgbLuminance(
                    gainedBeyond(point.image, PointOfLight(static_cast<Float>(1e6)).image, 2.5)
                ));
                Assert::IsTrue(beyond > 1e6 * 1e-3 && beyond < 1e6 * 3e-3, L"a few thousandths of it", LINE_INFO());
            }
        }

        // An image whose pixels are about as bright as each other: nothing to see, so nothing done
        TEST_METHOD(anImageWithoutBrightPartsStaysAsItIs)
        {
            HDRImage image(Size2(Side, Side));
            for (auto pixel = Zero<ASizeT>(); pixel < Side * Side; ++pixel)
            {
                const auto grey = static_cast<Float>(0.2) + static_cast<Float>(pixel % Side) / static_cast<Float>(Side);
                image[pixel] = Float4(grey, grey, grey, Zero<Float>());
            }
            const auto before = pixelsOf(image);
            const auto result = diffractImage(image, nullptr, ApertureShape(6), PixelPhase);
            Assert::AreEqual(Zero<ASizeT>(), result.sources, L"no sources", LINE_INFO());
            Assert::AreEqual(0, std::memcmp(before.data(), image.getData(), Side * Side * sizeof(Float4)),
                             L"the same bytes", LINE_INFO());
        }

        // A black image, and one that is no number, stay too
        TEST_METHOD(blackAndBrokenImagesStay)
        {
            HDRImage black(Size2(Side, Side));
            for (auto pixel = Zero<ASizeT>(); pixel < Side * Side; ++pixel)
            {
                black[pixel] = Zero<Float4>();
            }
            Assert::AreEqual(Zero<ASizeT>(), diffractImage(black, nullptr, ApertureShape(), PixelPhase).sources,
                             L"black", LINE_INFO());
            auto point = PointOfLight(static_cast<Float>(1e6));
            point.image[7] = Float4(std::numeric_limits<Float>::quiet_NaN());
            const auto result = diffractImage(point.image, &point.spectra, ApertureShape(), PixelPhase);
            Assert::IsTrue(result.sources >= One<ASizeT>(), L"the point still spreads", LINE_INFO());
            Assert::IsTrue(std::isfinite(static_cast<double>(x(point.image[Middle * Side + Middle + 5]))),
                           L"and nothing else is broken", LINE_INFO());
        }

        // The rays are red at their ends: the light of 755 nm goes 755 / 405 times as far as that of 405 nm
        TEST_METHOD(longWavesSpreadFurther)
        {
            auto point = PointOfLight(static_cast<Float>(1e6));
            (void)diffractImage(point.image, &point.spectra, ApertureShape(6), PixelPhase);
            auto blue = 0.0;
            auto red = 0.0;
            for (auto row = Zero<ASizeT>(); row < Side; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Side; ++column)
                {
                    if (std::hypot(static_cast<double>(column) - Middle, static_cast<double>(row) - Middle) >= 10.5)
                    {
                        blue += static_cast<double>(point.spectra[row * Side + column][0]) - 0.01;
                        red += static_cast<double>(point.spectra[row * Side + column][7]) - 0.01;
                    }
                }
            }
            Assert::AreEqual(755.0 / 405.0, red / blue, 0.02, L"by the wavelength", LINE_INFO());
        }

        // The backlog item's comparison: the image's spectra bin by bin against its X, Y and Z by their mean
        // wavelengths for white light. White light: the same within a few percent; a saturated colour: off, as its
        // light has another wavelength than its X, Y and Z have on average
        TEST_METHOD(whiteLightSpreadsAlikeByBinsAndByXYZ)
        {
            auto red = Zero<Float8>();
            red[5] = One<Float>();
            red[6] = One<Float>();
            for (const auto& [colour, name, tolerance] :
                 {std::tuple{One<Float8>(), "white", 0.05}, {red, "red (630 to 730 nm)", 0.5}})
            {
                const auto untouched = PointOfLight(static_cast<Float>(1e6), colour);
                auto byBins = PointOfLight(static_cast<Float>(1e6), colour);
                auto byXYZ = PointOfLight(static_cast<Float>(1e6), colour);
                (void)diffractImage(byBins.image, &byBins.spectra, ApertureShape(), PixelPhase);
                (void)diffractImage(byXYZ.image, nullptr, ApertureShape(), PixelPhase);
                const auto bins = gainedBeyond(byBins.image, untouched.image, 4.5);
                const auto xyz = gainedBeyond(byXYZ.image, untouched.image, 4.5);
                Logger::WriteMessage(std::format(
                    "{}: beyond 4 pixels by bins ({:.4g}, {:.4g}, {:.4g}), by XYZ ({:.4g}, {:.4g}, {:.4g})\n", name,
                    static_cast<double>(x(bins)), static_cast<double>(y(bins)), static_cast<double>(z(bins)),
                    static_cast<double>(x(xyz)), static_cast<double>(y(xyz)), static_cast<double>(z(xyz))
                ).c_str());
                const auto light = static_cast<double>(color::rgbLuminance(bins));
                Assert::AreEqual(light, static_cast<double>(color::rgbLuminance(xyz)), light * tolerance,
                                 L"the luminance", LINE_INFO());
            }
        }
    };
}
