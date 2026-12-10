#include "raytracing_tests.h"
#include "raytracing/shading/spectral/spectrum.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (SpectrumTest)
    {
        public
        :
        TEST_METHOD(zeroFactoryAllLanesZero)
        {
            const auto s = Spectrum::zero();
            Assert::AreEqual(Zero<Float>(), x1(s.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(s.data), L"lane 3", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x7(s.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(constantFactoryAllLanesEqual)
        {
            const auto s = Spectrum::constant(One<Float>());
            Assert::AreEqual(One<Float>(), x1(s.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(One<Float>(), x5(s.data), L"lane 4", LINE_INFO());
            Assert::AreEqual(One<Float>(), x7(s.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(additionElementwise)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = Spectrum::constant(static_cast<Float>(3));
            const auto c = a + b;

            Assert::AreEqual(static_cast<Float>(5), x1(c.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(5), x7(c.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(subtractionElementwise)
        {
            const auto a = Spectrum::constant(static_cast<Float>(5));
            const auto b = Spectrum::constant(Two<Float>());
            const auto c = a - b;

            Assert::AreEqual(static_cast<Float>(3), x1(c.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), x7(c.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(multiplicationElementwise)
        {
            const auto a = Spectrum::constant(static_cast<Float>(3));
            const auto b = Spectrum::constant(static_cast<Float>(4));
            const auto c = a * b;

            Assert::AreEqual(static_cast<Float>(12), x1(c.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(12), x7(c.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(scalarMultiplication)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = a * static_cast<Float>(3);
            const auto c = static_cast<Float>(3) * a;

            Assert::AreEqual(static_cast<Float>(6), x1(b.data), L"spectrum * scalar", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(6), x1(c.data), L"scalar * spectrum", LINE_INFO());
        }

        TEST_METHOD(compoundAddAssign)
        {
            auto a = Spectrum::constant(One<Float>());
            const auto b = Spectrum::constant(Two<Float>());
            a += b;

            Assert::AreEqual(static_cast<Float>(3), x1(a.data), L"lane 0", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), x7(a.data), L"lane 6", LINE_INFO());
        }

        TEST_METHOD(compoundMulAssign)
        {
            auto a = Spectrum::constant(static_cast<Float>(3));
            const auto b = Spectrum::constant(static_cast<Float>(4));
            a *= b;

            Assert::AreEqual(static_cast<Float>(12), x1(a.data), L"lane 0", LINE_INFO());
        }

        TEST_METHOD(compoundScalarMulAssign)
        {
            auto a = Spectrum::constant(static_cast<Float>(3));
            a *= Two<Float>();

            Assert::AreEqual(static_cast<Float>(6), x1(a.data), L"lane 0", LINE_INFO());
        }

        TEST_METHOD(limitPeakScalesBrightSpectraDownKeepingTheirColour)
        {
            const Spectrum bright{Float8(
                static_cast<Float>(8), static_cast<Float>(4), Two<Float>(), One<Float>(), Zero<Float>(), Half<Float>(),
                static_cast<Float>(6), static_cast<Float>(3)
            )};

            const auto limited = limitPeak(bright, Two<Float>());

            Assert::AreEqual(
                Two<Float>(), spectralMax(limited), static_cast<Float>(1e-6), L"the peak is the limit", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), x2(limited.data), static_cast<Float>(1e-6), L"every lane scaled by 1/4", LINE_INFO()
            );
            Assert::AreEqual(
                OneHalf<Float>(), x7(limited.data), static_cast<Float>(1e-6), L"every lane scaled by 1/4", LINE_INFO()
            );
        }

        TEST_METHOD(limitPeakLeavesDimSpectraAndAZeroLimitAlone)
        {
            const Spectrum dim{Float8(
                Half<Float>(), One<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>(),
                Zero<Float>(), OneHalf<Float>()
            )};

            Assert::AreEqual(One<Float>(), x2(limitPeak(dim, Two<Float>()).data), L"below the limit", LINE_INFO());
            Assert::AreEqual(OneHalf<Float>(), x8(limitPeak(dim, Zero<Float>()).data), L"0: no limit", LINE_INFO());
            Assert::AreEqual(OneHalf<Float>(), x8(limitPeak(dim, OneHalf<Float>()).data), L"at the limit", LINE_INFO());
        }

        // Weighed, a lane may peak higher by the inverse of its weight; weights of 1 limit as the plain clamp does
        TEST_METHOD(limitPeakWeighsTheLanes)
        {
            const Spectrum line{Float8(
                Zero<Float>(), Zero<Float>(), Zero<Float>(), static_cast<Float>(6), Zero<Float>(), Zero<Float>(),
                Zero<Float>(), Zero<Float>()
            )};
            const Spectrum weights{Float8(
                One<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.25), One<Float>(), One<Float>(),
                One<Float>(), One<Float>()
            )};
            Assert::AreEqual(
                static_cast<Float>(6), x4(limitPeak(line, weights, Two<Float>()).data), L"within 2 / 0.25",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(4), x4(limitPeak(line, weights, One<Float>()).data), static_cast<Float>(1e-6),
                L"limited to 1 / 0.25", LINE_INFO()
            );
            const Spectrum white{Float8(static_cast<Float>(3))};
            Assert::AreEqual(
                Two<Float>(), x1(limitPeak(white, weights, Two<Float>()).data), static_cast<Float>(1e-6),
                L"white by its other lanes", LINE_INFO()
            );
            const Spectrum bright{Float8(
                static_cast<Float>(8), static_cast<Float>(4), Two<Float>(), One<Float>(), Zero<Float>(), Half<Float>(),
                static_cast<Float>(6), static_cast<Float>(3)
            )};
            const auto plain = limitPeak(bright, Two<Float>());
            const auto weighed = limitPeak(bright, Spectrum{One<Float8>()}, Two<Float>());
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(plain.data[lane], weighed.data[lane], L"weights of 1", LINE_INFO());
            }
        }

        TEST_METHOD(shiftWavelengthsInterpolatesBetweenNeighbouringLanes)
        {
            const Spectrum ramp{Float8(
                Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(8)
            )};

            const auto up = shiftWavelengths(ramp, static_cast<Float>(0.25));
            Assert::AreEqual(
                static_cast<Float>(0.25), x1(up.data), static_cast<Float>(1e-6), L"up: lane 0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(6.5), x7(up.data), static_cast<Float>(1e-6), L"up: lane 6", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(8), x8(up.data), static_cast<Float>(1e-6), L"up: the last lane holds", LINE_INFO()
            );
            const auto down = shiftWavelengths(ramp, -Half<Float>());
            Assert::AreEqual(
                Zero<Float>(), x1(down.data), static_cast<Float>(1e-6), L"down: the first lane holds", LINE_INFO()
            );
            Assert::AreEqual(OneHalf<Float>(), x3(down.data), static_cast<Float>(1e-6), L"down: lane 2", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(7), x8(down.data), static_cast<Float>(1e-6), L"down: lane 7", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), x4(shiftWavelengths(ramp, Zero<Float>()).data), L"no shift", LINE_INFO()
            );
        }

        TEST_METHOD(monochromaticHitsHeroBin)
        {
            const auto s = monochromatic(static_cast<Float>(500), static_cast<Float>(500), One<Float>());
            Assert::AreEqual(One<Float>(), x1(s.data), L"lane 0: hero wavelength matches", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(s.data), L"lane 3: different wavelength", LINE_INFO());
        }

        TEST_METHOD(monochromaticZeroOutsideRange)
        {
            const auto s = monochromatic(static_cast<Float>(380), static_cast<Float>(380), static_cast<Float>(5));
            Assert::AreEqual(static_cast<Float>(5), x1(s.data), L"lane 0: 380 matches", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x2(s.data), L"lane 1: other wavelength", LINE_INFO());
        }

        TEST_METHOD(distributivityHolds)
        {
            const auto a = Spectrum::constant(Two<Float>());

            const auto lhs = a * static_cast<Float>(5);
            const auto rhs = a * Two<Float>() + a * static_cast<Float>(3);

            Assert::AreEqual(
                x1(lhs.data), x1(rhs.data), static_cast<Float>(1e-5), L"distributivity lane 0", LINE_INFO()
            );
            Assert::AreEqual(
                x7(lhs.data), x7(rhs.data), static_cast<Float>(1e-5), L"distributivity lane 6", LINE_INFO()
            );
        }

        TEST_METHOD(additionCommutative)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = Spectrum::constant(static_cast<Float>(3));
            const auto ab = a + b;
            const auto ba = b + a;
            Assert::AreEqual(x1(ab.data), x1(ba.data), static_cast<Float>(1e-6), L"a+b == b+a lane 0", LINE_INFO());
            Assert::AreEqual(x7(ab.data), x7(ba.data), static_cast<Float>(1e-6), L"a+b == b+a lane 6", LINE_INFO());
        }

        TEST_METHOD(multiplicationCommutative)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = Spectrum::constant(static_cast<Float>(3));
            const auto ab = a * b;
            const auto ba = b * a;
            Assert::AreEqual(x1(ab.data), x1(ba.data), static_cast<Float>(1e-6), L"a*b == b*a lane 0", LINE_INFO());
            Assert::AreEqual(x7(ab.data), x7(ba.data), static_cast<Float>(1e-6), L"a*b == b*a lane 6", LINE_INFO());
        }

        TEST_METHOD(zeroIsAdditiveIdentity)
        {
            const auto a = Spectrum::constant(static_cast<Float>(7));
            const auto z = Spectrum::zero();
            const auto result = a + z;
            Assert::AreEqual(
                static_cast<Float>(7), x1(result.data), static_cast<Float>(1e-6), L"a+0 == a lane 0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(7), x7(result.data), static_cast<Float>(1e-6), L"a+0 == a lane 6", LINE_INFO()
            );
        }

        TEST_METHOD(oneIsMultiplicativeIdentity)
        {
            const auto a = Spectrum::constant(static_cast<Float>(7));
            const auto result = a * One<Float>();
            Assert::AreEqual(
                static_cast<Float>(7), x1(result.data), static_cast<Float>(1e-6), L"a*1 == a lane 0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(7), x7(result.data), static_cast<Float>(1e-6), L"a*1 == a lane 6", LINE_INFO()
            );
        }

        TEST_METHOD(zeroScalarAnnihilates)
        {
            const auto a = Spectrum::constant(static_cast<Float>(7));
            const auto result = a * Zero<Float>();
            Assert::AreEqual(Zero<Float>(), x1(result.data), L"a*0 == 0 lane 0", LINE_INFO());
        }

        TEST_METHOD(monochromaticWrappedWavelength)
        {
            const auto s = monochromatic(static_cast<Float>(740), static_cast<Float>(740), Two<Float>());
            Assert::AreEqual(Two<Float>(), x1(s.data), L"lane 0: hero matches", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(s.data), L"lane 3: different wavelength", LINE_INFO());
        }

        TEST_METHOD(monochromaticBinEdgeBehavior)
        {
            const Float halfBin = DELTA_LAMBDA * Half<Float>();
            const auto inside =
                monochromatic(static_cast<Float>(500), static_cast<Float>(500) + halfBin - One<Float>(), One<Float>());
            Assert::AreEqual(One<Float>(), x1(inside.data), L"within halfBin of hero", LINE_INFO());

            const auto outside =
                monochromatic(static_cast<Float>(500), static_cast<Float>(500) + halfBin + One<Float>(), One<Float>());
            Assert::AreEqual(Zero<Float>(), x1(outside.data), L"outside halfBin of hero", LINE_INFO());
        }

        // Lane 7 used to carry heroLambda metadata; it now holds a real spectral sample.
        // Verify it participates in arithmetic like every other lane.
        TEST_METHOD(lane7ParticipatesInAddition)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = Spectrum::constant(static_cast<Float>(3));
            const auto c = a + b;
            Assert::AreEqual(static_cast<Float>(5), x8(c.data), L"lane 7 sums normally", LINE_INFO());
        }

        TEST_METHOD(lane7ParticipatesInMultiplication)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = Spectrum::constant(static_cast<Float>(3));
            const auto c = a * b;
            Assert::AreEqual(static_cast<Float>(6), x8(c.data), L"lane 7 multiplies normally", LINE_INFO());
        }

        TEST_METHOD(lane7ParticipatesInUnaryNegation)
        {
            const auto a = Spectrum::constant(static_cast<Float>(4));
            const auto neg = -a;
            Assert::AreEqual(static_cast<Float>(-4), x8(neg.data), L"lane 7 negates normally", LINE_INFO());
        }

        TEST_METHOD(lane7ParticipatesInScalarMul)
        {
            const auto a = Spectrum::constant(Two<Float>());
            const auto b = a * static_cast<Float>(3);
            Assert::AreEqual(static_cast<Float>(6), x8(b.data), L"lane 7 scales normally", LINE_INFO());
        }

        TEST_METHOD(spectralMaxConsidersLane7)
        {
            // Spectrum where lane 7 is the maximum among 8 lanes.
            auto s = Spectrum::zero();
            s.data[7] = static_cast<Float>(10);
            Assert::AreEqual(static_cast<Float>(10), spectralMax(s), L"max sees lane 7", LINE_INFO());
        }

        TEST_METHOD(monochromaticPlacesEnergyInLane7AtMatchingWavelength)
        {
            // wavelengthsAt(380) lane 7 = 380 + 7*Δλ = 730nm. Targeting 730 lights lane 7.
            const auto s = monochromatic(
                static_cast<Float>(380), static_cast<Float>(380) + DELTA_LAMBDA * static_cast<Float>(7), One<Float>()
            );
            Assert::AreEqual(One<Float>(), x8(s.data), L"lane 7 receives intensity", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x1(s.data), L"lane 0 stays zero", LINE_INFO());
        }
    };
}
