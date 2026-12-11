#include "scenemodel_tests.h"

#include <array>

namespace scenemodel::test
{
    namespace
    {
        // The shape's value at one wavelength
        [[nodiscard]] Float valueAt(const SpectrumShape& shape, const Float wavelength) noexcept
        {
            return shape.at(Float8(wavelength))[0];
        }
    }

    TEST_CLASS (SpectrumShapeTest)
    {
        public
        :
        // Bands summed: each its height at its peak, half of it half its width away; 1 without bands
        TEST_METHOD(bandsAreGaussiansSummed)
        {
            const auto tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(One<Float>(), valueAt(SpectrumShape{}, static_cast<Float>(400)), L"flat", LINE_INFO());

            SpectrumShape shape;
            shape.bands.push_back({static_cast<Float>(450), static_cast<Float>(20), static_cast<Float>(0.8)});
            Assert::AreEqual(static_cast<Float>(0.8), valueAt(shape, static_cast<Float>(450)), tolerance, L"its peak",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), valueAt(shape, static_cast<Float>(460)), tolerance,
                             L"half its width away", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), valueAt(shape, static_cast<Float>(440)), tolerance,
                             L"on both sides", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), valueAt(shape, static_cast<Float>(650)), tolerance, L"far away",
                             LINE_INFO());

            shape.bands.push_back({static_cast<Float>(620), One<Float>(), Half<Float>()});
            Assert::AreEqual(Half<Float>(), valueAt(shape, static_cast<Float>(620)), tolerance, L"a second band",
                             LINE_INFO());
            // narrower than the least width: as wide as that
            Assert::AreEqual(static_cast<Float>(0.25), valueAt(shape, static_cast<Float>(621)), tolerance,
                             L"at least 2 nm wide", LINE_INFO());
        }

        // An edge: halfway at its wavelength, a tenth and nine tenths of the step half its width to either side; a
        // sharp step without a width; edges multiply (a band-pass filter)
        TEST_METHOD(edgesAreLogisticStepsMultiplied)
        {
            const auto tolerance = static_cast<Float>(1e-5);
            SpectrumShape cutOn;
            cutOn.edges.push_back({static_cast<Float>(500), static_cast<Float>(20), static_cast<Float>(0.1),
                                   static_cast<Float>(0.9)});
            Assert::AreEqual(Half<Float>(), valueAt(cutOn, static_cast<Float>(500)), tolerance, L"halfway",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.18), valueAt(cutOn, static_cast<Float>(490)), tolerance,
                             L"a tenth of the step", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.82), valueAt(cutOn, static_cast<Float>(510)), tolerance,
                             L"nine tenths of the step", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9), valueAt(cutOn, static_cast<Float>(700)), tolerance, L"above it",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), valueAt(cutOn, static_cast<Float>(380)), tolerance, L"below it",
                             LINE_INFO());

            SpectrumShape sharp;
            sharp.edges.push_back({static_cast<Float>(500), Zero<Float>(), One<Float>(), Zero<Float>()});
            Assert::AreEqual(One<Float>(), valueAt(sharp, static_cast<Float>(499.5)), L"below a cut-off", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), valueAt(sharp, static_cast<Float>(500)), L"at it", LINE_INFO());

            SpectrumShape bandPass;
            bandPass.edges.push_back({static_cast<Float>(450), static_cast<Float>(10)});
            bandPass.edges.push_back({static_cast<Float>(550), static_cast<Float>(10), One<Float>(), Zero<Float>()});
            Assert::AreEqual(One<Float>(), valueAt(bandPass, static_cast<Float>(500)), static_cast<Float>(1e-4),
                             L"between them", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), valueAt(bandPass, static_cast<Float>(400)), static_cast<Float>(1e-4),
                             L"before them", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), valueAt(bandPass, static_cast<Float>(600)), static_cast<Float>(1e-4),
                             L"after them", LINE_INFO());

            // a band through an edge: the product
            bandPass.bands.push_back({static_cast<Float>(450), static_cast<Float>(30), Two<Float>()});
            Assert::AreEqual(One<Float>(), valueAt(bandPass, static_cast<Float>(450)), tolerance, L"times the edge",
                             LINE_INFO());
        }

        TEST_METHOD(equalByAllMembers)
        {
            SpectrumShape shape;
            shape.bands.emplace_back();
            shape.edges.emplace_back();
            auto other = shape;
            Assert::IsTrue(other == shape, L"a copy", LINE_INFO());
            for (auto member = 0; member < 7; ++member)
            {
                other = shape;
                auto& band = other.bands.front();
                auto& edge = other.edges.front();
                const std::array changed{&band.peak, &band.width, &band.height, &edge.wavelength, &edge.width,
                                         &edge.below, &edge.above};
                *changed[static_cast<ASizeT>(member)] += One<Float>();
                Assert::IsFalse(other == shape, L"a member", LINE_INFO());
            }
            other = shape;
            other.bands.emplace_back();
            Assert::IsFalse(other == shape, L"a band more", LINE_INFO());
        }
    };
}
