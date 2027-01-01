#include "raytracing_tests.h"

#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/RayMedia.h>
#include <raytracing/shading/SurfaceShading.h>

namespace raytracer::test
{
    TEST_CLASS(RayMediaTest)
    {
        static Float real(const double value)
        {
            return static_cast<Float>(value);
        }

        // A clear dielectric's surface of the index against air
        static SurfaceShading surfaceOf(const Float index)
        {
            auto surface = SurfaceShading();
            surface.refractionEta = RefractionIndices::refractionEta(One<Float>(), index);
            surface.transmittance = spectral::Spectrum{spectral::SpectralVector(index)};
            return surface;
        }

        static void assertNear(const double expected, const Float actual, const wchar_t* const message)
        {
            Assert::AreEqual(expected, static_cast<double>(actual), 1e-6, message, LINE_INFO());
        }

    public:
        TEST_METHOD(airHoldsNothing)
        {
            const auto media = RayMedia();
            Assert::IsTrue(media.empty(), L"empty", LINE_INFO());
            Assert::IsTrue(media.innermost() == nullptr, L"no medium", LINE_INFO());
            Assert::IsFalse(media.holds(7), L"no object", LINE_INFO());
            // (an id of 0 is none: the lanes without an object)
            Assert::IsTrue(allTrue(*media.ids() == Zero<Size4>()), L"no ids", LINE_INFO());
        }

        TEST_METHOD(theLastEnteredIsTheInnermost)
        {
            auto media = RayMedia();
            const auto water = surfaceOf(real(1.33));
            media.enter(RayMedium::of(11, water, nullptr));
            // glass in the water: its surface as the ray meets it, against the water
            auto glass = surfaceOf(real(1.5));
            Assert::IsTrue(media.meet(12, glass), L"the glass is entered", LINE_INFO());
            assertNear(1.33 / 1.5, x(glass.refractionEta), L"into the glass");
            assertNear(1.5 / 1.33, y(glass.refractionEta), L"out of it");
            assertNear(1.33, z(glass.refractionEta), L"the index around");
            assertNear(1.5, w(glass.refractionEta), L"its own");
            media.enter(RayMedium::of(12, glass, media.innermost()));
            Assert::IsTrue(media.holds(11) && media.holds(12), L"inside both", LINE_INFO());
            assertNear(1.5, media.innermost()->index, L"the glass's index against air");
            assertNear(1.5, media.innermost()->absorptionLengths[0], L"what it absorbs");

            // its back face: out into the water again
            auto exit = surfaceOf(real(1.5));
            Assert::IsFalse(media.meet(12, exit), L"the glass is left", LINE_INFO());
            assertNear(1.5 / 1.33, y(exit.refractionEta), L"against the water");
            media.leave(12);
            Assert::IsFalse(media.holds(12), L"outside the glass", LINE_INFO());
            assertNear(1.33, media.innermost()->index, L"in the water");

            // and the water's own surface against air, as it is
            auto surface = surfaceOf(real(1.33));
            Assert::IsFalse(media.meet(11, surface), L"the water is left", LINE_INFO());
            assertNear(1.33, y(surface.refractionEta), L"against air");
            media.leave(11);
            Assert::IsTrue(media.empty(), L"in air", LINE_INFO());
        }

        TEST_METHOD(anOverlappingObjectsExitWithinTheOtherIsNoSurface)
        {
            // two solids that overlap: the ray enters the first, then the second, and leaves the first inside the
            // second, whose medium goes on
            auto media = RayMedia();
            media.enter(RayMedium::of(1, surfaceOf(real(1.5)), nullptr));
            auto second = surfaceOf(real(1.33));
            Assert::IsTrue(media.meet(2, second), L"entered", LINE_INFO());
            media.enter(RayMedium::of(2, second, media.innermost()));
            auto exit = surfaceOf(real(1.5));
            Assert::IsFalse(media.meet(1, exit), L"left", LINE_INFO());
            assertNear(1.0, x(exit.refractionEta), L"no interface");
            assertNear(1.0, y(exit.refractionEta), L"either way");
            media.leave(1);
            assertNear(1.33, media.innermost()->index, L"the second's medium");
            Assert::IsFalse(media.holds(1), L"outside the first", LINE_INFO());
        }

        TEST_METHOD(aDispersiveMediumAroundMakesTheInterfaceDispersive)
        {
            auto flint = surfaceOf(real(1.6));
            flint.dispersive = true;
            flint.refractionIndices = spectral::SpectralVector(
                real(1.6), real(1.61), real(1.62), real(1.63), real(1.64), real(1.65), real(1.66), real(1.67)
            );
            auto media = RayMedia();
            media.enter(RayMedium::of(1, flint, nullptr));
            auto bubble = surfaceOf(One<Float>());
            Assert::IsTrue(media.meet(2, bubble), L"entered", LINE_INFO());
            Assert::IsTrue(bubble.dispersive, L"by the glass around", LINE_INFO());
            assertNear(1.0 / 1.6, bubble.refractionIndices[0], L"the first lane");
            assertNear(1.0 / 1.67, bubble.refractionIndices[7], L"the last lane");
        }

        TEST_METHOD(beyondItsCapacityTheRayStaysInTheLast)
        {
            auto media = RayMedia();
            for (auto id = One<ASizeT>(); id <= RayMedia::Capacity + One<ASizeT>(); ++id)
            {
                media.enter(RayMedium::of(id, surfaceOf(One<Float>() + static_cast<Float>(id)), nullptr));
            }
            Assert::IsTrue(media.holds(RayMedia::Capacity), L"the last that fits", LINE_INFO());
            Assert::IsFalse(media.holds(RayMedia::Capacity + One<ASizeT>()), L"one more", LINE_INFO());
            assertNear(1.0 + static_cast<double>(RayMedia::Capacity), media.innermost()->index, L"its medium");
        }
    };
}
