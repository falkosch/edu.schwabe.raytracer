#include "raytracing/shading/sky/StarField.h"
#include "../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/shaders/SkyShader.h"
#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "raytracing/shading/spectral/WavelengthRange.h"

#include <shading/sampling.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>

namespace raytracer::sky
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // The light of a star of magnitude 0 on a surface facing it (lux)
        constexpr auto ZeroMagnitude = 2.54e-6;
        constexpr auto SquareDegree = std::numbers::pi * std::numbers::pi / (180.0 * 180.0);
        constexpr auto WholeSky = 4.0 * std::numbers::pi / SquareDegree;

        // Within a level the stars' light is the brightest's / (1 + Fainter u) for an even u: from a magnitude to the
        // next by 10^0.4, 2.5 times as many of the faintest as of the brightest (in the sky 3 times)
        constexpr auto Fainter = 1.5118864315095801;

        // The largest share of a level's cells that hold a star, at the galaxy's plane: few enough that no one sees
        // the grid
        constexpr auto MostOccupied = 0.4;

        // A star is told apart where its radius (the spread) is this share of a ring's height or less: two cells to
        // each side of a direction then hold all stars that reach it; from the first share on a level begins to fade
        // into the glow
        constexpr auto FadeFrom = static_cast<Float>(0.18);
        constexpr auto FadeTo = static_cast<Float>(0.36);

        // Hash values apart from those of the places
        constexpr UInt_32 PresenceBits = 0x73746172u;
        constexpr UInt_32 BrightnessBits = 0x6d61676eu;

        // A table of constants as lanes
        [[nodiscard]] Float8 lanesOf(const Float_64 (&values)[Lanes]) noexcept
        {
            alignas(YMM_ALIGNMENT) const auto lanes = floatArray(values);
            return Float8(lanes.data());
        }

        const auto LaneIndices = lanesOf({0, 1, 2, 3, 4, 5, 6, 7});

        // The clouds in the noise, those of stars in the lower half, those of dust in the upper: the wisps per radian,
        // how much flatter they are along the plane, how much each size counts, and where they lie in the noise
        const auto CloudFrequencies = lanesOf({1.7, 5, 15, 45, 2.3, 7, 21, 63});
        const auto CloudFlatness = lanesOf({1, 1, 1, 1, 3, 3, 3, 3});
        const auto CloudWeights = lanesOf({0.55, 0.4, 0.3, 0.2, 0.6, 0.45, 0.35, 0.25});
        const auto CloudPlacesX = lanesOf({3.1, 1.7, 5.3, 2.9, 6.7, 0.3, 4.1, 7.7});
        const auto CloudPlacesZ = lanesOf({0.9, 4.3, 7.1, 6.1, 2.3, 5.9, 1.3, 3.7});

        // The starlight per square degree and magnitude, in stars of magnitude 10, by the magnitude and the sine of the
        // galactic latitude: a fit to the counts of the Bright Star Catalogue (magnitudes 1 to 6) and to table 7 of
        // Megill and Roach (5.5 to 17, both hemispheres), within 11 % of the mean (rms)
        [[nodiscard]] double starlight(const double magnitude, const double sine) noexcept
        {
            const auto t = (magnitude - 10.0) / 5.0;
            const auto plane = std::pow(10.0, 1.3455 + t * (0.3886 + t * (-0.107 + t * -0.0199)));
            const auto thinness = std::pow(10.0, -0.2804 + t * (0.3092 + t * 0.0325));
            return plane / std::pow(1.0 + sine * thinness, 4.6415);
        }

        // The temperatures (K) that the shares of the bright stars are below, from the hottest: the catalogue's colours
        // (B - V) by the formula of Ballesteros 2012
        [[nodiscard]] double starTemperature(const double share) noexcept
        {
            constexpr std::array Shares{0.0, 0.02, 0.05, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 0.95, 0.98, 1.0};
            constexpr std::array Kelvins{15882.0, 13121.0, 12293.0, 11407.0, 10125.0, 8932.0, 7591.0, 6481.0,
                                         5023.0,  4672.0,  4348.0,  3824.0,  3649.0,  3555.0, 2695.0};
            auto last = One<ASizeT>();
            while (last + 1 < Shares.size() && Shares[last] < share)
            {
                ++last;
            }
            const auto within = (share - Shares[last - 1]) / (Shares[last] - Shares[last - 1]);
            return Kelvins[last - 1] + within * (Kelvins[last] - Kelvins[last - 1]);
        }

        // An even number in [0, 1) of a hash
        [[nodiscard]] Float8 evenNumbers(const UInt8_32& hashes) noexcept
        {
            return convert<Float8>(hashes >> 8u) * Float8(static_cast<Float>(1.0 / 16777216.0));
        }

        // The value at a place among nodes, linear between them
        template <typename T>
        [[nodiscard]] T between(const T* const nodes, const Float place, const ASizeT last) noexcept
        {
            const auto node = min(static_cast<ASizeT>(place), last - 1);
            const auto within = T(place - static_cast<Float>(node));
            return nodes[node] + (nodes[node + 1] - nodes[node]) * within;
        }
    }

    StarField::StarField(const UInt_32 seedIn, const Float galaxyIn)
        : seed(seedIn), galaxy(clamp(galaxyIn, Zero<Float>(), One<Float>())), densities(Blocks * Nodes),
          plainGlow(), cloudedGlow(), cloudScales(), noise(shading::deriveSeed(seedIn, static_cast<UInt_32>(Levels))),
          mean()
    {
        // the levels
        constexpr auto PerTenthMagnitudeStar = ZeroMagnitude * 1e-4 / SquareDegree * std::numbers::pi
            / SkyShader::WhiteIlluminance;
        std::array<std::array<double, Nodes>, Levels> density{};
        std::array<double, Levels> means{};
        for (auto level = Zero<ASizeT>(); level < Levels; ++level)
        {
            const auto magnitude = static_cast<double>(FirstMagnitude + static_cast<int>(level));
            auto sum = 0.0;
            for (auto node = Zero<ASizeT>(); node < Nodes; ++node)
            {
                const auto light = starlight(magnitude + 0.5, static_cast<double>(node) / Heights);
                density[level][node] = light;
                sum += node == 0 || node == Heights ? 0.5 * light : light;
            }
            means[level] = sum / Heights;
            auto most = 0.0;
            for (auto& value : density[level])
            {
                value = 1.0 + static_cast<double>(galaxy) * (value / means[level] - 1.0);
                most = std::max(most, value);
            }
            const auto brightest = std::pow(10.0, -0.4 * (magnitude - 10.0));
            const auto count = means[level] * WholeSky / (brightest * std::log(1.0 + Fainter) / Fainter);
            const auto rings = std::ceil(std::sqrt(count * most / (8.0 * MostOccupied)));
            const auto t = std::clamp((magnitude - 4.0) / 6.0, 0.0, 1.0);
            auto& block = blocks[level / Lanes];
            const auto lane = level % Lanes;
            block.rings[lane] = static_cast<Float>(rings);
            block.occupied[lane] = static_cast<Float>(count / (8.0 * rings * rings));
            block.brightest[lane] = static_cast<Float>(brightest * PerTenthMagnitudeStar * SquareDegree);
            block.mean[lane] = static_cast<Float>(means[level] * PerTenthMagnitudeStar);
            block.clouded[lane] = static_cast<Float>(t * t * (3.0 - 2.0 * t));
            block.seeds[lane] = shading::deriveSeed(seed, static_cast<UInt_32>(level));
            mean += block.mean[lane];
            for (auto node = Zero<ASizeT>(); node < Nodes; ++node)
            {
                densities[level / Lanes * Nodes + node][lane] = static_cast<Float>(density[level][node]);
            }
        }
        for (auto block = Blocks; block-- > 0;)
        {
            for (auto node = Zero<ASizeT>(); node < Nodes; ++node)
            {
                const auto light = blocks[block].mean * densities[block * Nodes + node];
                const auto clouded = horizontalSum(light * blocks[block].clouded);
                plainGlow[block][node] = plainGlow[block + 1][node] + horizontalSum(light) - clouded;
                cloudedGlow[block][node] = cloudedGlow[block + 1][node] + clouded;
            }
        }

        // the clouds' mean along each latitude
        constexpr ASizeT Longitudes = 256;
        for (auto row = Zero<ASizeT>(); row < cloudScales.size(); ++row)
        {
            const auto height = static_cast<Float>(static_cast<double>(row) / Heights - 1.0);
            const auto level = vectorization::sqrt(max(One<Float>() - height * height, Zero<Float>()));
            auto sum = Zero<Float>();
            for (auto step = Zero<ASizeT>(); step < Longitudes; ++step)
            {
                const auto turn = static_cast<Float>(2.0 * std::numbers::pi * static_cast<double>(step) / Longitudes);
                sum += rawClouds(
                    Float4(level * std::cos(turn), height, -level * std::sin(turn), Zero<Float>()), Zero<Float>()
                );
            }
            cloudScales[row] = static_cast<Float>(Longitudes) / sum;
        }

        // the colours
        constexpr auto First = 300;
        constexpr auto Step = 10;
        constexpr ASizeT Wavelengths = 88;
        std::vector<Float> values(Wavelengths);
        for (auto index = Zero<ASizeT>(); index < Classes; ++index)
        {
            temperatures[index] = static_cast<Float>(starTemperature((static_cast<double>(index) + 0.5) / Classes));
            spectrumScales[index] = LightInfo::blackbody(temperatures[index], One<Float>()).intensity;
            for (auto first = Zero<ASizeT>(); first < Wavelengths; first += Lanes)
            {
                const auto wavelengths = Float8(static_cast<Float>(First + Step * static_cast<int>(first)))
                    + Float8(static_cast<Float>(Step)) * LaneIndices;
                const auto light = spectral::blackbody(temperatures[index], wavelengths)
                    * Float8(spectrumScales[index] / static_cast<Float>(Classes));
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    values[first + lane] += light[lane];
                }
            }
        }
        const auto measured = spectral::CumulativeSpectrum::measured(
            static_cast<Float>(First), static_cast<Float>(Step), std::span<const Float>(values)
        );
        rgb = max(zeroW(spectral::xyzToDisplayRGB(measured.xyz()).value), Zero<Float4>()) * Float4(mean);
        spectrum = {static_cast<Float>(First), static_cast<Float>(Step), std::move(values)};
    }

    Float StarField::rawClouds(const Float4& direction, const Float spread) const noexcept
    {
        const auto places = Float3x8(
            multiplyAdd(Float8(x(direction)), CloudFrequencies, CloudPlacesX),
            Float8(y(direction)) * CloudFrequencies * CloudFlatness,
            multiplyAdd(Float8(z(direction)), CloudFrequencies, CloudPlacesZ)
        );
        // what is smaller than the spread fades: the noise has texels of an eighth of a wisp
        const auto sharp = clamp(
            Two<Float8>() - Float8(static_cast<Float>(4) * spread) * CloudFrequencies, Zero<Float8>(), One<Float8>()
        );
        const auto values = noise.at(places) * sharp * CloudWeights;
        // (what fades leaves its share of the mean: half the variance, the noise's deviation being a half)
        const auto faded = (One<Float8>() - sharp * sharp) * CloudWeights * CloudWeights;
        const auto starClouds = horizontalSum(lowerHalf(multiplyAdd(faded, Float8(static_cast<Float>(0.125)), values)));
        const auto dust = horizontalSum(upperHalf(values));

        // the galaxy's middle, a dense band of clouds, and the dust in the thin layer along the plane
        const auto height = y(direction);
        const auto bulge = static_cast<Float>(0.65) * x(direction)
            * std::exp(-static_cast<Float>(11) * height * height);
        const auto cover =
            clamp(static_cast<Float>(0.55) + static_cast<Float>(1.1) * dust, Zero<Float>(), One<Float>());
        const auto depth =
            static_cast<Float>(2.6) * cover * cover * std::exp(-static_cast<Float>(90) * height * height);
        return (One<Float>() + bulge) * std::exp(starClouds - depth);
    }

    Float StarField::clouds(const Float4& direction, const Float spread) const noexcept
    {
        const auto place = (y(direction) + One<Float>()) * static_cast<Float>(Heights);
        const auto scale = between(cloudScales.data(), max(place, Zero<Float>()), cloudScales.size() - 1);
        return One<Float>() + galaxy * (rawClouds(direction, spread) * scale - One<Float>());
    }

    void StarField::addStars(
        const ASizeT blockIndex, const Float4& direction, const Float spread, const Float8& shown, const Float8& factor,
        const Float8& wavelengths, Float8& sum
    ) const noexcept
    {
        const auto& block = blocks[blockIndex];
        const auto one = One<Float8>();
        const auto half = Half<Float8>();

        // The direction in the grids: the k-th ring from a pole lies between the heights 1 - (k / n)^2 and
        // 1 - ((k + 1) / n)^2 and has 8 k + 4 cells (EnvironmentSampler's grid). A height near 1 has few bits left: its
        // distance from the pole comes from the level part.
        const auto height = y(direction);
        const auto level = zeroW(direction) * (One<Float4>() - OneY<Float4>());
        const auto levelSquared = dot3(level, level);
        const auto fromPole = Float8(vectorization::sqrt(levelSquared / (One<Float>() + vectorization::abs(height))));
        const auto levels = Float8(vectorization::sqrt(levelSquared));
        const auto heights = Float8(height);
        const auto turn = vectorization::atan2(x(direction), z(direction)) * (Half<Float>() * ReciprocalPi<Float>());
        const auto turns = Float8(turn < Zero<Float>() ? turn + One<Float>() : turn);
        const auto side = height < Zero<Float>() ? NegativeOne<Float8>() : one;

        const auto place = fromPole * block.rings;
        const auto ring = min(floor(place), block.rings - one);
        const auto towardsPole = place - ring < half;
        const auto radiusSquared = Float8(spread * spread);
        for (auto across = Zero<ASizeT>(); across < Two<ASizeT>(); ++across)
        {
            // the ring and the nearest one beside it: over the pole the first ring again, half a turn further; over the
            // plane the other hemisphere's last
            auto atRing = ring;
            auto atSide = side;
            auto aside = Zero<Float8>();
            if (across)
            {
                atRing = select(towardsPole, ring - one, ring + one);
                const auto overPole = atRing < Zero<Float8>();
                const auto overPlane = atRing >= block.rings;
                aside = select(overPole, select(turns < half, half, -half), Zero<Float8>());
                atRing = select(overPole, Zero<Float8>(), select(overPlane, atRing - one, atRing));
                atSide = select(overPlane, -side, side);
            }
            const auto cells = multiplyAdd(Float8(static_cast<Float>(8)), atRing, Float8(static_cast<Float>(4)));
            const auto alongRing = (turns + aside) * cells;
            const auto cell = min(floor(alongRing), cells - one);
            // (a ring of each hemisphere has a number of its own)
            const auto ringNumbers = atRing + atRing + select(atSide < Zero<Float8>(), one, Zero<Float8>());
            const auto ringSeeds = shading::deriveSeeds(block.seeds, convert<UInt8_32>(ringNumbers));
            for (auto beside = Zero<ASizeT>(); beside < Two<ASizeT>(); ++beside)
            {
                const auto atCell = beside ? select(alongRing - cell < half, cell - one, cell + one) : cell;
                const auto wrapped = select(
                    atCell < Zero<Float8>(), atCell + cells, select(atCell >= cells, atCell - cells, atCell)
                );
                const auto cellSeeds = shading::deriveSeeds(ringSeeds, convert<UInt8_32>(wrapped));

                // the star's place in the cell by the two halves of the hash
                constexpr auto PerPlace = static_cast<Float>(1.0 / 65536.0);
                const auto alongHeight =
                    (convert<Float8>(cellSeeds & UInt8_32(0xffffu)) + half) * Float8(PerPlace);
                const auto alongTurn = (convert<Float8>(cellSeeds >> 16u) + half) * Float8(PerPlace);
                const auto starFromPole = (atRing + alongHeight) / block.rings;
                const auto starDepth = starFromPole * starFromPole;
                const auto starLevel = starFromPole * sqrt(Two<Float8>() - starDepth);
                const auto starHeight = atSide * (one - starDepth);
                const auto halfAngleSine = sin(((atCell + alongTurn - alongRing) / cells + aside) * Pi<Float8>());
                const auto rise = starHeight - heights;
                const auto run = starLevel - levels;
                const auto distance = rise * rise + run * run
                    + Float8(static_cast<Float>(4)) * starLevel * levels * halfAngleSine * halfAngleSine;
                const auto reached = (distance < radiusSquared) & (shown > Zero<Float8>());
                // (a branch: hardly a direction has a star)
                if (!anyTrue(reached))
                {
                    continue;
                }
                const auto node = convert<Int8>((one - starDepth) * Float8(static_cast<Float>(Heights)));
                // (a node's 8 levels lie side by side)
                constexpr auto LevelBits = static_cast<Int8::ValueType>(3);
                const auto density = gather(
                    &densities[blockIndex * Nodes][Zero<ASizeT>()],
                    (node << LevelBits) + Int8(0, 1, 2, 3, 4, 5, 6, 7)
                );
                const auto presence = evenNumbers(shading::deriveSeeds(cellSeeds, UInt8_32(PresenceBits)));
                auto found = static_cast<unsigned>(isNegative(reached & (presence < block.occupied * density)));
                if (!found)
                {
                    continue;
                }
                const auto looks = shading::deriveSeeds(cellSeeds, UInt8_32(BrightnessBits));
                const auto brightness = block.brightest
                    / multiplyAdd(evenNumbers(looks), Float8(static_cast<Float>(Fainter)), one);
                // (1 - r^2 / R^2)^2 over the disc of the spread, its integral 1: a square grid of rays as far apart as
                // the spread takes within 7 % of the light wherever the star lies (3 % rms)
                const auto within = one - distance / radiusSquared;
                const auto light = brightness * within * within * shown * factor;
                for (; found; found &= found - 1)
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(found));
                    const auto index = static_cast<ASizeT>(looks[lane] & static_cast<UInt_32>(Classes - 1));
                    sum += spectral::blackbody(temperatures[index], wavelengths)
                        * Float8(spectrumScales[index] * light[lane]);
                }
            }
        }
    }

    Float8 StarField::radiance(
        const Float4& direction, const Float spreadIn, const Float8& wavelengths
    ) const noexcept
    {
        const auto spread = max(spreadIn, LeastSpread);
        const auto cloudFactor = clouds(direction, spread);
        const auto place = min(vectorization::abs(y(direction)), One<Float>()) * static_cast<Float>(Heights);
        auto stars = Zero<Float8>();
        auto glowing = Zero<Float>();
        auto block = Zero<ASizeT>();
        for (; block < Blocks; ++block)
        {
            const auto& levels = blocks[block];
            const auto shown = clamp(
                (Float8(FadeTo) - levels.rings * Float8(spread)) * Float8(One<Float>() / (FadeTo - FadeFrom)),
                Zero<Float8>(), One<Float8>()
            );
            if (!anyTrue(shown > Zero<Float8>()))
            {
                break;
            }
            const auto factor = One<Float8>() + levels.clouded * Float8(cloudFactor - One<Float>());
            addStars(block, direction, spread, shown, factor, wavelengths, stars);
            const auto density = between(&densities[block * Nodes], place, Heights);
            glowing += horizontalSum((One<Float8>() - shown) * levels.mean * density * factor);
        }
        glowing += between(plainGlow[block].data(), place, Heights)
            + between(cloudedGlow[block].data(), place, Heights) * cloudFactor;
        // the kernel's integral over the disc
        const auto perSpread = static_cast<Float>(3) * ReciprocalPi<Float>() / (spread * spread);
        return stars * Float8(perSpread) + spectrum.at(wavelengths) * Float8(glowing);
    }

    Float8 StarField::glow(const Float4& direction, const Float8& wavelengths) const noexcept
    {
        return spectrum.at(wavelengths) * Float8(glowLuminance(direction));
    }

    Float StarField::glowLuminance(const Float4& direction) const noexcept
    {
        const auto place = min(vectorization::abs(y(direction)), One<Float>()) * static_cast<Float>(Heights);
        return between(plainGlow.front().data(), place, Heights) + between(cloudedGlow.front().data(), place, Heights);
    }

    Float StarField::meanLuminance() const noexcept
    {
        return mean;
    }

    Float4 StarField::meanRGB() const noexcept
    {
        return rgb;
    }

    bool StarField::shows(const UInt_32 seedIn, const Float galaxyIn) const noexcept
    {
        return seed == seedIn && galaxy == clamp(galaxyIn, Zero<Float>(), One<Float>());
    }
}
