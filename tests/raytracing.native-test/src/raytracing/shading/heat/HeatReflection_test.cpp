#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/heat/HeatReflection.h>

#include <shading.h>
#include <vectorization.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS (HeatReflectionTest)
    {
        public
        :
        // The index n = k of a metal with the emissivity along its normal, by bisection of the exact reflectance
        static Float8 indexOf(const Float emissivity)
        {
            auto low = One<Float>();
            auto high = static_cast<Float>(10000);
            for (auto step = 0; step < 60; ++step)
            {
                const auto middle = std::sqrt(low * high);
                const auto reflected =
                    x1(shading::conductorReflectance(One<Float8>(), Float8(middle), Float8(middle)));
                (One<Float>() - reflected > emissivity ? low : high) = middle;
            }
            return Float8(low);
        }

        static HeatReflection metalOf(const Float emissivity)
        {
            auto properties = HeatProperties();
            properties.emissivity = emissivity;
            properties.specular = One<Float>();
            properties.metal = true;
            return HeatReflection::of(properties, Zero<Float>());
        }

        static Float curveAt(const HeatReflection& reflection, const Float cosine)
        {
            const auto lobe = brdf::SpecularFresnel::opaque(
                One<Float8>(), Float8(reflection.specular), Float8(reflection.edge)
            );
            return x1(lobe.reflectance(Float4(cosine)));
        }

        TEST_METHOD(metalEmitsMoreToTheSides)
        {
            // as its exact Fresnel reflectance has it, all in all within a tenth. By the direction within a half:
            // F82-tint's term is wider than the exact curve's dip, which lies closer to grazing (at a cosine of 0.3
            // polished silver emits 0.036, the curve 0.052)
            for (const auto emissivity : floatArray({0.02, 0.05, 0.16, 0.5}))
            {
                const auto reflection = metalOf(emissivity);
                const auto index = indexOf(emissivity);
                Assert::IsTrue(reflection.edged, L"a metal's", LINE_INFO());
                Assert::AreEqual(One<Float>() - emissivity, reflection.specular, static_cast<Float>(1e-6));
                Assert::AreEqual(
                    Zero<Float>(), reflection.diffusion, static_cast<Float>(1e-6), L"no diffuse base", LINE_INFO()
                );
                for (const auto cosine : floatArray({1.0, 0.9, 0.7, 0.5, 0.3, 0.2, 1.0 / 7.0}))
                {
                    const auto exact =
                        One<Float>() - x1(shading::conductorReflectance(Float8(cosine), index, index));
                    const auto curve = One<Float>() - curveAt(reflection, cosine);
                    Assert::AreEqual(exact, curve, Half<Float>() * exact, L"by the direction", LINE_INFO());
                }
                // (a tarnished one of 0.5 emits 0.43 there, and in all as much as along the normal)
                const auto toTheSide = One<Float>() - curveAt(reflection, brdf::SpecularFresnel::EdgeCosine);
                Assert::AreEqual(
                    emissivity < Half<Float>(), toTheSide > emissivity, L"more than along the normal", LINE_INFO()
                );

                // the hemisphere's mean, weighed by the cosine: over even steps of the squared cosine
                constexpr auto Steps = 4096;
                auto sum = 0.0;
                for (auto step = 0; step < Steps; ++step)
                {
                    const auto cosine = static_cast<Float>(std::sqrt((step + 0.5) / Steps));
                    sum += 1.0 - x1(shading::conductorReflectance(Float8(cosine), index, index));
                }
                const auto exact = static_cast<Float>(sum / Steps);
                Assert::AreEqual(exact, reflection.emissivity, static_cast<Float>(0.1) * exact, L"in all", LINE_INFO());
                Assert::IsTrue(
                    emissivity >= Half<Float>() || reflection.emissivity > emissivity, L"more in all", LINE_INFO()
                );
            }
        }

        TEST_METHOD(whatIsNoMetalEmitsLessToTheSides)
        {
            // a smooth lobe takes a 21st more of the rest over all directions; without one there is nothing to change
            auto properties = HeatProperties();
            properties.emissivity = static_cast<Float>(0.9);
            const auto matt = HeatReflection::of(properties, Zero<Float>());
            constexpr auto Tolerance = static_cast<Float>(1e-6);
            Assert::AreEqual(properties.emissivity, matt.emissivity, Tolerance, L"matt", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), matt.diffusion, Tolerance, L"the rest", LINE_INFO());

            properties.specular = static_cast<Float>(0.04);
            const auto coated = HeatReflection::of(properties, Zero<Float>());
            Assert::IsFalse(coated.edged, L"Schlick's", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.9 * 20.0 / 21.0), coated.emissivity, Tolerance, L"coated",
                             LINE_INFO());
        }

        TEST_METHOD(emitsWhatTheLobeDoesntReflect)
        {
            // of heat from all directions: the smooth lobe's own mean, also with a part that is a metal
            auto properties = HeatProperties();
            properties.emissivity = static_cast<Float>(0.6);
            properties.specular = static_cast<Float>(0.4);
            for (const auto metalness : floatArray({0.0, 0.3, 1.0}))
            {
                const auto reflection = HeatReflection::of(properties, metalness);
                const auto lobe = brdf::SpecularFresnel::opaque(
                    One<Float8>(), Float8(reflection.specular), Float8(reflection.edge)
                );
                Assert::AreEqual(One<Float>() - x1(lobe.averageAlbedo(Zero<Float>())), reflection.emissivity,
                                 static_cast<Float>(2e-3), L"Kirchhoff", LINE_INFO());
            }
        }

        TEST_METHOD(anEdgeOfItsOwnNeedsAMetalsEmissivity)
        {
            // a mirror and what no index n = k gives keep Schlick's curve
            constexpr auto SchlickTerm = static_cast<Float>(7776.0 / 16807.0);
            constexpr auto Tolerance = static_cast<Float>(1e-6);
            Assert::AreEqual(One<Float>(), HeatReflection::metalEdge(Zero<Float>()), Tolerance, L"mirror", LINE_INFO());
            const auto painted = static_cast<Float>(0.95);
            Assert::AreEqual(One<Float>() - painted + painted * SchlickTerm, HeatReflection::metalEdge(painted),
                             Tolerance, L"painted", LINE_INFO());
        }
    };
}
