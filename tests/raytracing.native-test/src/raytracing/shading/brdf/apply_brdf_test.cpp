#include "raytracing_tests.h"

#include <raytracing/shading/brdf/apply_brdf.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

namespace raytracer::test
{
    using namespace spectral;

    // brdf::applyBRDF on a hit with the given surface, lighting and Beer-Lambert fraction
    static Spectrum applyBRDFFormula(const SurfaceShading& surface, const LightShading& lighting,
                                     const Spectrum& fractionTransmitted)
    {
        BRDFParameters parameters;
        parameters.surface = surface;
        parameters.lighting = lighting;
        parameters.fractionTransmitted = fractionTransmitted.data;
        return brdf::applyBRDF(parameters);
    }

    TEST_CLASS (ApplyBRDFTest)
    {
        public
        :
        TEST_METHOD(emittancePassesThrough)
        {
            SurfaceShading surface;
            surface.emittance = Spectrum::constant(static_cast<Float>(0.7));
            LightShading lighting;
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(
                static_cast<Float>(0.7), x1(result.data), static_cast<Float>(1e-6), L"emittance lane 0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.7), x4(result.data), static_cast<Float>(1e-6), L"emittance lane 3", LINE_INFO()
            );
        }

        TEST_METHOD(diffusionScalesAmbient)
        {
            SurfaceShading surface;
            surface.diffusion = Spectrum::constant(Half<Float>());
            LightShading lighting{Spectrum::constant(static_cast<Float>(0.4))};
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(
                static_cast<Float>(0.2), x1(result.data), static_cast<Float>(1e-6), L"0.5 * 0.4 = 0.2", LINE_INFO()
            );
        }

        TEST_METHOD(diffusionHalfProducesHalfOutput)
        {
            const auto halfSurface = SurfaceShading{
                Spectrum::constant(Half<Float>()), {}, {}, {}, {}, {}, {}
            };
            const auto fullSurface = SurfaceShading{
                Spectrum::constant(One<Float>()), {}, {}, {}, {}, {}, {}
            };
            const auto light = LightShading{Spectrum::constant(One<Float>())};

            const auto halfResult = applyBRDFFormula(halfSurface, light, Spectrum::zero());
            const auto fullResult = applyBRDFFormula(fullSurface, light, Spectrum::zero());

            Assert::AreEqual(x1(fullResult.data) * Half<Float>(), x1(halfResult.data), static_cast<Float>(1e-6),
                             L"half diffusion = half output", LINE_INFO());
        }

        TEST_METHOD(reflectedAndTransmittedLightAdd)
        {
            // both carry their Fresnel weights already (the specular lobe's reflectance and what it leaves)
            SurfaceShading surface;
            LightShading lighting;
            lighting.reflected = Spectrum::constant(Half<Float>());
            lighting.transmitted = Spectrum::constant(static_cast<Float>(0.3));
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::constant(One<Float>()));

            Assert::AreEqual(
                static_cast<Float>(0.8), x1(result.data), static_cast<Float>(1e-6), L"0.5 + 0.3", LINE_INFO()
            );
        }

        TEST_METHOD(reflectanceDoesNotScaleTheReflectedLightAgain)
        {
            // the reflectance channel weighs the specular lobe (brdf::SpecularFresnel), which weighed the reflection
            SurfaceShading surface;
            surface.reflectance = Spectrum::constant(Half<Float>());
            LightShading lighting;
            lighting.reflected = Spectrum::constant(static_cast<Float>(0.4));
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(
                static_cast<Float>(0.4), x1(result.data), static_cast<Float>(1e-6), L"reflected as it is", LINE_INFO()
            );
        }

        TEST_METHOD(diffuseLightIsScaledByDiffusionOverPi)
        {
            // Lambert's BRDF diffusion / pi times the irradiance
            SurfaceShading surface;
            surface.diffusion = Spectrum::constant(Half<Float>());
            LightShading lighting;
            lighting.diffuse = Spectrum::constant(static_cast<Float>(0.6));
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(
                static_cast<Float>(0.3) / Pi<Float>(), x1(result.data), static_cast<Float>(1e-6), L"0.5 * 0.6 / pi",
                LINE_INFO()
            );
        }

        TEST_METHOD(whiteSurfaceReflectsTheRadianceAroundIt)
        {
            // radiance 0.7 from the whole hemisphere: the irradiance 0.7 pi as direct light, or 0.7 as ambient light;
            // a white Lambert surface reflects both as radiance 0.7 (white furnace)
            SurfaceShading surface;
            surface.diffusion = Spectrum::constant(One<Float>());
            LightShading direct;
            direct.diffuse = Spectrum::constant(static_cast<Float>(0.7) * Pi<Float>());
            const auto ambient = LightShading{Spectrum::constant(static_cast<Float>(0.7))};

            const auto fromDirect = applyBRDFFormula(surface, direct, Spectrum::zero());
            const auto fromAmbient = applyBRDFFormula(surface, ambient, Spectrum::zero());
            Assert::AreEqual(
                static_cast<Float>(0.7), x1(fromDirect.data), static_cast<Float>(1e-6), L"direct light", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.7), x1(fromAmbient.data), static_cast<Float>(1e-6), L"ambient light", LINE_INFO()
            );
        }

        TEST_METHOD(specularIsAddedUnscaled)
        {
            SurfaceShading surface;
            surface.diffusion = Spectrum::constant(Half<Float>());
            surface.reflectance = Spectrum::constant(Half<Float>());
            LightShading lighting;
            lighting.specular = Spectrum::constant(static_cast<Float>(0.25));
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(
                static_cast<Float>(0.25), x1(result.data), static_cast<Float>(1e-6),
                L"highlights carry their Fresnel already", LINE_INFO()
            );
        }

        TEST_METHOD(fractionTransmittedAbsorbsTransmission)
        {
            SurfaceShading surface;
            LightShading lighting;
            lighting.transmitted = Spectrum::constant(static_cast<Float>(0.8));
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::constant(static_cast<Float>(0.25)));

            Assert::AreEqual(
                static_cast<Float>(0.2), x1(result.data), static_cast<Float>(1e-6), L"0.8 * 0.25 = 0.2", LINE_INFO()
            );
        }

        TEST_METHOD(allZeroProducesZero)
        {
            SurfaceShading surface;
            LightShading lighting;
            const auto result = applyBRDFFormula(surface, lighting, Spectrum::zero());

            Assert::AreEqual(Zero<Float>(), x1(result.data), L"zero lane 0", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(result.data), L"zero lane 3", LINE_INFO());
        }
    };
}
