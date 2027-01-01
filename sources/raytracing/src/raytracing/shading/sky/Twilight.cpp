#include "raytracing/shading/sky/Twilight.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/band_wavelengths.h"
#include "raytracing/shading/sky/sunlight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace raytracer::sky
{
    const Float Twilight::Deepest = static_cast<Float>(30.0 * std::numbers::pi / 180.0);

    namespace
    {
        using BandBlocks = HosekWilkieSky::BandBlocks;

        // Kilometres
        constexpr auto EarthRadius = 6371.0;
        constexpr auto Top = 100.0;

        [[nodiscard]] constexpr double radians(const double degrees) noexcept
        {
            return degrees * std::numbers::pi / 180.0;
        }

        // The zenith's brightness at twilight in magnitudes per square arcsecond, a0 + a1 x + a2 x^2 for a sun 5 + x
        // degrees below the horizon (Patat et al. 2006, table 1), the night's there and the Sun's magnitude (Willmer
        // 2018, by their colours), the share of single scattering in it from sunset to 5 degrees (Ougolnikov and
        // Maslov 2002; I: extrapolated)
        struct Filter
        {
            double wavelength;
            double a0, a1, a2;
            double night;
            double sun;
            double single;
        };

        constexpr std::array Filters{
            Filter{365.0, 11.78, 1.376, -0.039, 22.28, -25.97, 0.4},
            Filter{445.0, 11.84, 1.411, -0.041, 22.64, -26.13, 0.6},
            Filter{551.0, 11.84, 1.518, -0.057, 21.61, -26.76, 0.7},
            Filter{658.0, 11.40, 1.567, -0.064, 20.87, -27.14, 0.8},
            Filter{806.0, 10.93, 1.470, -0.062, 19.71, -27.47, 0.85}
        };

        // The zenith's radiance per the Sun's irradiance outside the air (1 / sr), at sea level
        [[nodiscard]] double zenithOf(const Filter& filter, const double degrees) noexcept
        {
            constexpr auto SquareArcseconds = 4.254517e10; // in a steradian
            // (it is as bright as there is air above: 743 hPa on Paranal)
            constexpr auto SeaLevel = 1013.25 / 743.0;
            // beyond it the fit is the night's most of all: the twilight goes on falling as it does there
            constexpr auto LastFitted = 12.0;
            const auto fluxOf = [&](const double itsDegrees)
            {
                const auto x = itsDegrees - 5.0;
                const auto magnitude = filter.a0 + (filter.a1 + filter.a2 * x) * x;
                return std::pow(10.0, -0.4 * magnitude) - std::pow(10.0, -0.4 * filter.night);
            };
            const auto last = fluxOf(LastFitted);
            const auto flux = degrees <= LastFitted
                                  ? fluxOf(degrees)
                                  : last * std::pow(last / fluxOf(LastFitted - 1.0), degrees - LastFitted);
            return flux * std::pow(10.0, 0.4 * filter.sun) * SquareArcseconds * SeaLevel;
        }

        // A value per filter at the bands, linear between the filters' wavelengths and held beyond them
        template <typename Function>
        [[nodiscard]] BandBlocks atBands(const Function& valueOf) noexcept
        {
            BandBlocks bands{Zero<Float8>(), Zero<Float8>()};
            for (auto block = Zero<ASizeT>(); block < bands.size(); ++block)
            {
                const auto wavelengths = bandWavelengths(block);
                bands[block] = Float8(static_cast<Float>(valueOf(Filters.front())));
                for (auto index = One<ASizeT>(); index < Filters.size(); ++index)
                {
                    const auto& lower = Filters[index - One<ASizeT>()];
                    const auto& upper = Filters[index];
                    const auto way = clamp(
                        (wavelengths - Float8(static_cast<Float>(lower.wavelength)))
                            / Float8(static_cast<Float>(upper.wavelength - lower.wavelength)),
                        Zero<Float8>(), One<Float8>()
                    );
                    bands[block] += way * Float8(static_cast<Float>(valueOf(upper) - valueOf(lower)));
                }
            }
            return bands;
        }

        // How much of the air's molecules, its haze and its ozone lies along a way: kilometres at the ground's density
        // (the ozone's: at its densest)
        using Columns3 = Float4;

        // Bruneton's atmosphere (2017): scale heights of 8 and 1.2 km, ozone between 10 and 40 km
        [[nodiscard]] Columns3 columnsOf(const Float8& heights, const Float8& lengths) noexcept
        {
            const auto molecules = exp(heights * Float8(static_cast<Float>(-1.0 / 8.0))) * lengths;
            const auto haze = exp(heights * Float8(static_cast<Float>(-1.0 / 1.2))) * lengths;
            const auto slope = Float8(static_cast<Float>(1.0 / 15.0));
            const auto ozone = max(
                                   min((heights - Float8(static_cast<Float>(10))) * slope,
                                       (Float8(static_cast<Float>(40)) - heights) * slope), Zero<Float8>()
                               ) * lengths;
            return Columns3(horizontalSum(molecules), horizontalSum(haze), horizontalSum(ozone), Zero<Float>());
        }

        // From a height (km) up out of the air, along a line whose lowest point lies at the other one (at most it;
        // below 0 inside the Earth, for a steep one)
        [[nodiscard]] Columns3 columnsUp(const double height, const double lowest) noexcept
        {
            constexpr auto Steps = 16.0;
            if (height >= Top)
            {
                return Zero<Columns3>();
            }
            // the way from the lowest point: steps even in the root of the height above the start are so in the way,
            // near the lowest point too
            const auto wayTo = [&](const Float8& above)
            {
                const auto offset = Float8(static_cast<Float>(height - lowest));
                const auto twice = Float8(static_cast<Float>(2.0 * EarthRadius + height + lowest));
                return sqrt(max((above + offset) * (above + twice), Zero<Float8>()));
            };
            auto columns = Zero<Columns3>();
            const auto span = Float8(static_cast<Float>(Top - height));
            for (auto first = 0; first < 16; first += 8)
            {
                const auto indices = Float8(0, 1, 2, 3, 4, 5, 6, 7) + Float8(static_cast<Float>(first));
                const auto perStep = Float8(static_cast<Float>(1.0 / Steps));
                const auto from = indices * perStep;
                const auto to = (indices + One<Float8>()) * perStep;
                const auto middle = (indices + Half<Float8>()) * perStep;
                columns += columnsOf(
                    middle * middle * span + Float8(static_cast<Float>(height)),
                    wayTo(to * to * span) - wayTo(from * from * span)
                );
            }
            return columns;
        }

        // The air of a turbidity: what a kilometre of each scatters and takes, per band
        struct Air
        {
            BandBlocks molecules, haze, ozone;

            explicit Air(const Float turbidity) noexcept
            {
                // the molecules' (1.24062e-6 / m at a micrometre) and the ozone's cross-sections at the bands (m^2:
                // Bruneton's, of 300 Dobson units; at 320 nm, in the Huggins band, Serdyuchenko et al. 2014 at the
                // ozone layer's 220 K: 2000 times that of 360)
                constexpr auto OzonePerKilometer = 300.0 * 2.687e20 / 15000.0 * 1000.0;
                alignas(YMM_ALIGNMENT) constexpr std::array<Float, 16> CrossSections = [&]
                {
                    constexpr std::array Values{2.7e-24, 1.18e-27, 1.527e-27, 1.582e-26, 7.752e-26, 2.139e-25,
                                                4.266e-25, 5.019e-25, 2.662e-25, 1.209e-25, 5.105e-26};
                    std::array<Float, 16> perKilometer{};
                    for (auto index = std::size_t{}; index < perKilometer.size(); ++index)
                    {
                        const auto value = Values[index < Values.size() ? index : Values.size() - 1];
                        perKilometer[index] = static_cast<Float>(value * OzonePerKilometer);
                    }
                    return perKilometer;
                }();
                const auto vertical = max(
                    static_cast<Float>(0.04608) * turbidity - static_cast<Float>(0.04586), Zero<Float>()
                );
                for (auto block = Zero<ASizeT>(); block < molecules.size(); ++block)
                {
                    const auto micrometers = bandWavelengths(block) * Float8(static_cast<Float>(1e-3));
                    const auto squared = micrometers * micrometers;
                    molecules[block] = Float8(static_cast<Float>(1.24062e-3)) / (squared * squared);
                    haze[block] =
                        Float8(vertical / static_cast<Float>(1.2)) * pow(micrometers, static_cast<Float>(-1.3));
                    ozone[block] = Float8(CrossSections.data() + block * Float8::SIZE);
                }
            }

            [[nodiscard]] Float8 depth(const Columns3& columns, const ASizeT block) const noexcept
            {
                return molecules[block] * Float8(x(columns)) + haze[block] * Float8(y(columns))
                    + ozone[block] * Float8(z(columns));
            }
        };

        // The radiance towards a direction (its height and its cosine to the sun's side about the vertical) of the
        // sunlight that the air scatters once, per the sun's irradiance, with the sun so many radians below the horizon
        [[nodiscard]] BandBlocks
        scatteredOnce(const Air& air, const double sine, const double alongSun, const double depression) noexcept
        {
            constexpr auto Steps = 32;
            constexpr auto Scattered = 0.9;
            constexpr auto Forward = 0.8;
            const auto level = std::sqrt(std::max(1.0 - sine * sine, 0.0)) * alongSun;
            const auto down = std::sin(depression);
            const auto across = std::cos(depression);
            const auto cosine = level * across - sine * down;
            const auto ofMolecules = 3.0 / (16.0 * std::numbers::pi) * (1.0 + cosine * cosine);
            const auto ofHaze = Scattered * (1.0 - Forward * Forward)
                / (4.0 * std::numbers::pi
                   * std::pow(1.0 + Forward * Forward - 2.0 * Forward * cosine, 1.5));
            // the way from the ground to a height
            const auto wayTo = [&](const double height)
            {
                const auto start = EarthRadius * sine;
                return height * (2.0 * EarthRadius + height)
                    / (std::sqrt(start * start + height * (2.0 * EarthRadius + height)) + start);
            };
            BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
            auto before = Zero<Columns3>();
            auto from = 0.0;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto heightAt = [](const double at) { return Top * (at / Steps) * (at / Steps); };
                const auto height = heightAt(step + 0.5);
                const auto to = wayTo(heightAt(step + 1.0));
                const auto length = to - from;
                const auto way = wayTo(height);
                from = to;
                const auto passed = Float4(
                    static_cast<Float>(std::exp(-height / 8.0) * length),
                    static_cast<Float>(std::exp(-height / 1.2) * length),
                    static_cast<Float>(std::max(std::min(height - 10.0, 40.0 - height) / 15.0, 0.0) * length),
                    Zero<Float>()
                );
                const auto toHere = before + passed * Half<Float4>();
                before += passed;
                // the sun's way to the point: past the lowest point of its line where it comes from below
                const auto radius = EarthRadius + height;
                const auto upwards = ((EarthRadius + way * sine) * -down + way * level * across) / radius;
                const auto lowest = radius * std::sqrt(std::max(1.0 - upwards * upwards, 0.0)) - EarthRadius;
                if (upwards < 0.0 && lowest < 0.0)
                {
                    continue;
                }
                const auto up = columnsUp(height, std::min(lowest, height));
                const auto columns =
                    toHere + (upwards < 0.0 ? columnsUp(lowest, lowest) * Two<Float4>() - up : up);
                for (auto block = Zero<ASizeT>(); block < sum.size(); ++block)
                {
                    sum[block] += (air.molecules[block] * Float8(x(passed) * static_cast<Float>(ofMolecules))
                                   + air.haze[block] * Float8(y(passed) * static_cast<Float>(ofHaze)))
                        * exp(-air.depth(columns, block));
                }
            }
            return sum;
        }

        // The table's places: the heights' squares of even steps, and the directions' cosines to the sun's side
        [[nodiscard]] double heightOf(const ASizeT row, const ASizeT rows) noexcept
        {
            const auto root = static_cast<double>(row) / static_cast<double>(rows - One<ASizeT>());
            return root * root;
        }

        [[nodiscard]] double halfSineOf(const ASizeT column, const ASizeT columns) noexcept
        {
            return static_cast<double>(column) / static_cast<double>(columns - One<ASizeT>());
        }

        // How the light of the sky lies over the table's directions with the sun so many radians below the horizon: the
        // light scattered once times the factors that make it its share of the zenith's, and for the rest what the air
        // scatters again of all that light that falls on it from the sky, each with the zenith at its share
        [[nodiscard]] std::vector<BandBlocks, AlignedAllocator<BandBlocks>> distribution(
            const Air& air, const double depression, const BandBlocks& single, const ASizeT rows, const ASizeT columns
        )
        {
            std::vector<BandBlocks, AlignedAllocator<BandBlocks>> once(rows * columns);
            std::vector<Float4, AlignedAllocator<Float4>> towards(rows * columns);
            std::vector<Float> solidAngles(rows * columns);
            for (auto row = Zero<ASizeT>(); row < rows; ++row)
            {
                const auto height = heightOf(row, rows);
                const auto level = std::sqrt(1.0 - height * height);
                const auto last = rows - One<ASizeT>();
                const auto heights = 0.5
                    * (heightOf(min(row + One<ASizeT>(), last), rows)
                       - heightOf(row > Zero<ASizeT>() ? row - One<ASizeT>() : row, rows));
                for (auto column = Zero<ASizeT>(); column < columns; ++column)
                {
                    const auto angleOf = [&](const ASizeT itsColumn)
                    {
                        return 2.0 * std::asin(halfSineOf(min(itsColumn, columns - One<ASizeT>()), columns));
                    };
                    const auto angle = angleOf(column);
                    const auto index = row * columns + column;
                    once[index] = scatteredOnce(air, height, std::cos(angle), depression);
                    towards[index] = Float4(
                        static_cast<Float>(level * std::sin(angle)), static_cast<Float>(height),
                        static_cast<Float>(-level * std::cos(angle)), Zero<Float>()
                    );
                    solidAngles[index] = static_cast<Float>(
                        heights * 0.5
                        * (angleOf(column + One<ASizeT>())
                           - angleOf(column > Zero<ASizeT>() ? column - One<ASizeT>() : column))
                    );
                }
            }
            // (the sky is the same on both sides of the sun)
            const auto again = [&](const Float4& direction)
            {
                BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
                const auto across = x(direction);
                for (auto index = Zero<ASizeT>(); index < once.size(); ++index)
                {
                    const auto& from = towards[index];
                    const auto shared = y(from) * y(direction) + z(from) * z(direction);
                    const auto right = shared + x(from) * across;
                    const auto left = shared - x(from) * across;
                    const auto weight = Float8(solidAngles[index] * (Two<Float>() + right * right + left * left));
                    sum[0] += once[index][0] * weight;
                    sum[1] += once[index][1] * weight;
                }
                // the share of the air along the way that scatters it on (the air mass of Kasten and Young 1989)
                const auto degrees = static_cast<double>(std::asin(y(direction))) * 180.0 / std::numbers::pi;
                const auto mass = static_cast<Float>(
                    1.0 / (static_cast<double>(y(direction)) + 0.50572 * std::pow(degrees + 6.07995, -1.6364))
                );
                const auto vertical = Columns3(static_cast<Float>(8), static_cast<Float>(1.2), Zero<Float>(),
                                               Zero<Float>());
                for (auto block = Zero<ASizeT>(); block < sum.size(); ++block)
                {
                    sum[block] *= One<Float8>() - exp(-air.depth(vertical, block) * Float8(mass));
                }
                return sum;
            };
            const auto zenithOnce = scatteredOnce(air, 1.0, 1.0, depression);
            const auto zenithAgain = again(OneY<Float4>());
            std::vector<BandBlocks, AlignedAllocator<BandBlocks>> all(once.size());
            for (auto index = Zero<ASizeT>(); index < once.size(); ++index)
            {
                const auto more = again(towards[index]);
                for (auto block = Zero<ASizeT>(); block < more.size(); ++block)
                {
                    const auto rest = max(One<Float8>() - single[block] * zenithOnce[block], Zero<Float8>());
                    all[index][block] = single[block] * once[index][block] + rest * more[block] / zenithAgain[block];
                }
            }
            return all;
        }
    }

    Twilight::Twilight(const Float depression, const HosekWilkieSky& horizon)
        : groundFactors{Zero<Float8>(), Zero<Float8>()}, sunDepression(clamp(depression, Zero<Float>(), Deepest))
    {
        constexpr auto FirstMeasured = 5.0;
        // where the sun lights no air any more that is in view, the light of the last that it lit
        constexpr auto LastLit = 14.0;
        const auto air = Air(horizon.turbidity());
        const auto below = static_cast<double>(sunDepression);
        const auto degrees = below * 180.0 / std::numbers::pi;

        // the zenith: its light per that of the horizon's sky, and the factors of what is scattered once in it
        const auto zenithOnce = [&](const double itsDegrees)
        {
            return scatteredOnce(air, 1.0, 1.0, radians(itsDegrees));
        };
        const auto atHorizon = zenithOnce(0.0);
        const auto atFirst = zenithOnce(FirstMeasured);
        const auto now = zenithOnce(std::min(degrees, FirstMeasured));
        const auto measured = atBands(
            [&](const Filter& filter) { return std::log(zenithOf(filter, std::max(degrees, FirstMeasured))); }
        );
        const auto measuredLit = atBands(
            [&](const Filter& filter)
            {
                return std::log(zenithOf(filter, std::clamp(degrees, FirstMeasured, LastLit)));
            }
        );
        const auto measuredFirst =
            atBands([](const Filter& filter) { return std::log(zenithOf(filter, FirstMeasured)); });
        const auto shares = atBands([](const Filter& filter) { return filter.single; });
        const auto ofHorizon = horizon.radiance(OneY<Float4>());
        BandBlocks left;
        BandBlocks single;
        BandBlocks singleAtHorizon;
        for (auto block = Zero<ASizeT>(); block < left.size(); ++block)
        {
            const auto perSun = ofHorizon[block] * Float8(skyExposure()) / sunlight(bandWavelengths(block));
            const auto fallen =
                log(now[block] / atHorizon[block]) / log(atFirst[block] / atHorizon[block]);
            left[block] = exp(measured[block] - measuredFirst[block] + (measuredFirst[block] - log(perSun)) * fallen);
            single[block] = shares[block] / (now[block] * exp(measuredLit[block] - measuredFirst[block]));
            singleAtHorizon[block] = shares[block] / atHorizon[block];
        }

        factors = distribution(air, std::min(below, radians(LastLit)), single, Rows, Columns);
        const auto before = distribution(air, 0.0, singleAtHorizon, Rows, Columns);
        for (auto index = Zero<ASizeT>(); index < factors.size(); ++index)
        {
            for (auto block = Zero<ASizeT>(); block < left.size(); ++block)
            {
                factors[index][block] *= left[block] / before[index][block];
            }
        }

        // what falls on the ground, from directions evenly spread over the sky
        constexpr auto Heights = 12;
        constexpr auto Azimuths = 24;
        BandBlocks sum{Zero<Float8>(), Zero<Float8>()};
        BandBlocks sumBefore{Zero<Float8>(), Zero<Float8>()};
        for (auto height = 0; height < Heights; ++height)
        {
            const auto up = (static_cast<Float>(height) + Half<Float>()) / static_cast<Float>(Heights);
            const auto level = vectorization::sqrt(One<Float>() - up * up);
            for (auto step = 0; step < Azimuths; ++step)
            {
                const auto turn = Two<Float>() * Pi<Float>() * static_cast<Float>(step) / static_cast<Float>(Azimuths);
                const auto direction = Float4(level * std::sin(turn), up, -level * std::cos(turn), Zero<Float>());
                const auto radiance = horizon.radiance(direction);
                const auto itsFactors = above(direction);
                for (auto block = Zero<ASizeT>(); block < sum.size(); ++block)
                {
                    sum[block] += radiance[block] * itsFactors[block] * Float8(up);
                    sumBefore[block] += radiance[block] * Float8(up);
                }
            }
        }
        groundFactors = {sum[0] / sumBefore[0], sum[1] / sumBefore[1]};
    }

    BandBlocks Twilight::above(const Float4& direction) const noexcept
    {
        // the squares of the table's coordinates: the height, and (1 - cos) / 2 of the angle to the sun's side, any at
        // the zenith
        const auto level = max(x(direction) * x(direction) + z(direction) * z(direction), Epsilon<Float>());
        const auto roots = vectorization::sqrt(clamp(
            Float4(y(direction), Half<Float>() + Half<Float>() * z(direction) / vectorization::sqrt(level),
                   Zero<Float>(), Zero<Float>()), Zero<Float4>(), One<Float4>()
        ));
        const auto places = roots
            * Float4(static_cast<Float>(Rows - 1), static_cast<Float>(Columns - 1), Zero<Float>(), Zero<Float>());
        const auto row = min(static_cast<ASizeT>(x(places)), Rows - Two<ASizeT>());
        const auto column = min(static_cast<ASizeT>(y(places)), Columns - Two<ASizeT>());
        const auto down = Float8(x(places) - static_cast<Float>(row));
        const auto along = Float8(y(places) - static_cast<Float>(column));
        const auto* const corner = factors.data() + row * Columns + column;
        BandBlocks result;
        for (auto block = Zero<ASizeT>(); block < result.size(); ++block)
        {
            const auto upper = corner[0][block] + (corner[1][block] - corner[0][block]) * along;
            const auto lower =
                corner[Columns][block] + (corner[Columns + 1][block] - corner[Columns][block]) * along;
            result[block] = upper + (lower - upper) * down;
        }
        return result;
    }

    const BandBlocks& Twilight::ofGround() const noexcept
    {
        return groundFactors;
    }

    Float Twilight::depression() const noexcept
    {
        return sunDepression;
    }
}
