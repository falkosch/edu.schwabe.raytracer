#include "raytracing_tests.h"

#include <raytracing/shading/spectral/lamp_spectrum.h>

#include <vectorization.h>

#include <tuple>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS(LampSpectrumTest)
    {
    public:
        // Each lamp's chromaticity as its spectrum's exact integral against the CIE 1931 colour matching functions
        // gives it (1 nm, 360 to 830 nm; the raytracer integrates 380 to 780 nm with its own table: within 0.003)
        TEST_METHOD(lampsHaveTheirChromaticities)
        {
            const std::tuple<Lamp, double, double, const wchar_t*> lamps[]{
                {Lamp::Sodium, 0.5698, 0.4284, L"sodium: orange"},
                {Lamp::Mercury, 0.2349, 0.2300, L"mercury: blue"},
                {Lamp::Neon, 0.598, 0.400, L"neon: orange-red"},
                {Lamp::F2, 0.3721, 0.3753, L"F2"},
                {Lamp::F11, 0.3805, 0.3771, L"F11"},
                {Lamp::FL3_1, 0.4407, 0.4035, L"FL3.1"},
                {Lamp::HP1, 0.5328, 0.4152, L"HP1"},
                {Lamp::HP3, 0.4301, 0.4075, L"HP3"},
                {Lamp::LED_B3, 0.3757, 0.3724, L"LED-B3"},
                {Lamp::LED_RGB1, 0.4558, 0.4211, L"LED-RGB1"},
            };
            for (const auto& [lamp, expectedX, expectedY, name] : lamps)
            {
                const auto xyz = lampSpectrum(lamp)->xyz();
                const auto sum = x(xyz) + y(xyz) + z(xyz);
                Assert::AreEqual(
                    static_cast<Float>(expectedX), x(xyz) / sum, static_cast<Float>(3e-3), name, LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(expectedY), y(xyz) / sum, static_cast<Float>(3e-3), name, LINE_INFO()
                );
                Assert::AreEqual(One<Float>(), y(xyz), static_cast<Float>(1e-4), name, LINE_INFO());
            }
        }

        // Built once: the lights of one lamp share it
        TEST_METHOD(lampsAreShared)
        {
            Assert::IsTrue(lampSpectrum(Lamp::F11) == lampSpectrum(Lamp::F11), L"the same", LINE_INFO());
            Assert::IsTrue(lampSpectrum(Lamp::F11) != lampSpectrum(Lamp::F12), L"another", LINE_INFO());
        }
    };
}
