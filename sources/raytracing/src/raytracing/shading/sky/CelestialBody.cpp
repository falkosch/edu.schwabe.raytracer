#include "raytracing/shading/sky/CelestialBody.h"
#include "../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/sky/sunlight.h"

#include <shading/sampling.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::sky
{
    namespace
    {
        // A table of constants as lanes
        [[nodiscard]] Float8 lanesOf(const Float_64 (&values)[Float8::SIZE]) noexcept
        {
            alignas(YMM_ALIGNMENT) const auto lanes = floatArray(values);
            return Float8(lanes.data());
        }

        // The noise's sizes (wisps per radius of the ball), how much each counts and where it lies in the noise. Rock:
        // the plains in the lower half, lighter and darker ground in the upper
        const auto RockFrequencies = lanesOf({1.1, 2.3, 4.7, 9.7, 3.1, 9.1, 27, 81});
        const auto RockWeights = lanesOf({0.7, 0.35, 0.18, 0.09, 0.3, 0.3, 0.3, 0.3});
        // Gas: the whirls that shift the bands north and south, and the bands over the height above the equator
        const auto WhirlFrequencies = lanesOf({1.3, 2.9, 6.1, 13, 27, 55, 111, 223});
        const auto WhirlWeights = lanesOf({0.35, 0.3, 0.25, 0.2, 0.14, 0.09, 0.06, 0.04});
        const auto BandFrequencies = lanesOf({2.1, 4.3, 8.9, 17, 35, 71, 143, 287});
        const auto BandWeights = lanesOf({0.5, 0.45, 0.35, 0.25, 0.16, 0.1, 0.06, 0.04});
        // The rings over their width
        const auto RingFrequencies = lanesOf({1.7, 3.9, 9.1, 21, 47, 101, 211, 433});
        const auto RingWeights = lanesOf({0.5, 0.4, 0.35, 0.3, 0.25, 0.2, 0.15, 0.1});
        const auto PlacesX = lanesOf({3.1, 1.7, 5.3, 2.9, 6.7, 0.3, 4.1, 7.7});
        const auto PlacesY = lanesOf({5.9, 0.7, 3.3, 7.3, 1.9, 4.7, 2.7, 6.3});
        const auto PlacesZ = lanesOf({0.9, 4.3, 7.1, 6.1, 2.3, 5.9, 1.3, 3.7});

        // A cell's corners
        const auto CornersX = lanesOf({0, 1, 0, 1, 0, 1, 0, 1});
        const auto CornersY = lanesOf({0, 0, 1, 1, 0, 0, 1, 1});
        const auto CornersZ = lanesOf({0, 0, 0, 0, 1, 1, 1, 1});

        // The least footprint, in radii: the steps of a Float at the Moon's distance
        constexpr auto LeastPixel = static_cast<Float>(1e-3);

        // The least sine of the angle between a ray and the rings that a division takes
        constexpr auto LeastSine = static_cast<Float>(1e-3);

        // The share of each size of noise that a footprint leaves (the noise has texels of an eighth of a wisp)
        [[nodiscard]] Float8 sharpness(const Float8& frequencies, const Float footprint) noexcept
        {
            return clamp(
                Two<Float8>() - Float8(static_cast<Float>(4) * footprint) * frequencies, Zero<Float8>(), One<Float8>()
            );
        }

        // An even number in [0, 1) of each hash's bits from the first on
        template <unsigned First, unsigned Count>
        [[nodiscard]] Float8 evenNumbers(const UInt8_32& hashes) noexcept
        {
            constexpr auto Values = 1u << Count;
            return convert<Float8>((hashes >> First) & UInt8_32(Values - 1u))
                * Float8(static_cast<Float>(1.0 / Values));
        }

        // How bright rock looks at an angle between the light and the eye (radians) per straight back: Hapke's
        // retrodirective function (Jensen et al. 2001, equation 3, the density 0.6) times Schoenberg's of a grain with
        // some forward scattering (equation 4, 0.1)
        [[nodiscard]] Float rockPhase(const Float angle) noexcept
        {
            constexpr auto Density = 0.6;
            constexpr auto Forward = 0.1;
            const auto phi = static_cast<double>(angle);
            const auto tangent = std::tan(phi);
            auto back = 1.0;
            if (phi < 1e-4)
            {
                back = 2.0;
            }
            else if (phi < std::numbers::pi / 2.0 - 1e-4)
            {
                const auto fading = std::exp(-Density / tangent);
                back = 2.0 - tangent / (2.0 * Density) * (1.0 - fading) * (3.0 - fading);
            }
            const auto grainOf = [](const double value)
            {
                const auto part = 1.0 - 0.5 * std::cos(value);
                return (std::sin(value) + (std::numbers::pi - value) * std::cos(value)) / std::numbers::pi
                    + Forward * part * part;
            };
            return static_cast<Float>(back * grainOf(phi) / (2.0 * grainOf(0.0)));
        }

        [[nodiscard]] Float shareOf(const Float value) noexcept
        {
            return clamp(value, Zero<Float>(), One<Float>());
        }

        constexpr auto StefanBoltzmann = static_cast<Float>(5.670374e-8);

        // Dust's and rock's in the thermal infrared
        constexpr auto RockEmissivity = static_cast<Float>(0.95);

        // The kelvins of what sends out the power (W / m^2)
        [[nodiscard]] Float kelvinOf(const Float power, const Float emissivity) noexcept
        {
            return vectorization::sqrt(vectorization::sqrt(max(power, Zero<Float>()) / (emissivity * StefanBoltzmann)));
        }

        // All that a surface of the colour (linear sRGB) reflects of the suns' power, by its luminance
        [[nodiscard]] Float luminanceOf(const Float4& color) noexcept
        {
            return dot3(
                color, Float4(static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722),
                              Zero<Float>())
            );
        }

        // What the ground of rock sends out in the middle of the night (W / m^2): what it conducts up from below,
        // where it has the mean of day and night. absorbed: the day's under a light straight above; turn: in days.
        // The heat that flows out of a deep even body t after its surface got colder is inertia * difference
        // / sqrt(pi * t)
        [[nodiscard]] Float nightlyPower(const Float absorbed, const Float turn) noexcept
        {
            constexpr auto Inertia = static_cast<Float>(55);
            constexpr auto SecondsPerDay = static_cast<Float>(86400);
            // the mean of the root of the cosine's root over a day
            constexpr auto MeanOfDay = static_cast<Float>(0.9);
            const auto noon = kelvinOf(absorbed, RockEmissivity);
            const auto seconds = SecondsPerDay * max(turn, Zero<Float>());
            const auto flow = Inertia / vectorization::sqrt(Pi<Float>() * static_cast<Float>(0.25) * seconds);
            if (!(flow > Zero<Float>() && noon > Zero<Float>()))
            {
                return Zero<Float>();
            }
            // it falls with the night's temperature, what that sends out rises: halving finds where they meet
            auto low = Zero<Float>();
            auto high = noon;
            constexpr auto Halvings = 24;
            for (auto step = 0; step < Halvings; ++step)
            {
                const auto middle = Half<Float>() * (low + high);
                const auto below = Half<Float>() * (MeanOfDay * noon + middle);
                const auto square = middle * middle;
                (flow * (below - middle) > RockEmissivity * StefanBoltzmann * square * square ? low : high) = middle;
            }
            const auto square = low * low;
            return RockEmissivity * StefanBoltzmann * square * square;
        }
    }

    CelestialBody::CelestialBody(
        BodyLook lookIn, std::shared_ptr<const WispNoise> noiseIn, const Float4& direction, const Float angularRadius,
        const MFloat4x4& axes, std::vector<BodyLight> lightsIn, const Float brightnessIn, const Float distanceIn,
        const Float turn
    )
        : look(std::move(lookIn)), noise(std::move(noiseIn)), center(direction),
          pole(zeroW(axes * OneY<Float4>())), toWorld(axes), toBody(transpose(axes)),
          sine(clamp(std::sin(angularRadius), std::numeric_limits<Float>::min(), static_cast<Float>(0.9999))),
          reach(look.rings ? max(look.rings->outer, One<Float>()) : One<Float>()), densestRing(),
          brightness(brightnessIn), away(distanceIn), lights(std::move(lightsIn)),
          // (rock sends less than its full disc's share to the other sides: the Moon's 0.16 is a Bond albedo of 0.11)
          bondAlbedo(shareOf(luminanceOf(look.color)
                            * (look.surface == SurfaceKind::Rock ? static_cast<Float>(0.7) : One<Float>()))),
          nightly(), evenly()
    {
        auto power = Zero<Float>();
        for (const auto& light : lights)
        {
            power += light.watts;
        }
        const auto absorbed = (One<Float>() - bondAlbedo) * power;
        constexpr auto DiscPerBall = static_cast<Float>(0.25);
        evenly = DiscPerBall * absorbed;
        nightly = look.surface == SurfaceKind::Rock ? min(nightlyPower(absorbed, turn), evenly) : evenly;
        if (look.rings)
        {
            constexpr auto Most = static_cast<Float>(0.9999);
            densestRing = -std::log(One<Float>() - clamp(look.rings->opacity, Zero<Float>(), Most));
        }
        for (auto& light : lights)
        {
            // (most shadows miss it)
            std::erase_if(light.shadows, [&](const BodyShadow& shadow)
            {
                return !shadow.reaches(light.direction, light.angularRadius, reach);
            });
            phases.push_back(
                rockPhase(std::acos(clamp(dot3(light.direction, -center), NegativeOne<Float>(), One<Float>())))
            );
        }
    }

    const Float4& CelestialBody::getDirection() const noexcept
    {
        return center;
    }

    Float CelestialBody::getSine() const noexcept
    {
        return sine;
    }

    Float CelestialBody::getReach() const noexcept
    {
        return reach;
    }

    Float CelestialBody::getDistance() const noexcept
    {
        return away;
    }

    Float8 CelestialBody::arriving(
        const BodyLight& from, const Float4& point, const Float footprint, const Float8& wavelengths,
        const Float factor
    ) noexcept
    {
        auto light = (from.perSunlight ? from.perSunlight->at(wavelengths) : One<Float8>()) * Float8(factor);
        for (const auto& shadow : from.shadows)
        {
            light *= shadow.lightAt(point, from.direction, from.angularRadius, footprint, wavelengths);
        }
        return light;
    }

    CelestialBody::Sight CelestialBody::sightOf(const Float4& direction, const Float spread) const noexcept
    {
        const auto shownSine = max(sine, spread);
        const auto distance = One<Float>() / shownSine;
        const auto along = dot3(direction, center);
        Sight sight{};
        if (!(along > Zero<Float>()))
        {
            return sight;
        }
        sight.share = sine / shownSine * (sine / shownSine);
        sight.pixel = max(spread * distance, LeastPixel);
        sight.nearest = zeroW(direction * Float4(along) - center) * Float4(distance);
        const auto fromMiddle = length3(sight.nearest);
        sight.cover = shareOf((One<Float>() - fromMiddle) / sight.pixel + Half<Float>());
        if (look.rings)
        {
            // where the ray passes the rings' plane
            const auto slant = dot3(direction, pole);
            const auto toPlane = dot3(center, pole) * distance;
            if (toPlane * slant > Zero<Float>())
            {
                const auto way = toPlane / slant;
                sight.onRings = zeroW(direction * Float4(way) - center * Float4(distance));
                sight.rings = ringsAt(sight.onRings, direction, slant, sight.pixel);
                const auto halfChord =
                    vectorization::sqrt(max(One<Float>() - fromMiddle * fromMiddle, Zero<Float>()));
                sight.ringsInFront = way < along * distance - halfChord;
            }
        }
        return sight;
    }

    CelestialBody::RingPlace CelestialBody::ringsAt(
        const Float4& point, const Float4& direction, const Float rise, const Float footprint
    ) const noexcept
    {
        const auto width = look.rings->outer - look.rings->inner;
        if (!(width > Zero<Float>()))
        {
            return {Zero<Float>(), Zero<Float>()};
        }
        // how far the footprint reaches across the rings: once along their long axis, 1 / rise times across it
        constexpr auto LeastRise = static_cast<Float>(0.02);
        const auto radius = max(length3(point), LeastPixel);
        const auto across = dot3(point, direction) / (radius * max(vectorization::abs(rise), LeastRise));
        const auto spread = footprint * vectorization::sqrt(One<Float>() + across * across);
        const auto place = (radius - look.rings->inner) / width;
        const auto fine = max(spread / width, LeastPixel);
        const auto within =
            shareOf(place / fine + Half<Float>()) * shareOf((One<Float>() - place) / fine + Half<Float>());
        if (!(within > Zero<Float>()))
        {
            return {Zero<Float>(), Zero<Float>()};
        }
        const auto places = Float3x8(PlacesX, multiplyAdd(Float8(place), RingFrequencies, PlacesY), PlacesZ);
        // (its fourth power: thin rings and gaps between dense ones, as Saturn's lie 0.1 to 2.5 deep)
        const auto density = shareOf(
            static_cast<Float>(0.7)
            + horizontalSum(noise->at(places) * RingWeights * sharpness(RingFrequencies, fine))
        );
        const auto square = density * density;
        return {densestRing * square * square, within};
    }

    Float CelestialBody::passesRings(const RingPlace& rings, const Float rise) noexcept
    {
        const auto taken = One<Float>() - std::exp(-rings.depth / max(vectorization::abs(rise), LeastSine));
        return One<Float>() - rings.share * taken;
    }

    Float4 CelestialBody::craterSlopes(
        const Float4& place, const Float footprint, const Float density
    ) const noexcept
    {
        // Each size has a grid of cells, each with a crater or none; those that reach a place lie in the 8 cells around
        // it, their walls and rims within half a cell
        constexpr ASizeT Sizes = 8;
        constexpr auto FirstCells = static_cast<Float>(2);
        constexpr auto Largest = 1.0 / 3.0;
        constexpr auto RimEnd = static_cast<Float>(1.5);
        // (moves the grids away from the ball's middle and keeps their numbers above 0)
        constexpr auto Aside = static_cast<Float>(300.37);
        constexpr UInt_32 SizeBits = 0x63726174u;
        auto slopes = Float3x8(Zero<Float8>(), Zero<Float8>(), Zero<Float8>());
        auto cells = FirstCells;
        for (auto size = Zero<ASizeT>(); size < Sizes; ++size, cells *= Two<Float>())
        {
            const auto sharp = min(Two<Float>() - static_cast<Float>(8) * footprint * cells, One<Float>());
            if (!(sharp > Zero<Float>()))
            {
                break;
            }
            const auto within = place * Float4(cells) + Float4(Aside);
            const auto corner = floor(within - Half<Float4>());
            const auto cornersX = Float8(x(corner)) + CornersX;
            const auto cornersY = Float8(y(corner)) + CornersY;
            const auto cornersZ = Float8(z(corner)) + CornersZ;
            const auto sizeSeed = shading::deriveSeed(look.seed, static_cast<UInt_32>(size));
            const auto places = shading::deriveSeeds(
                shading::deriveSeeds(
                    shading::deriveSeeds(UInt8_32(sizeSeed), convert<UInt8_32>(cornersX)), convert<UInt8_32>(cornersY)
                ),
                convert<UInt8_32>(cornersZ)
            );
            const auto looks = shading::deriveSeeds(places, UInt8_32(SizeBits));
            const auto fromX = Float8(x(within)) - cornersX - evenNumbers<0, 10>(places);
            const auto fromY = Float8(y(within)) - cornersY - evenNumbers<10, 10>(places);
            const auto fromZ = Float8(z(within)) - cornersZ - evenNumbers<20, 10>(places);
            const auto large = evenNumbers<0, 16>(looks);
            const auto radius = Float8(static_cast<Float>(Largest))
                * multiplyAdd(large * large, Float8(static_cast<Float>(0.65)), Float8(static_cast<Float>(0.35)));
            const auto distance = max(
                sqrt(fromX * fromX + fromY * fromY + fromZ * fromZ), Float8(static_cast<Float>(1e-6))
            );
            const auto across = distance / radius;
            const auto there = (across < Float8(RimEnd)) & (evenNumbers<16, 16>(looks) < Float8(density));
            // (a branch: most places lie between the craters of a size)
            if (!anyTrue(there))
            {
                continue;
            }
            // a bowl, steeper towards its rim, which falls off outside
            const auto beyond = Float8(RimEnd) - across;
            const auto slope = select(
                across < One<Float8>(), Float8(static_cast<Float>(0.55)) * across,
                Float8(static_cast<Float>(-1.2)) * beyond * beyond
            );
            const auto outwards = select(there, slope * Float8(sharp) / distance, Zero<Float8>());
            slopes += Float3x8(fromX, fromY, fromZ) * outwards;
        }
        return Float4(
            horizontalSum(soa<VectorIndices::X>(slopes)), horizontalSum(soa<VectorIndices::Y>(slopes)),
            horizontalSum(soa<VectorIndices::Z>(slopes)), Zero<Float>()
        );
    }

    CelestialBody::Surface CelestialBody::surfaceAt(const Float4& normal, const Float footprint) const noexcept
    {
        const auto place = toBody * normal;
        const auto placesAt = [&](const Float8& frequencies)
        {
            return Float3x8(
                multiplyAdd(Float8(x(place)), frequencies, PlacesX),
                multiplyAdd(Float8(y(place)), frequencies, PlacesY),
                multiplyAdd(Float8(z(place)), frequencies, PlacesZ)
            );
        };
        if (look.surface == SurfaceKind::Gas)
        {
            const auto whirls = horizontalSum(
                noise->at(placesAt(WhirlFrequencies)) * WhirlWeights * sharpness(WhirlFrequencies, footprint)
            );
            const auto height = y(place) + static_cast<Float>(0.12) * look.turbulence * whirls;
            const auto places = Float3x8(
                PlacesZ + Float8(static_cast<Float>(0.6) * look.turbulence * whirls),
                multiplyAdd(Float8(height), BandFrequencies, PlacesX), PlacesY
            );
            const auto band = look.bands
                * horizontalSum(noise->at(places) * BandWeights * sharpness(BandFrequencies, footprint));
            // a dark band's colour is deeper too
            return {
                normal, max(One<Float>() - static_cast<Float>(1.8) * band, static_cast<Float>(0.2)),
                One<Float>() + static_cast<Float>(0.2) * band
            };
        }
        const auto values =
            noise->at(placesAt(RockFrequencies)) * RockWeights * sharpness(RockFrequencies, footprint);
        const auto ground = horizontalSum(upperHalf(values));
        // the plains: where the noise is below a level, that of the share they cover
        const auto level = static_cast<Float>(1.5) * (look.plains - Half<Float>());
        const auto flooded =
            shareOf((level - horizontalSum(lowerHalf(values))) * static_cast<Float>(4) + Half<Float>());
        const auto plain = look.plains > Zero<Float>()
                               ? flooded * flooded * (static_cast<Float>(3) - Two<Float>() * flooded)
                               : Zero<Float>();
        Surface surface{
            normal, One<Float>(),
            (One<Float>() - static_cast<Float>(0.5) * plain) * (One<Float>() + static_cast<Float>(0.3) * ground)
        };
        if (look.craters > Zero<Float>())
        {
            // (the plains are younger: they have fewer craters)
            const auto density = static_cast<Float>(0.6) * (One<Float>() - static_cast<Float>(0.75) * plain);
            const auto slopes = toWorld * craterSlopes(place, footprint, density);
            const auto level4 = slopes - normal * dot3v(slopes, normal);
            surface.normal = normalize3(normal - zeroW(level4) * Float4(look.craters));
        }
        return surface;
    }

    Float4 CelestialBody::normalAt(const Sight& sight, const Float4& direction, Float& towardsEye) noexcept
    {
        constexpr auto Edge = static_cast<Float>(0.9995);
        const auto fromMiddle = length3(sight.nearest);
        const auto inside = min(fromMiddle, Edge);
        towardsEye = vectorization::sqrt(One<Float>() - inside * inside);
        return zeroW(
            sight.nearest * Float4(fromMiddle > Edge ? Edge / fromMiddle : One<Float>())
            - direction * Float4(towardsEye)
        );
    }

    Float8 CelestialBody::surfaceLight(
        const Sight& sight, const Float4& direction, const Float8& sun, const Float8& wavelengths,
        const spectral::RGBUpsampling& upsampling
    ) const noexcept
    {
        Float towardsEye;
        const auto normal = normalAt(sight, direction, towardsEye);
        const auto surface = surfaceAt(normal, sight.pixel / max(towardsEye, static_cast<Float>(0.2)));
        const auto isRock = look.surface == SurfaceKind::Rock;
        const auto bentTowardsEye = max(-dot3(surface.normal, direction), static_cast<Float>(0.05));
        auto light = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto& from = lights[index];
            const auto cosine = dot3(normal, from.direction);
            // the terminator: the ball's own shade over what the relief turns to the light
            const auto lit = shareOf(cosine * static_cast<Float>(16) + static_cast<Float>(0.3));
            const auto bent = dot3(surface.normal, from.direction);
            if (!(lit > Zero<Float>() && bent > Zero<Float>()))
            {
                continue;
            }
            auto reflected = isRock ? Two<Float>() * bent / (bent + bentTowardsEye) * phases[index] * lit : bent;
            if (look.rings)
            {
                // the rings' shadow
                const auto rise = dot3(from.direction, pole);
                const auto below = -dot3(normal, pole);
                if (below * rise > Zero<Float>())
                {
                    const auto point = normal + from.direction * Float4(below / rise);
                    reflected *= passesRings(ringsAt(point, from.direction, rise, sight.pixel), rise);
                }
            }
            light += arriving(from, normal, sight.pixel, wavelengths, reflected);
        }
        auto reflectance = spectral::rgbToReflectance(look.color, upsampling);
        if (!isRock)
        {
            reflectance = pow(max(reflectance, Float8(static_cast<Float>(1e-4))), Float8(surface.power));
        }
        return light * sun * reflectance * Float8(surface.factor * ReciprocalPi<Float>());
    }

    Float8 CelestialBody::ringLight(
        const Sight& sight, const Float4& direction, const Float8& sun, const Float8& wavelengths,
        const spectral::RGBUpsampling& upsampling
    ) const noexcept
    {
        // the light that a layer of grains scatters once, to the lit side and through it (Chandrasekhar)
        const auto slant = dot3(direction, pole);
        const auto out = max(vectorization::abs(slant), LeastSine);
        const auto leaving = std::exp(-sight.rings.depth / out);
        auto light = Zero<Float8>();
        for (const auto& from : lights)
        {
            const auto rise = dot3(from.direction, pole);
            auto in = max(vectorization::abs(rise), LeastSine);
            // the body's shadow
            const auto behind = dot3(sight.onRings, from.direction);
            const auto aside = vectorization::sqrt(
                max(dot3(sight.onRings, sight.onRings) - behind * behind, Zero<Float>())
            );
            const auto lit = behind < Zero<Float>()
                                 ? shareOf((aside - One<Float>()) / max(sight.pixel, static_cast<Float>(0.01))
                                           + Half<Float>())
                                 : One<Float>();
            if (!(lit > Zero<Float>()))
            {
                continue;
            }
            auto scattered = Zero<Float>();
            if (rise * slant < Zero<Float>())
            {
                scattered = in / (in + out) * (One<Float>() - std::exp(-sight.rings.depth / in) * leaving);
            }
            else
            {
                // (the two ways alike: a limit that the division doesn't have)
                constexpr auto Least = static_cast<Float>(1e-2);
                in = vectorization::abs(in - out) < Least * out ? out * (One<Float>() + Least) : in;
                scattered = in / (in - out) * (std::exp(-sight.rings.depth / in) - leaving);
            }
            light += arriving(from, sight.onRings, sight.pixel, wavelengths, scattered * lit);
        }
        // (thin rings hold more dust than ice: they are darker)
        const auto ice = static_cast<Float>(0.35)
            + static_cast<Float>(0.65) * vectorization::sqrt(min(sight.rings.depth / densestRing, One<Float>()));
        return light * sun * spectral::rgbToReflectance(look.rings->color, upsampling)
            * Float8(ice * sight.rings.share * ReciprocalPi<Float>());
    }

    CelestialBody::View CelestialBody::view(
        const Float4& direction, const Float spread, const Float8& wavelengths,
        const spectral::RGBUpsampling& upsampling
    ) const noexcept
    {
        const auto sight = sightOf(direction, spread);
        const auto hasRings = sight.rings.depth > Zero<Float>();
        if (!(sight.cover > Zero<Float>()) && !hasRings)
        {
            return {Zero<Float8>(), One<Float>()};
        }
        const auto sun = sunlight(wavelengths) * Float8(brightness * sight.share);
        auto radiance = Zero<Float8>();
        auto passed = One<Float>();
        if (sight.cover > Zero<Float>())
        {
            radiance = surfaceLight(sight, direction, sun, wavelengths, upsampling) * Float8(sight.cover);
            passed -= sight.cover;
        }
        if (hasRings)
        {
            const auto ofRings = ringLight(sight, direction, sun, wavelengths, upsampling);
            const auto through = passesRings(sight.rings, dot3(direction, pole));
            radiance = sight.ringsInFront ? radiance * Float8(through) + ofRings : radiance + ofRings * Float8(passed);
            passed *= through;
        }
        return {radiance, One<Float>() - (One<Float>() - passed) * sight.share};
    }

    BodyHeat CelestialBody::heat(const Float4& direction, const Float spread) const noexcept
    {
        BodyHeat heat;
        const auto sight = sightOf(direction, spread);
        if (sight.cover > Zero<Float>())
        {
            auto power = nightly;
            // (a ball that is as warm all over needs none of this)
            if (nightly < evenly)
            {
                Float towardsEye;
                const auto normal = normalAt(sight, direction, towardsEye);
                const auto surface = surfaceAt(normal, sight.pixel / max(towardsEye, static_cast<Float>(0.2)));
                // the wavelength that the shadows' edges are for, where most of the power is
                const auto wavelength = Float8(static_cast<Float>(600));
                auto light = Zero<Float>();
                for (const auto& from : lights)
                {
                    const auto cosine = min(
                        dot3(surface.normal, from.direction),
                        shareOf(dot3(normal, from.direction) * static_cast<Float>(16) + static_cast<Float>(0.3))
                    );
                    if (cosine > Zero<Float>())
                    {
                        auto arriving = Float8(cosine * from.watts);
                        for (const auto& shadow : from.shadows)
                        {
                            arriving *=
                                shadow.lightAt(normal, from.direction, from.angularRadius, sight.pixel, wavelength);
                        }
                        light += x1(arriving);
                    }
                }
                // what the night gives back the day took
                power += (One<Float>() - shareOf(bondAlbedo * surface.factor)) * light
                    * (One<Float>() - nightly / evenly);
            }
            heat.surface = kelvinOf(power, look.surface == SurfaceKind::Rock ? RockEmissivity : One<Float>());
            heat.surfaceShare =
                sight.cover * (look.surface == SurfaceKind::Rock ? RockEmissivity : One<Float>());
            heat.passed -= sight.cover;
        }
        if (sight.rings.depth > Zero<Float>())
        {
            const auto through = passesRings(sight.rings, dot3(direction, pole));
            const auto grains = One<Float>() - shareOf(luminanceOf(look.rings->color));
            heat.rings = kelvinOf(evenly * grains / max(One<Float>() - bondAlbedo, Epsilon<Float>()), One<Float>());
            heat.ringShare = (One<Float>() - through) * (sight.ringsInFront ? One<Float>() : heat.passed);
            heat.surfaceShare *= sight.ringsInFront ? through : One<Float>();
            heat.passed *= through;
        }
        // (one smaller than the footprint is as large as it)
        heat.surfaceShare *= sight.share;
        heat.ringShare *= sight.share;
        heat.passed = One<Float>() - (One<Float>() - heat.passed) * sight.share;
        return heat;
    }

    Float CelestialBody::passes(const Float4& direction, const Float spread) const noexcept
    {
        const auto sight = sightOf(direction, spread);
        const auto through = sight.rings.depth > Zero<Float>() ? passesRings(sight.rings, dot3(direction, pole))
                                                               : One<Float>();
        return One<Float>() - (One<Float>() - (One<Float>() - sight.cover) * through) * sight.share;
    }

    std::shared_ptr<const spectral::TabulatedSpectrum> CelestialBody::perSunlight() const
    {
        // a grid over the disc and the rings, at a few wavelengths: what light and reflectances are between them is
        // nearly straight
        constexpr ASizeT Steps = 48;
        constexpr auto First = static_cast<Float>(380);
        constexpr auto Step = static_cast<Float>(50);
        const auto wavelengths = Float8(First) + Float8(Step) * lanesOf({0, 1, 2, 3, 4, 5, 6, 7});
        const auto upsampling = spectral::upsamplingAt(wavelengths);
        const auto widest = min(reach * sine, static_cast<Float>(0.99));
        const auto extent = widest / vectorization::sqrt(One<Float>() - widest * widest);
        const auto width = Two<Float>() * extent / static_cast<Float>(Steps);
        const auto side = normalize3(zeroW(cross3(
            vectorization::abs(y(center)) < static_cast<Float>(0.9) ? OneY<Float4>() : OneX<Float4>(), center
        )));
        const auto other = zeroW(cross3(center, side));
        auto sum = Zero<Float8>();
        for (auto row = Zero<ASizeT>(); row < Steps; ++row)
        {
            const auto across = (static_cast<Float>(row) + Half<Float>()) * width - extent;
            for (auto column = Zero<ASizeT>(); column < Steps; ++column)
            {
                const auto along = (static_cast<Float>(column) + Half<Float>()) * width - extent;
                const auto cosine = One<Float>()
                    / vectorization::sqrt(One<Float>() + across * across + along * along);
                const auto direction = (center + side * Float4(along) + other * Float4(across)) * Float4(cosine);
                // the cell's solid angle, and the surface's cosine
                const auto weight = cosine * cosine * cosine * cosine;
                sum += view(direction, min(width, sine), wavelengths, upsampling).radiance * Float8(weight);
            }
        }
        const auto light = sum * Float8(width * width) / sunlight(wavelengths);
        std::vector<Float> values(Float8::SIZE);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            values[lane] = light[lane];
        }
        return std::make_shared<const spectral::TabulatedSpectrum>(First, Step, std::move(values));
    }
}
