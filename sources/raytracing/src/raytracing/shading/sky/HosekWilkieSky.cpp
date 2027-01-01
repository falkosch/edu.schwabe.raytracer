#include "raytracing/shading/sky/HosekWilkieSky.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/daylight_beyond.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/table_lookup.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::sky
{
    namespace
    {
        // The bands' first wavelength and their distance (nm)
        constexpr auto FirstBand = 320;
        constexpr auto BandStep = 40;

        // The lanes of the two blocks of bands
        constexpr ASizeT Lanes = 16;

        // The steps over the hero wavelengths of one wavelength step that the luminance averages
        constexpr auto LuminanceSteps = 50;

        // The grid of the sky's irradiance on a surface facing up: the cosine of the zenith angle and the azimuth from
        // the sun's over half the sky (the other half mirrors it)
        constexpr auto IrradianceRows = 256;
        constexpr auto IrradianceColumns = 256;

        // The model's control points per curve over the solar elevation, its turbidities and its albedos
        constexpr ASizeT ControlPoints = 6;
        constexpr ASizeT Turbidities = 10;

        // One of the model's curves (Entries values per control point: the configuration's 9 parameters or the
        // radiance scale) at the solar elevation (radians), blended between the turbidities and albedos around the
        // given ones: the reference's ArHosekSkyModel_CookConfiguration and CookRadianceConfiguration. Once per sky,
        // in double as the reference: the tables are doubles.
        template <ASizeT Entries>
        [[nodiscard]] std::array<double, Entries>
        cook(const double* dataset, const double elevation, const double turbidity, const double albedo) noexcept
        {
            // the quintic Bezier curve in the cube root of the elevation's share of a right angle
            const auto s = std::pow(elevation / (std::numbers::pi / 2.0), 1.0 / 3.0);
            const auto t = 1.0 - s;
            const std::array<double, ControlPoints> weights{t * t * t * t * t,        5.0 * t * t * t * t * s,
                                                            10.0 * t * t * t * s * s, 10.0 * t * t * s * s * s,
                                                            5.0 * t * s * s * s * s,  s * s * s * s * s};
            const auto lower = static_cast<ASizeT>(turbidity);
            const auto remainder = turbidity - static_cast<double>(lower);
            std::array<double, Entries> values{};
            const auto add = [&](const ASizeT albedoIndex, const ASizeT turbidityIndex, const double weight)
            {
                const auto* const curve =
                    dataset + Entries * ControlPoints * (Turbidities * albedoIndex + turbidityIndex);
                for (auto entry = Zero<ASizeT>(); entry < Entries; ++entry)
                {
                    auto value = 0.0;
                    for (auto point = Zero<ASizeT>(); point < ControlPoints; ++point)
                    {
                        value += weights[point] * curve[point * Entries + entry];
                    }
                    values[entry] += weight * value;
                }
            };
            add(0, lower - 1, (1.0 - albedo) * (1.0 - remainder));
            add(1, lower - 1, albedo * (1.0 - remainder));
            if (lower < Turbidities)
            {
                add(0, lower, (1.0 - albedo) * remainder);
                add(1, lower, albedo * remainder);
            }
            return values;
        }

        // The weights of the bands in the luminance of their spectrum
        [[nodiscard]] HosekWilkieSky::BandBlocks luminanceWeights() noexcept
        {
            alignas(YMM_ALIGNMENT) std::array<Float, Lanes> weights{};
            for (auto band = Zero<ASizeT>(); band < HosekWilkieBands; ++band)
            {
                // the band's share of the spectrum at each wavelength: its hat between its neighbours
                alignas(YMM_ALIGNMENT) std::array<Float, Lanes> lanes{};
                lanes[band] = One<Float>();
                const HosekWilkieSky::BandBlocks unit{Float8(lanes.data()), Float8(lanes.data() + 8)};
                auto sum = Zero<Float>();
                for (auto step = 0; step < LuminanceSteps; ++step)
                {
                    const auto wavelengths = spectral::wavelengthsAt(
                        spectral::LAMBDA_MIN
                        + spectral::DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(LuminanceSteps)
                    );
                    const auto yBar = spectral::cmfAt(wavelengths).yBar;
                    sum += horizontalSum(HosekWilkieSky::spectrum(unit, wavelengths) * yBar) / horizontalSum(yBar);
                }
                weights[band] = sum / static_cast<Float>(LuminanceSteps);
            }
            return {Float8(weights.data()), Float8(weights.data() + 8)};
        }

        // The sun's spectrum from 300 nm to where its light beyond the bands is held (sunBeyond), every 10 nm
        [[nodiscard]] std::shared_ptr<const spectral::TabulatedSpectrum>
        sunToSensors(const spectral::TabulatedSpectrum& bands)
        {
            constexpr auto First = static_cast<Float>(300);
            constexpr auto Step = static_cast<Float>(10);
            constexpr ASizeT Blocks = 11;
            const auto steps = Float8(
                Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
            std::vector<Float> values;
            values.reserve(Blocks * Float8::SIZE);
            for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
            {
                const auto wavelengths =
                    Float8(First) + (Float8(static_cast<Float>(block * Float8::SIZE)) + steps) * Float8(Step);
                const auto light = bands.at(wavelengths) * sunBeyond(wavelengths);
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    values.push_back(light[lane]);
                }
            }
            return std::make_shared<const spectral::TabulatedSpectrum>(
                spectral::TabulatedSpectrum{First, Step, std::move(values)}
            );
        }
    }

    HosekWilkieSky::HosekWilkieSky(
        const Float elevationIn, const Float turbidityIn, const std::array<double, HosekWilkieBands>& albedoIn
    )
        : sunElevation(clamp(elevationIn, Zero<Float>(), Half<Float>() * Pi<Float>())),
          sunTurbidity(clamp(turbidityIn, One<Float>(), static_cast<Float>(Turbidities))), groundAlbedo(albedoIn)
    {
        for (auto& albedo : groundAlbedo)
        {
            albedo = std::clamp(albedo, 0.0, 1.0);
        }
        const auto elevation = static_cast<double>(sunElevation);
        const auto turbidity = static_cast<double>(sunTurbidity);

        // the parameters per band in lanes: [parameter][lane], the lanes beyond the last band repeating it
        constexpr ASizeT ParameterCount = 11;
        alignas(YMM_ALIGNMENT) std::array<std::array<Float, Lanes>, ParameterCount> lanes{};
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto band = std::min(lane, HosekWilkieBands - One<ASizeT>());
            const auto configuration =
                cook<9>(HosekWilkieConfigurations[band].data(), elevation, turbidity, groundAlbedo[band]);
            const auto scale = cook<1>(HosekWilkieRadiances[band].data(), elevation, turbidity, groundAlbedo[band]);
            for (auto parameter = Zero<ASizeT>(); parameter < 8; ++parameter)
            {
                lanes[parameter][lane] = static_cast<Float>(configuration[parameter]);
            }
            const auto i = configuration[8];
            lanes[8][lane] = static_cast<Float>((1.0 - i) * (1.0 - i));
            lanes[9][lane] = static_cast<Float>(2.0 * i);
            lanes[10][lane] = static_cast<Float>(scale[0]);
        }
        for (auto block = Zero<ASizeT>(); block < blocks.size(); ++block)
        {
            const auto at = [&](const ASizeT parameter)
            {
                return Float8(lanes[parameter].data() + 8 * block);
            };
            blocks[block] = Parameters{at(0), at(1), at(2), at(3), at(4), at(5), at(6), at(7), at(8), at(9), at(10)};
        }

        sun = Float4(Zero<Float>(), std::sin(sunElevation), -std::cos(sunElevation), Zero<Float>());

        // the sky's irradiance on a surface facing up: its radiance times the cosine over the cosine and the azimuth
        // (dw = d cos d phi), at the middle of each cell, half the sky doubled; the rows apart, summed in order
        // the cosine to the sun of a direction at the zenith angle theta and the azimuth phi from the sun's:
        // cos theta sin e + sin theta cos e cos phi, the cosines of the azimuths once
        std::array<Float, IrradianceColumns> azimuthCosines{};
        for (auto column = Zero<ASizeT>(); column < azimuthCosines.size(); ++column)
        {
            azimuthCosines[column] = std::cos(
                Pi<Float>() * (static_cast<Float>(column) + Half<Float>()) / static_cast<Float>(IrradianceColumns)
            );
        }
        const auto sunSine = y(sun);
        const auto sunCosine = -z(sun);
        std::vector<BandBlocks> rows(IrradianceRows);
#pragma omp parallel for
        for (int row = 0; row < IrradianceRows; ++row)
        {
            const auto cosTheta = (static_cast<Float>(row) + Half<Float>()) / static_cast<Float>(IrradianceRows);
            const auto sinTheta = std::sqrt(One<Float>() - cosTheta * cosTheta);
            auto sum = BandBlocks{Zero<Float8>(), Zero<Float8>()};
            for (const auto azimuthCosine : azimuthCosines)
            {
                const auto radiance = skyRadiance(cosTheta, cosTheta * sunSine + sinTheta * sunCosine * azimuthCosine);
                sum[0] += radiance[0];
                sum[1] += radiance[1];
            }
            const auto weight = Float8(cosTheta);
            rows[static_cast<ASizeT>(row)] = {sum[0] * weight, sum[1] * weight};
        }
        skyHorizontal = {Zero<Float8>(), Zero<Float8>()};
        for (const auto& row : rows)
        {
            skyHorizontal[0] += row[0];
            skyHorizontal[1] += row[1];
        }
        const auto cell = Float8(
            Two<Float>() * Pi<Float>() / static_cast<Float>(IrradianceRows) / static_cast<Float>(IrradianceColumns)
        );
        skyHorizontal = {skyHorizontal[0] * cell, skyHorizontal[1] * cell};

        // the sun's irradiance facing it: the disc's mean radiance times its solid angle, 2 pi (1 - cos r)
        const auto halfSine = std::sin(SolarRadius / 2.0);
        const auto solidAngle = 4.0 * std::numbers::pi * halfSine * halfSine;
        alignas(YMM_ALIGNMENT) std::array<Float, Lanes> sunLanes{};
        std::vector<Float> sunValues(HosekWilkieBands);
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto band = std::min(lane, HosekWilkieBands - One<ASizeT>());
            sunLanes[lane] =
                static_cast<Float>(solarRadiance(band, sunTurbidity, elevation) * meanLimbDarkening(band) * solidAngle);
            if (lane < HosekWilkieBands)
            {
                sunValues[lane] = sunLanes[lane];
            }
        }
        auto sunTable = spectral::TabulatedSpectrum{
            static_cast<Float>(FirstBand), static_cast<Float>(BandStep), std::move(sunValues)
        };
        sunTable.toSensors = sunToSensors(sunTable);
        sunLight = std::make_shared<const spectral::TabulatedSpectrum>(std::move(sunTable));
        const auto sine = Float8(std::sin(sunElevation));
        sunHorizontal = {Float8(sunLanes.data()) * sine, Float8(sunLanes.data() + 8) * sine};

        // the ground: Lambertian, lit by the sky and the sun
        alignas(YMM_ALIGNMENT) std::array<Float, Lanes> albedoLanes{};
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            albedoLanes[lane] = static_cast<Float>(groundAlbedo[std::min(lane, HosekWilkieBands - One<ASizeT>())]);
        }
        const auto perPi = Float8(ReciprocalPi<Float>());
        ground = {
            Float8(albedoLanes.data()) * (skyHorizontal[0] + sunHorizontal[0]) * perPi,
            Float8(albedoLanes.data() + 8) * (skyHorizontal[1] + sunHorizontal[1]) * perPi
        };
        groundLuminance = luminanceOf(ground);
    }

    HosekWilkieSky::BandBlocks HosekWilkieSky::skyRadiance(const Float cosTheta, const Float cosGamma) const noexcept
    {
        // the angle from the sun, and its cosine within [-1, 1]: one acos per direction (no vector function for one
        // value), shared by the blocks
        const auto clamped = clamp(cosGamma, NegativeOne<Float>(), One<Float>());
        const auto gamma = Float8(std::acos(clamped));
        const auto cosine = Float8(clamped);
        const auto rayleigh = cosine * cosine;
        const auto zenith = Float8(std::sqrt(max(cosTheta, Zero<Float>())));
        const auto horizon = Float8(One<Float>() / (max(cosTheta, Zero<Float>()) + static_cast<Float>(0.01)));
        // the mie term's denominator 1 + I^2 - 2 I cos gamma as (1 - I)^2 + 2 I (1 - cos gamma), which doesn't cancel
        // near the sun
        const auto awayFromSun = One<Float8>() - cosine;
        BandBlocks radiance;
        for (auto block = Zero<ASizeT>(); block < blocks.size(); ++block)
        {
            const auto& p = blocks[block];
            const auto denominator = p.mieBase + p.mieTwiceI * awayFromSun;
            const auto mie = (One<Float8>() + rayleigh) / (denominator * sqrt(denominator));
            radiance[block] = (One<Float8>() + p.a * exp(p.b * horizon))
                              * (p.c + p.d * exp(p.e * gamma) + p.f * rayleigh + p.g * mie + p.h * zenith) * p.scale;
        }
        return radiance;
    }

    HosekWilkieSky::BandBlocks HosekWilkieSky::radiance(const Float4& direction) const noexcept
    {
        // a branch, not a select: the ground skips the sky's exponentials
        if (y(direction) > Zero<Float>())
        {
            return skyRadiance(y(direction), dot3(direction, sun));
        }
        return ground;
    }

    Float HosekWilkieSky::luminance(const Float4& direction) const noexcept
    {
        return y(direction) > Zero<Float>() ? luminanceOf(skyRadiance(y(direction), dot3(direction, sun)))
                                            : groundLuminance;
    }

    const HosekWilkieSky::BandBlocks& HosekWilkieSky::skyIrradiance() const noexcept
    {
        return skyHorizontal;
    }

    const HosekWilkieSky::BandBlocks& HosekWilkieSky::sunIrradiance() const noexcept
    {
        return sunHorizontal;
    }

    const std::shared_ptr<const spectral::TabulatedSpectrum>& HosekWilkieSky::sunSpectrum() const noexcept
    {
        return sunLight;
    }

    Float4 HosekWilkieSky::sunDirection() const noexcept
    {
        return sun;
    }

    Float HosekWilkieSky::elevation() const noexcept
    {
        return sunElevation;
    }

    Float HosekWilkieSky::turbidity() const noexcept
    {
        return sunTurbidity;
    }

    const std::array<double, HosekWilkieBands>& HosekWilkieSky::albedo() const noexcept
    {
        return groundAlbedo;
    }

    Float8 HosekWilkieSky::spectrum(const BandBlocks& bands, const Float8& wavelengths) noexcept
    {
        // the bands as a table for the lanes' lookups
        alignas(YMM_ALIGNMENT) std::array<Float, Lanes> table;
        store(bands[0], table.data());
        store(bands[1], table.data() + 8);
        return spectral::lookupTable(
            table.data(), spectral::tableCoordinates(
                              wavelengths, static_cast<Float>(FirstBand), static_cast<Float>(BandStep), HosekWilkieBands
                          )
        );
    }

    Float HosekWilkieSky::luminanceOf(const BandBlocks& bands) noexcept
    {
        static const auto Weights = luminanceWeights();
        return horizontalSum(bands[0] * Weights[0] + bands[1] * Weights[1]);
    }

    double HosekWilkieSky::solarRadiance(const ASizeT band, const Float turbidity, const double elevation) noexcept
    {
        // the reference's arhosekskymodel_sr_internal: cubic pieces in the elevation, the breaks at the cubes of
        // even steps in the elevation's share of a right angle
        constexpr ASizeT Pieces = 45;
        constexpr ASizeT Order = 4;
        const auto position = std::min(
            static_cast<ASizeT>(std::pow(2.0 * elevation / std::numbers::pi, 1.0 / 3.0) * static_cast<double>(Pieces)),
            Pieces - One<ASizeT>()
        );
        const auto step = static_cast<double>(position) / static_cast<double>(Pieces);
        const auto x = elevation - step * step * step * (std::numbers::pi / 2.0);
        const auto piece = [&](const ASizeT turbidityIndex)
        {
            const auto* const c = HosekWilkieSolarRadiances[band].data() + Order * (Pieces * turbidityIndex + position);
            return c[3] + x * c[2] + x * x * c[1] + x * x * x * c[0];
        };
        // between the turbidities around the given one, the last pair at 10
        const auto t = static_cast<double>(turbidity);
        auto lower = static_cast<ASizeT>(t) - One<ASizeT>();
        auto fraction = t - static_cast<double>(lower + One<ASizeT>());
        if (lower == Turbidities - One<ASizeT>())
        {
            lower = Turbidities - Two<ASizeT>();
            fraction = 1.0;
        }
        return (1.0 - fraction) * piece(lower) + fraction * piece(lower + One<ASizeT>());
    }

    double HosekWilkieSky::meanLimbDarkening(const ASizeT band) noexcept
    {
        // the polynomial's terms mu^k over the disc: mu = sqrt(1 - s^2) at the share s of the radius, the area 2 s ds,
        // so each term's mean is 2 / (k + 2)
        const auto& coefficients = HosekWilkieLimbDarkening[band];
        auto mean = 0.0;
        for (auto k = Zero<ASizeT>(); k < coefficients.size(); ++k)
        {
            mean += coefficients[k] * 2.0 / (static_cast<double>(k) + 2.0);
        }
        return mean;
    }

    double HosekWilkieSky::limbDarkeningAt(const ASizeT band, const double mu) noexcept
    {
        const auto& coefficients = HosekWilkieLimbDarkening[band];
        auto value = coefficients.back();
        for (auto k = coefficients.size() - One<ASizeT>(); k > Zero<ASizeT>(); --k)
        {
            value = value * mu + coefficients[k - One<ASizeT>()];
        }
        return value;
    }

    HosekWilkieSky::LimbDarkening
    HosekWilkieSky::limbDarkening(const Float8& wavelengths, const Float angularRadius) noexcept
    {
        // The means of mu^k over the disc's solid angle. With a the sine of the angular radius and s the sine of the
        // angle from the middle over a, the solid angle is a^2 s ds / sqrt(1 - a^2 s^2), and with mu^2 = 1 - s^2 that
        // is mu dmu / sqrt(1 - a^2 + a^2 mu^2): for a small disc mu dmu, the projected area's 2 / (k + 2) of
        // meanLimbDarkening. By Simpson's rule (the integrand is smooth, but for a disc that fills half the sky)
        constexpr ASizeT Steps = 256;
        const auto sine = std::sin(std::clamp(static_cast<double>(angularRadius), 0.0, std::numbers::pi / 2.0));
        const auto sineSquared = sine * sine;
        std::array<double, 7> sums{};
        for (auto step = Zero<ASizeT>(); step <= Steps; ++step)
        {
            const auto mu = static_cast<double>(step) / static_cast<double>(Steps);
            const auto weight = step == Zero<ASizeT>() || step == Steps ? 1.0 : step % 2 == 1 ? 4.0 : 2.0;
            // (mu for the disc that fills half the sky, where the root is mu itself: 0 / 0 at the rim)
            const auto root = std::sqrt(1.0 - sineSquared + sineSquared * mu * mu);
            auto term = weight * (root > 0.0 ? mu / root : 1.0);
            // sums[0] is the solid angle, sums[k + 1] the integral of mu^k
            sums[0] += term;
            for (auto k = One<ASizeT>(); k < sums.size(); ++k)
            {
                sums[k] += term;
                term *= mu;
            }
        }
        // each band's coefficients over its mean, as tables for the lanes' lookups
        alignas(YMM_ALIGNMENT) std::array<std::array<Float, Lanes>, 6> tables;
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto& coefficients = HosekWilkieLimbDarkening[std::min(lane, HosekWilkieBands - One<ASizeT>())];
            auto mean = 0.0;
            for (auto k = Zero<ASizeT>(); k < coefficients.size(); ++k)
            {
                mean += coefficients[k] * sums[k + 1] / sums[0];
            }
            for (auto k = Zero<ASizeT>(); k < coefficients.size(); ++k)
            {
                tables[k][lane] = static_cast<Float>(coefficients[k] / mean);
            }
        }
        const auto coordinates = spectral::tableCoordinates(
            wavelengths, static_cast<Float>(FirstBand), static_cast<Float>(BandStep), HosekWilkieBands
        );
        LimbDarkening darkening;
        for (auto k = Zero<ASizeT>(); k < darkening.size(); ++k)
        {
            darkening[k] = spectral::lookupTable(tables[k].data(), coordinates);
        }
        return darkening;
    }
}
