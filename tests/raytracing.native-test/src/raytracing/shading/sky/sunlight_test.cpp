#include "raytracing_tests.h"

#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/sky/sky_direction.h>
#include <raytracing/shading/sky/sunlight.h>

#include <memory>

namespace raytracer::test
{
    TEST_CLASS(SunlightTest)
    {
    public:
        // A blackbody of 5772 K as large as the Sun gives 125400 lux outside the air (its real spectrum 133000)
        TEST_METHOD(theSunsLightInTheSkysScale)
        {
            const auto lux = sky::luminanceOf(sky::tabulatedLight(sky::sunlight)) / Pi<Float>()
                * static_cast<Float>(SkyShader::WhiteIlluminance);
            Assert::AreEqual(static_cast<Float>(125400), lux, static_cast<Float>(600), L"its lux", LINE_INFO());
        }

        TEST_METHOD(aSunsLightFollowsItsTemperatureAndSize)
        {
            const auto wavelengths = Float8(Float4(static_cast<Float>(450)), Float4(static_cast<Float>(700)));
            Assert::IsTrue(sky::perSunlightOf(sky::SunKelvin, One<Float>()) == nullptr, L"the Sun's own", LINE_INFO());
            const auto large = sky::perSunlightOf(sky::SunKelvin, static_cast<Float>(3))->at(wavelengths);
            Assert::IsTrue(
                allTrue(abs(large - Float8(static_cast<Float>(9))) < Float8(static_cast<Float>(1e-3))),
                L"by its solid angle", LINE_INFO()
            );
            const auto cool = sky::perSunlightOf(static_cast<Float>(3500), One<Float>())->at(wavelengths);
            Assert::IsTrue(cool[7] < One<Float>() && cool[0] < cool[7], L"dim and red", LINE_INFO());
            const auto hot = sky::perSunlightOf(static_cast<Float>(12000), One<Float>())->at(wavelengths);
            Assert::IsTrue(hot[7] > One<Float>() && hot[0] > hot[7], L"bright and blue", LINE_INFO());
        }

        TEST_METHOD(aLightWithoutAir)
        {
            sky::SkyLight light;
            light.elevation = Half<Float>();
            light.azimuth = One<Float>();
            light.angularRadius = static_cast<Float>(0.02);
            light.uncovered = static_cast<Float>(0.25);
            const auto sun = sky::lightWithoutAir(light, Two<Float>());
            Assert::IsTrue(sun.isDirectional() && sun.showsDisc && !sun.drawnByBackground, L"its disc", LINE_INFO());
            Assert::IsFalse(sun.ofSky, L"no air's", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), dot3(sun.direction, sky::skyDirection(Half<Float>(), One<Float>())),
                static_cast<Float>(1e-6), L"where it stands", LINE_INFO()
            );
            Assert::AreEqual(Half<Float>(), sun.intensity, static_cast<Float>(1e-6), L"three quarters hidden",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), sun.discShown, L"the rest of its disc", LINE_INFO());
            light.isBody = true;
            const auto moon = sky::lightWithoutAir(light, One<Float>());
            Assert::IsTrue(!moon.showsDisc && moon.drawnByBackground, L"drawn with its phase", LINE_INFO());
        }
    };
}
