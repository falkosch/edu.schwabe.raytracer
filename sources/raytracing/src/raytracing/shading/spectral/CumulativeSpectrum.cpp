#include "raytracing/shading/spectral/CumulativeSpectrum.h"
#include "../../../stdafx.h"

#include "raytracing/common/in_precision.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/table_lookup.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::spectral
{
    namespace
    {
        static_assert(CumulativeSpectrum::Size % 8 == 0, "the grid is read in blocks of 8 points");

        constexpr ASizeT Blocks = CumulativeSpectrum::Size / 8;

        // The grid points at the visible range's ends
        constexpr auto MinIndex =
            static_cast<ASizeT>((LAMBDA_MIN - CumulativeSpectrum::First) / CumulativeSpectrum::Step);
        constexpr auto MaxIndex =
            static_cast<ASizeT>((LAMBDA_MAX - CumulativeSpectrum::First) / CumulativeSpectrum::Step);
        static_assert(
            CumulativeSpectrum::First + static_cast<Float>(MinIndex) * CumulativeSpectrum::Step == LAMBDA_MIN
                && CumulativeSpectrum::First + static_cast<Float>(MaxIndex) * CumulativeSpectrum::Step == LAMBDA_MAX,
            "the visible range's ends lie on the grid"
        );

        // Where a table's running sum starts, in both directions: at 330 nm
        constexpr auto StartIndex =
            static_cast<ASizeT>((static_cast<Float>(330) - CumulativeSpectrum::First) / CumulativeSpectrum::Step);

        // The grid points of a block of 8
        [[nodiscard]] Float8 gridPoints(const ASizeT block) noexcept
        {
            const auto steps = Float8(
                Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
            return Float8(CumulativeSpectrum::First + static_cast<Float>(8 * block) * CumulativeSpectrum::Step)
                   + steps * Float8(CumulativeSpectrum::Step);
        }
    }

    Float8 CumulativeSpectrum::meanAt(const Float8& wavelengths, const Float halfWidth) const noexcept
    {
        const auto minimum = Float8(LAMBDA_MIN);
        const auto maximum = Float8(LAMBDA_MAX);
        // the double integral of the spectrum mirrored at the range's ends is the table's at the mirrored wavelength
        // plus the mean's quadratic at the wavelength itself (the quadratic of the mean level from LAMBDA_MIN is
        // symmetric about LAMBDA_MIN, and about LAMBDA_MAX once the mirrored spectrum's integral rises on beyond it),
        // whose second difference is the mean level times the half-width squared
        const auto tableAt = [&](const Float8& lambda)
        {
            const auto mirrored = select(
                lambda < minimum, minimum + minimum - lambda, select(lambda > maximum, maximum + maximum - lambda, lambda)
            );
            return lookupTable(doubleIntegral.data(), tableCoordinates(mirrored, First, Step, Size));
        };
        const auto h = Float8(halfWidth);
        const auto secondDifference =
            tableAt(wavelengths + h) - Two<Float8>() * tableAt(wavelengths) + tableAt(wavelengths - h);
        // rounding may leave a little below 0 where the spectrum has nothing
        return max(Zero<Float8>(), secondDifference / (h * h) + Float8(meanLevel));
    }

    Float8 CumulativeSpectrum::meanAt(
        const Float8& wavelengths, const Float halfWidth, const WavelengthRange& range
    ) const noexcept
    {
        if (range.isVisible())
        {
            return meanAt(wavelengths, halfWidth);
        }
        const auto minimum = Float8_64(static_cast<Float_64>(range.first));
        const auto maximum = Float8_64(static_cast<Float_64>(range.last()));
        const auto atMinimum = integralsAt(minimum);
        const auto slope = atMinimum.once - Float8_64(static_cast<Float_64>(integral.front()));
        const auto whole = integralsAt(maximum).once - atMinimum.once;
        // the double integral, from the range's start on, of the spectrum mirrored at the range's ends: the
        // spectrum's own at the mirrored wavelength, and beyond the end what the whole range's integral, twice, adds
        const auto mirroredAt = [&](const Float8_64& lambda)
        {
            const auto beyond = lambda > maximum;
            const auto mirrored = select(
                lambda < minimum, minimum + minimum - lambda, select(beyond, maximum + maximum - lambda, lambda)
            );
            const auto inside = integralsAt(mirrored).twice - atMinimum.twice - (mirrored - minimum) * slope;
            return select(beyond, inside + Two<Float8_64>() * whole * (lambda - maximum), inside);
        };
        const auto center = inPrecision<Float8_64>(wavelengths);
        const auto h = Float8_64(static_cast<Float_64>(halfWidth));
        const auto secondDifference =
            mirroredAt(center + h) - Two<Float8_64>() * mirroredAt(center) + mirroredAt(center - h);
        return max(Zero<Float8>(), inPrecision<Float8>(secondDifference / (h * h)));
    }

    CumulativeSpectrum::Integrals CumulativeSpectrum::integralsAt(const Float8_64& wavelengths) const noexcept
    {
        const auto step = Float8_64(static_cast<Float_64>(Step));
        const auto position = clamp(
            (wavelengths - Float8_64(static_cast<Float_64>(First))) / step, Zero<Float8_64>(),
            Float8_64(static_cast<Float_64>(Size - 1))
        );
        // the last point is the end of the last interval
        const auto index = min(floor(position), Float8_64(static_cast<Float_64>(Size - 2)));
        const auto part = position - index;
        const auto lanes = convert<Int8>(inPrecision<Float8>(index));
        const auto from = inPrecision<Float8_64>(gather(integral.data(), lanes));
        const auto rise = inPrecision<Float8_64>(gather(integral.data() + 1, lanes)) - from;
        const auto base = Float8_64(static_cast<Float_64>(integral.front()));
        return Integrals{
            from + part * rise,
            gather(fullDoubleIntegral.data(), convert<Int8_64>(index))
                + step * part * (from - base + Half<Float8_64>() * part * rise)
        };
    }

    Float8 CumulativeSpectrum::boxMeanAt(const Float8& wavelengths, const Float width) const noexcept
    {
        const auto half = Float8(Half<Float>() * width);
        const auto upper = lookupTable(integral.data(), tableCoordinates(wavelengths + half, First, Step, Size));
        const auto lower = lookupTable(integral.data(), tableCoordinates(wavelengths - half, First, Step, Size));
        return (upper - lower) / Float8(width);
    }

    Float4 CumulativeSpectrum::xyz() const noexcept
    {
        // 400 wavelengths, 8 at a time (a context's lanes, 50 nm apart), each the spectrum's mean over its nm
        constexpr ASizeT Steps = 50;
        auto xs = Zero<Float8>();
        auto ys = Zero<Float8>();
        auto zs = Zero<Float8>();
        auto yBars = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < Steps; ++index)
        {
            const auto wavelengths = wavelengthsAt(LAMBDA_MIN + static_cast<Float>(index) + Half<Float>());
            const auto mean = boxMeanAt(wavelengths, One<Float>());
            const auto [xBar, yBar, zBar] = cmfAt(wavelengths);
            xs += mean * xBar;
            ys += mean * yBar;
            zs += mean * zBar;
            yBars += yBar;
        }
        // the four sums in the lanes of one vector
        const auto terms = transpose(Float4x4(
            lowerHalf(xs) + upperHalf(xs), lowerHalf(ys) + upperHalf(ys), lowerHalf(zs) + upperHalf(zs),
            lowerHalf(yBars) + upperHalf(yBars)
        ));
        const auto sums = (terms.soaX + terms.soaW) + (terms.soaY + terms.soaZ);
        // per the integral of y-bar, which is positive
        return zeroW(sums / wwww(sums));
    }

    CumulativeSpectrum
    CumulativeSpectrum::ofTable(const Float first, const Float step, const std::span<const Float> values) noexcept
    {
        auto spectrum = integrated(first, step, values, false);
        spectrum.normalize();
        return spectrum;
    }

    CumulativeSpectrum
    CumulativeSpectrum::measured(const Float first, const Float step, const std::span<const Float> values) noexcept
    {
        auto spectrum = integrated(first, step, values, true);
        spectrum.integrateAgain();
        return spectrum;
    }

    CumulativeSpectrum CumulativeSpectrum::integrated(
        const Float first, const Float step, const std::span<const Float> values, const bool held
    ) noexcept
    {
        auto spectrum = CumulativeSpectrum();
        if (values.empty() || (values.size() > 1 && !(step > Zero<Float>())))
        {
            return spectrum;
        }
        const auto last = first + step * static_cast<Float>(values.size() - 1);
        // a single value is held everywhere: the lookup takes a table of two
        const std::array single{values.front(), values.front()};
        const auto table = values.size() > 1 ? values : std::span<const Float>(single);
        const auto tableStep = values.size() > 1 ? step : One<Float>();
        // beyond the table its ends' values (the lookup clamps to them) where it is held, else 0
        const auto everywhere = Float8(held ? One<Float>() : Zero<Float>()) > Zero<Float8>();
        // the area of each interval between two grid points, from the table's value just after its start and just
        // before its end (0 beyond the table, which may begin or end with a jump): exact where the table's points lie
        // on the grid, as the CIE's do
        alignas(YMM_ALIGNMENT) std::array<Float, Size> areas;
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto from = gridPoints(block);
            const auto to = from + Float8(Step);
            const auto atFrom = lookupTable(table.data(), tableCoordinates(from, first, tableStep, table.size()));
            const auto atTo = lookupTable(table.data(), tableCoordinates(to, first, tableStep, table.size()));
            const auto after = select(
                (from >= Float8(first) & from < Float8(last)) | everywhere, atFrom, Zero<Float8>()
            );
            const auto before = select(
                (to > Float8(first) & to <= Float8(last)) | everywhere, atTo, Zero<Float8>()
            );
            store((after + before) * Float8(Half<Float>() * Step), areas.data() + 8 * block);
        }
        // a running sum: each point's integral is the one before it and the interval between them, and before the start
        // the one after it less that interval
        for (auto index = StartIndex + One<ASizeT>(); index < Size; ++index)
        {
            spectrum.integral[index] = spectrum.integral[index - 1] + areas[index - 1];
        }
        for (auto index = StartIndex; index > Zero<ASizeT>(); --index)
        {
            spectrum.integral[index - 1] = spectrum.integral[index] - areas[index - 1];
        }
        return spectrum;
    }

    CumulativeSpectrum CumulativeSpectrum::ofLines(const std::span<const SpectralLine> lines) noexcept
    {
        auto spectrum = CumulativeSpectrum();
        // each line as a band of one step around its wavelength: its integral rises across that step
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto points = gridPoints(block);
            auto sum = Zero<Float8>();
            for (const auto& line : lines)
            {
                const auto rise = clamp(
                    (points - Float8(line.wavelength)) / Float8(Step) + Float8(Half<Float>()), Zero<Float8>(),
                    One<Float8>()
                );
                sum = multiplyAdd(rise, Float8(line.power), sum);
            }
            store(sum, spectrum.integral.data() + 8 * block);
        }
        spectrum.normalize();
        return spectrum;
    }

    CumulativeSpectrum CumulativeSpectrum::narrowBand(const Float peak, const Float width) noexcept
    {
        const auto visible = peak >= LAMBDA_MIN && peak <= LAMBDA_MAX;
        if (!(width > Zero<Float>()))
        {
            const auto line = SpectralLine{peak, visible ? One<Float>() : LAMBDA_RANGE};
            return ofLines(std::span(&line, 1));
        }
        auto spectrum = CumulativeSpectrum();
        // the Gaussian's integral: erf of the distance from the peak per sigma * sqrt(2), sigma the width per
        // 2 sqrt(2 ln 2). One by one: the library has no erf, and it is built once per light
        const auto scale = static_cast<Float>(2) * std::sqrt(static_cast<Float>(std::numbers::ln2)) / width;
        for (auto index = Zero<ASizeT>(); index < Size; ++index)
        {
            const auto wavelength = First + static_cast<Float>(index) * Step;
            spectrum.integral[index] = Half<Float>() * (One<Float>() + std::erf(scale * (wavelength - peak)));
        }
        if (visible)
        {
            spectrum.normalize();
            return spectrum;
        }
        // the band's tail ends at the visible range: the integral stays what it is at the nearer end
        const auto nearer = peak < LAMBDA_MIN ? MinIndex : MaxIndex;
        const auto level = spectrum.integral[nearer];
        if (peak < LAMBDA_MIN)
        {
            std::fill(spectrum.integral.begin() + nearer, spectrum.integral.end(), level);
        }
        else
        {
            std::fill(spectrum.integral.begin(), spectrum.integral.begin() + nearer, level);
        }
        const auto power = spectrum.integral.back() - spectrum.integral.front();
        spectrum.scaleIntegral(power > Zero<Float>() ? LAMBDA_RANGE / power : Zero<Float>());
        spectrum.integrateAgain();
        return spectrum;
    }

    void CumulativeSpectrum::normalize() noexcept
    {
        if (const auto luminance = y(xyz()); luminance > Zero<Float>())
        {
            scaleIntegral(One<Float>() / luminance);
        }
        integrateAgain();
    }

    void CumulativeSpectrum::scaleIntegral(const Float factor) noexcept
    {
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            store(Float8(integral.data() + 8 * block) * Float8(factor), integral.data() + 8 * block);
        }
    }

    void CumulativeSpectrum::integrateAgain() noexcept
    {
        // a running sum of the trapezoids of the integral less its value at LAMBDA_MIN (exact: the integral is linear
        // between the grid points), in double precision, less the mean level's quadratic
        const auto base = static_cast<Float_64>(integral[MinIndex]);
        const auto level = (static_cast<Float_64>(integral[MaxIndex]) - base)
            / (static_cast<Float_64>(LAMBDA_MAX) - static_cast<Float_64>(LAMBDA_MIN));
        meanLevel = static_cast<Float>(level);
        const auto step = static_cast<Float_64>(Step);
        auto sum = Zero<Float_64>();
        for (auto index = MinIndex + One<ASizeT>(); index < Size; ++index)
        {
            const auto from = static_cast<Float_64>(integral[index - 1]) - base;
            const auto to = static_cast<Float_64>(integral[index]) - base;
            sum += Half<Float_64>() * step * (from + to);
            const auto distance = step * static_cast<Float_64>(index - MinIndex);
            doubleIntegral[index] = static_cast<Float>(sum - Half<Float_64>() * level * distance * distance);
        }
        const auto first = static_cast<Float_64>(integral.front());
        fullDoubleIntegral.front() = Zero<Float_64>();
        for (auto index = One<ASizeT>(); index < Size; ++index)
        {
            const auto from = static_cast<Float_64>(integral[index - 1]) - first;
            const auto to = static_cast<Float_64>(integral[index]) - first;
            fullDoubleIntegral[index] = fullDoubleIntegral[index - 1] + Half<Float_64>() * step * (from + to);
        }
    }
}
