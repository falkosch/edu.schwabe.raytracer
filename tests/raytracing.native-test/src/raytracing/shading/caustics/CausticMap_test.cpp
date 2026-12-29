#include "raytracing_tests.h"

#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/caustics/CausticMap.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <shading.h>

#include <memory>

namespace raytracer::test
{
    using namespace shading;

    TEST_CLASS(CausticMapTest)
    {
        // Photons of one light spread evenly over the half x < 0 of the square from -1 to 1 in y = 0, from above
        [[nodiscard]] static CausticPhotonTree::Photons halfLit(const ASizeT count)
        {
            auto photons = CausticPhotonTree::Photons(count);
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                const auto place = sequencePoint2D(Zero<UInt_32>(), i);
                auto& photon = photons[i];
                photon.position = Float4(
                    x(place) - One<Float>(), Zero<Float>(), Two<Float>() * y(place) - One<Float>(), One<Float>()
                );
                photon.normal = OneY<Float4>();
                photon.direction = -OneY<Float4>();
                photon.heroLambda = spectral::LAMBDA_MIN + Half<Float>() * spectral::DELTA_LAMBDA;
                photon.flux.data = spectral::SpectralVector(Two<Float>() / static_cast<Float>(count));
                photon.light = Zero<UInt_32>();
                photon.wavelengths = static_cast<UInt_32>(spectral::SPECTRAL_SAMPLES);
            }
            return photons;
        }

        [[nodiscard]] static bool squareBelow(const Float4& from, const Float4& direction, const Float reach)
        {
            const auto outside = abs(from) > One<Float4>();
            const auto reaches = y(from) >= Zero<Float>() && y(from) + y(direction) * reach <= Zero<Float>();
            return reaches && !x(outside) && !z(outside);
        }

        // How far the light of the lit half blurs into the dark one: its light there per the lit half's per area
        [[nodiscard]] static double blurOf(const ASizeT count)
        {
            auto scene = Scene();
            auto light = std::make_unique<LightInfo>();
            light->emittance = One<RGBS>();
            scene.getLights().push_back(std::move(light));
            const auto context =
                scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::DELTA_LAMBDA);
            const auto eye = Float4(Zero<Float>(), static_cast<Float>(5), Zero<Float>(), One<Float>());
            const auto map = CausticMap(halfLit(count), eye, static_cast<Float>(1e-5), squareBelow);
            const auto lightAt = [&map, &context](const double x, const double z)
            {
                const auto point = Float4(static_cast<Float>(x), Zero<Float>(), static_cast<Float>(z), One<Float>());
                return static_cast<double>(
                    horizontalSum(map.lightAt(context, point, OneY<Float4>(), false).irradiance.data)
                );
            };
            constexpr auto Across = 200;
            constexpr auto Along = 32;
            constexpr auto Reach = 0.2;
            auto dark = 0.0;
            auto lit = 0.0;
            for (auto row = 0; row < Along; ++row)
            {
                const auto z = 0.6 * (2.0 * (row + 0.5) / Along - 1.0);
                for (auto column = 0; column < Across; ++column)
                {
                    dark += lightAt(Reach * (column + 0.5) / Across, z);
                }
                lit += lightAt(-0.5, z);
            }
            return dark * Reach / Across / lit;
        }

    public:
        TEST_METHOD(morePhotonsMakeSharperCaustics)
        {
            // from the number on where a disc's neighbours stay the same, four times the photons halve the blur, and
            // 64 times an eighth of it (with neighbours that grew on with the number: 0.68 and 0.33)
            const auto some = blurOf(65536);
            const auto more = blurOf(262144);
            const auto many = blurOf(4194304);
            Assert::AreEqual(0.5, more / some, 0.05, L"four times as many", LINE_INFO());
            Assert::AreEqual(0.125, many / some, 0.02, L"64 times as many", LINE_INFO());
        }
    };
}
