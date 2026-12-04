#include "raytracing_tests.h"
#include "raytracing/shading/color/primaries.h"

namespace raytracer::test
{
    using namespace raytracer::color;

    static constexpr auto D65_x = static_cast<Float>(0.3127);
    static constexpr auto D65_y = static_cast<Float>(0.3290);
    static constexpr auto D50_x = static_cast<Float>(0.3457);
    static constexpr auto D50_y = static_cast<Float>(0.3585);

    TEST_CLASS(PrimariesTest)
    {
    public:
        TEST_METHOD(sRGBToXYZRoundTrip)
        {
            const auto rgb = Float4{Half<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.8), Zero<Float>()};
            const auto xyz = sRGBLinearToXYZ() * rgb;
            const auto recovered = XYZToSRGBLinear() * xyz;

            Assert::AreEqual(x(rgb), x(recovered), static_cast<Float>(1e-5), L"R round-trip", LINE_INFO());
            Assert::AreEqual(y(rgb), y(recovered), static_cast<Float>(1e-5), L"G round-trip", LINE_INFO());
            Assert::AreEqual(z(rgb), z(recovered), static_cast<Float>(1e-5), L"B round-trip", LINE_INFO());
        }

        TEST_METHOD(Rec2020ToXYZRoundTrip)
        {
            const auto rgb =
                Float4{static_cast<Float>(0.6), static_cast<Float>(0.1), static_cast<Float>(0.9), Zero<Float>()};
            const auto xyz = Rec2020LinearToXYZ() * rgb;
            const auto recovered = XYZToRec2020Linear() * xyz;

            Assert::AreEqual(x(rgb), x(recovered), static_cast<Float>(1e-5), L"R round-trip", LINE_INFO());
            Assert::AreEqual(y(rgb), y(recovered), static_cast<Float>(1e-5), L"G round-trip", LINE_INFO());
            Assert::AreEqual(z(rgb), z(recovered), static_cast<Float>(1e-5), L"B round-trip", LINE_INFO());
        }

        TEST_METHOD(sRGBWhitePointMapsToD65Luminance)
        {
            const auto white = zeroW(One<Float4>());
            const auto xyz = sRGBLinearToXYZ() * white;

            Assert::AreEqual(One<Float>(), y(xyz), static_cast<Float>(1e-4), L"Y luminance for white", LINE_INFO());
        }

        TEST_METHOD(chromaticAdaptationD65ToD50RoundTrip)
        {
            const auto d65ToD50 = chromaticAdaptation(D65_x, D65_y, D50_x, D50_y);
            const auto d50ToD65 = chromaticAdaptation(D50_x, D50_y, D65_x, D65_y);
            const auto roundTrip = d50ToD65 * d65ToD50;

            const auto testXYZ = Float4{Half<Float>(), static_cast<Float>(0.6), static_cast<Float>(0.7), Zero<Float>()};
            const auto result = roundTrip * testXYZ;

            Assert::AreEqual(x(testXYZ), x(result), static_cast<Float>(1e-4), L"X idempotent", LINE_INFO());
            Assert::AreEqual(y(testXYZ), y(result), static_cast<Float>(1e-4), L"Y idempotent", LINE_INFO());
            Assert::AreEqual(z(testXYZ), z(result), static_cast<Float>(1e-4), L"Z idempotent", LINE_INFO());
        }

        TEST_METHOD(chromaticAdaptationIdentityWhenSameWhitePoint)
        {
            const auto identity = chromaticAdaptation(D65_x, D65_y, D65_x, D65_y);
            const auto testXYZ = Float4{static_cast<Float>(0.3), Half<Float>(), static_cast<Float>(0.8), Zero<Float>()};
            const auto result = identity * testXYZ;

            Assert::AreEqual(x(testXYZ), x(result), static_cast<Float>(1e-5), L"X unchanged", LINE_INFO());
            Assert::AreEqual(y(testXYZ), y(result), static_cast<Float>(1e-5), L"Y unchanged", LINE_INFO());
            Assert::AreEqual(z(testXYZ), z(result), static_cast<Float>(1e-5), L"Z unchanged", LINE_INFO());
        }

        TEST_METHOD(wComponentUntouchedByColorSpaceTransform)
        {
            const auto rgb = Float4{Half<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.8), Zero<Float>()};
            const auto xyz = sRGBLinearToXYZ() * rgb;

            Assert::AreEqual(Zero<Float>(), w(xyz), static_cast<Float>(1e-7), L"W must stay zero", LINE_INFO());
        }
    };
}
