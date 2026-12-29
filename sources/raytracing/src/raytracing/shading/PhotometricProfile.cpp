#include "raytracing/shading/PhotometricProfile.h"
#include "../../stdafx.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The numbers of an LM-63 file's data, separated by white space or commas
        class NumberReader
        {
            std::string_view text;

        public:
            explicit NumberReader(const std::string_view textIn) noexcept : text(textIn)
            {
            }

            // The next number; none at the end or where the text isn't a finite one (from_chars reads nan and inf too)
            [[nodiscard]] std::optional<Float> next() noexcept
            {
                const auto start = text.find_first_not_of(" \t\r\n,");
                if (start == std::string_view::npos)
                {
                    return std::nullopt;
                }
                text.remove_prefix(start);
                auto value = Zero<Float>();
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                if (error != std::errc{} || !std::isfinite(value))
                {
                    return std::nullopt;
                }
                text.remove_prefix(static_cast<ASizeT>(end - text.data()));
                return value;
            }

            // The next number as a count, at least 1; none where it isn't one or the text can't hold as many numbers
            [[nodiscard]] std::optional<ASizeT> nextCount() noexcept
            {
                const auto value = next();
                if (!value || !(*value >= One<Float>()) || !(*value <= static_cast<Float>(text.size())))
                {
                    return std::nullopt;
                }
                return static_cast<ASizeT>(*value);
            }

            // The next count of numbers into the list; false where they don't read
            [[nodiscard]] bool read(const ASizeT count, std::vector<Float>& values) noexcept
            {
                if (count > text.size())
                {
                    return false;
                }
                values.resize(count);
                for (auto& value : values)
                {
                    const auto number = next();
                    if (!number)
                    {
                        return false;
                    }
                    value = *number;
                }
                return true;
            }
        };

        // Whether the angles, in degrees, ascend within a full turn to either side
        [[nodiscard]] bool areAngles(const std::vector<Float>& angles) noexcept
        {
            constexpr auto FullTurn = static_cast<Float>(360);
            return std::ranges::is_sorted(angles) && angles.front() >= -FullTurn && angles.back() <= FullTurn;
        }

        // The tilt data: the lamp's geometry in the luminaire (not needed: the angles are the luminaire's), the count
        // of angles, the angles and the lamp's factors there; false where they don't read
        [[nodiscard]] bool
        readTilt(NumberReader& reader, std::vector<Float>& angles, std::vector<Float>& factors) noexcept
        {
            if (!reader.next())
            {
                return false;
            }
            const auto count = reader.nextCount();
            return count && reader.read(*count, angles) && reader.read(*count, factors)
                && areAngles(angles);
        }

        // Where 8 values fall among the ascending angles: the index of the interval's start (0 to count - 2) and the
        // share of the way through it (0 to 1), the lanes compared with each angle in turn
        void intervals(const std::vector<Float>& angles, const Float8& values, Float8& starts, Float8& shares) noexcept
        {
            const auto count = angles.size();
            if (count < 2)
            {
                starts = Zero<Float8>();
                shares = Zero<Float8>();
                return;
            }
            auto passed = Zero<Float8>();
            for (auto index = One<ASizeT>(); index + 1 < count; ++index)
            {
                passed += select(values >= Float8(angles[index]), One<Float8>(), Zero<Float8>());
            }
            starts = passed;
            // The intervals' ends, gathered. Selects of each angle in the loop above instead made the Photometric
            // scene's render 10 % slower (4.84 s against 4.38 s on one core, the least of 7 runs each).
            const auto at = convert<Int8>(passed);
            const auto lows = gather(angles.data(), at);
            const auto highs = gather(angles.data() + 1, at);
            const auto widths = highs - lows;
            shares = clamp(
                (values - lows) / select(widths > Zero<Float8>(), widths, One<Float8>()), Zero<Float8>(),
                One<Float8>()
            );
        }

        constexpr auto Degrees = static_cast<Float>(180);

        // How far beyond the listed angles, in degrees, a direction still counts as at their end: its rounding
        constexpr auto AngleTolerance = static_cast<Float>(1e-3);

        // Whether the values lie within the ascending angles
        auto within(const std::vector<Float>& angles, const Float8& values) noexcept
        {
            return (values >= Float8(angles.front() - AngleTolerance))
                & (values <= Float8(angles.back() + AngleTolerance));
        }

        // The angle of the point (x, y) from the x axis in degrees
        Float8 angles(const Float8& alongX, const Float8& alongY) noexcept
        {
            return atan2(alongX, alongY) * Float8(Degrees / Pi<Float>());
        }

        // The other leg of unit directions with the component
        Float8 complement(const Float8& component) noexcept
        {
            return vectorization::sqrt(max(One<Float8>() - component * component, Zero<Float8>()));
        }

        // The lengths an LM-63 file gives in feet (its units type 1; 2 are metres)
        constexpr auto MetresPerFoot = static_cast<Float>(0.3048);

        // Whether the file's first lines name LM-63-2002 or a later version (IESNA:LM-63-2002, IES:LM-63-2019), whose
        // luminous openings read differently than those of LM-63-1995 (IESNA:LM-63-1995), 1991 (IESNA91) and 1986 (no
        // such line)
        [[nodiscard]] bool isSince2002(const std::string_view keywords) noexcept
        {
            constexpr std::string_view Standard = "LM-63-";
            const auto found = keywords.find(Standard);
            if (found == std::string_view::npos)
            {
                return false;
            }
            const auto digits = keywords.substr(found + Standard.size());
            auto year = 0;
            const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), year);
            return error == std::errc{} && year >= 2002;
        }
    }

    std::expected<PhotometricProfile, std::string>
    PhotometricProfile::parse(const std::string_view text, const TiltFile& tiltFile)
    {
        // the keywords up to the TILT line: no tilt, its data included or in a file of its own
        const auto tilt = text.find("TILT=");
        if (tilt == std::string_view::npos)
        {
            return std::unexpected("no TILT= line");
        }
        const auto lineEnd = std::min(text.find('\n', tilt), text.size());
        auto tiltValue = text.substr(tilt + 5, lineEnd - tilt - 5);
        while (!tiltValue.empty() && (tiltValue.back() == '\r' || tiltValue.back() == ' '))
        {
            tiltValue.remove_suffix(1);
        }
        NumberReader reader{text.substr(std::min(lineEnd + 1, text.size()))};
        PhotometricProfile profile;
        if (tiltValue == "INCLUDE")
        {
            if (!readTilt(reader, profile.tiltAngles, profile.tiltFactors))
            {
                return std::unexpected("its tilt data doesn't read");
            }
        }
        else if (tiltValue != "NONE" && tiltFile)
        {
            if (const auto data = tiltFile(tiltValue))
            {
                if (NumberReader tiltReader{*data}; !readTilt(tiltReader, profile.tiltAngles, profile.tiltFactors))
                {
                    return std::unexpected("the data of its tilt file '" + std::string{tiltValue} + "' doesn't read");
                }
            }
        }

        // lamps, lumens per lamp, the candela multiplier, the counts of vertical and horizontal angles, the type of
        // photometry, the units, the luminous opening's width, length and height; the ballast factor, a future use, the
        // input watts
        std::vector<Float> numbers;
        if (!reader.read(3, numbers))
        {
            return std::unexpected("no lamps, lumens and multiplier");
        }
        const auto multiplier = numbers[2];
        const auto verticalCount = reader.nextCount();
        const auto horizontalCount = reader.nextCount();
        if (!verticalCount || !horizontalCount || !reader.read(8, numbers))
        {
            return std::unexpected("no counts of angles, photometry type and luminous opening");
        }
        constexpr std::array types{PhotometryType::C, PhotometryType::B, PhotometryType::A};
        const auto type = std::ranges::find(types, numbers[0], [](const PhotometryType known)
        {
            return static_cast<Float>(static_cast<int>(known));
        });
        if (type == types.end())
        {
            return std::unexpected("its photometry type is none of 1 (C), 2 (B) and 3 (A)");
        }
        profile.photometry = *type;
        profile.luminousOpening = PhotometricOpening::of(
            numbers[2], numbers[3], numbers[4], numbers[1] == One<Float>() ? MetresPerFoot : One<Float>(),
            isSince2002(text.substr(0, tilt))
        );
        if (!reader.read(*verticalCount, profile.verticalAngles)
            || !reader.read(*horizontalCount, profile.horizontalAngles)
            || !reader.read(*verticalCount * *horizontalCount, profile.values))
        {
            return std::unexpected("too few angles and intensities, or one that is no number");
        }
        if (!areAngles(profile.verticalAngles) || !areAngles(profile.horizontalAngles))
        {
            return std::unexpected("its angles don't ascend within a full turn");
        }
        // per the peak (the multiplier and the lamps cancel)
        auto peak = Zero<Float>();
        for (const auto value : profile.values)
        {
            peak = std::max(peak, value * multiplier);
        }
        if (!(peak > Zero<Float>()) || !std::isfinite(peak))
        {
            return std::unexpected("its largest intensity isn't a number above 0");
        }
        for (auto& value : profile.values)
        {
            value = std::max(value * multiplier / peak, Zero<Float>());
        }
        profile.boundOpeningRadiance();
        return profile;
    }

    void PhotometricProfile::boundOpeningRadiance() noexcept
    {
        // A direction's cosine to the axis: of type C's vertical angle; types B's and A's angles are a latitude and a
        // longitude about a line across the axis, their cosines' product. Once per file.
        const auto beam = photometry != PhotometryType::C;
        const auto radians = Pi<Float>() / Degrees;
        // how far behind the axis's plane a direction counts as behind it: beyond a vertical angle of 90 degrees'
        // rounding
        constexpr auto BehindCosine = static_cast<Float>(-1e-3);
        // The table's cells at points a quarter of a degree apart (half a degree along both of a beam's angles), the
        // values mixed as the lookup mixes them: between the table's angles the cosine falls where the values may
        // not, and the largest ratio lies inside (a value that falls to 0 at 90 degrees, as the cosine does, has it
        // before). Type C's cosine doesn't change along the horizontal angle, where its values are linear: the
        // largest lie at the table's angles. Where the cosine reaches its limit between two points, the ratio is up
        // to 2 % more than at them.
        const auto verticalStep = beam ? Half<Float>() : static_cast<Float>(0.25);
        const auto horizontalStep = Half<Float>();
        const auto stepsOf = [](const Float span, const Float step) noexcept
        {
            return std::max(static_cast<ASizeT>(std::ceil(span / step)), One<ASizeT>());
        };
        const auto verticalCount = verticalAngles.size();
        const auto horizontalCount = horizontalAngles.size();
        radianceBound = Zero<Float>();
        behind = false;
        edgeOn = false;
        for (auto horizontal = Zero<ASizeT>(); horizontal < horizontalCount; ++horizontal)
        {
            const auto nextHorizontal = std::min(horizontal + One<ASizeT>(), horizontalCount - One<ASizeT>());
            const auto horizontalSpan = horizontalAngles[nextHorizontal] - horizontalAngles[horizontal];
            const auto horizontalSteps = beam ? stepsOf(horizontalSpan, horizontalStep) : One<ASizeT>();
            for (auto vertical = Zero<ASizeT>(); vertical < verticalCount; ++vertical)
            {
                const auto nextVertical = std::min(vertical + One<ASizeT>(), verticalCount - One<ASizeT>());
                const auto verticalSpan = verticalAngles[nextVertical] - verticalAngles[vertical];
                const auto verticalSteps = stepsOf(verticalSpan, verticalStep);
                // the cell's corners: this and the next vertical angle, of this and of the next horizontal one
                const auto value = values[horizontal * verticalCount + vertical];
                const auto nextValue = values[horizontal * verticalCount + nextVertical];
                const auto besideValue = values[nextHorizontal * verticalCount + vertical];
                const auto besideNextValue = values[nextHorizontal * verticalCount + nextVertical];
                for (auto across = Zero<ASizeT>(); across <= horizontalSteps; ++across)
                {
                    const auto acrossShare = static_cast<Float>(across) / static_cast<Float>(horizontalSteps);
                    const auto horizontalAngle = multiplyAdd(horizontalSpan, acrossShare, horizontalAngles[horizontal]);
                    const auto horizontalCosine = beam ? std::cos(horizontalAngle * radians) : One<Float>();
                    const auto start = multiplyAdd(besideValue - value, acrossShare, value);
                    const auto finish = multiplyAdd(besideNextValue - nextValue, acrossShare, nextValue);
                    for (auto along = Zero<ASizeT>(); along <= verticalSteps; ++along)
                    {
                        const auto alongShare = static_cast<Float>(along) / static_cast<Float>(verticalSteps);
                        const auto verticalAngle = multiplyAdd(verticalSpan, alongShare, verticalAngles[vertical]);
                        const auto cosine = horizontalCosine * std::cos(verticalAngle * radians);
                        const auto mixed = multiplyAdd(finish - start, alongShare, start);
                        radianceBound = std::max(
                            radianceBound, mixed / std::max(vectorization::abs(cosine), MinOpeningCosine)
                        );
                        behind = behind || (mixed > Zero<Float>() && cosine < BehindCosine);
                        edgeOn = edgeOn || (mixed > Zero<Float>() && vectorization::abs(cosine) < MinOpeningCosine);
                    }
                }
            }
        }
    }

    Float8 PhotometricProfile::intensities(const Float8& alongAxis, const Float8& acrossU, const Float8& acrossV) const
        noexcept
    {
        Float8 verticals, horizontals;
        auto listed = Zero<Float8>() <= Zero<Float8>();
        if (photometry == PhotometryType::C)
        {
            // gamma, the angle from the axis; C around it in [0, 360)
            const auto cosines = clamp(alongAxis, NegativeOne<Float8>(), One<Float8>());
            verticals = angles(cosines, complement(cosines));
            const auto turns = angles(acrossU, acrossV);
            horizontals = select(turns < Zero<Float8>(), turns + Float8(static_cast<Float>(360)), turns);

            // the symmetry the horizontal angles tell: about the axis, both vertical planes, the plane C 0-180, C
            // 90-270
            const auto first = horizontalAngles.front();
            const auto last = horizontalAngles.back();
            if (horizontalAngles.size() == 1)
            {
                horizontals = Zero<Float8>();
            }
            else if (last <= static_cast<Float>(90))
            {
                const auto half = select(
                    horizontals >= Float8(static_cast<Float>(180)), horizontals - Float8(static_cast<Float>(180)),
                    horizontals
                );
                horizontals =
                    select(half > Float8(static_cast<Float>(90)), Float8(static_cast<Float>(180)) - half, half);
            }
            else if (last <= static_cast<Float>(180))
            {
                horizontals = select(
                    horizontals > Float8(static_cast<Float>(180)), Float8(static_cast<Float>(360)) - horizontals,
                    horizontals
                );
            }
            else if (first >= static_cast<Float>(90) && last <= static_cast<Float>(270))
            {
                horizontals = select(
                    horizontals < Float8(static_cast<Float>(90)), Float8(static_cast<Float>(180)) - horizontals,
                    horizontals
                );
                horizontals = select(
                    horizontals > Float8(static_cast<Float>(270)), Float8(static_cast<Float>(540)) - horizontals,
                    horizontals
                );
            }
        }
        else
        {
            // the latitude and the longitude about the line across the beam: the side (to the right as the beam goes)
            // for type B, up for type A
            const auto upright = photometry == PhotometryType::A;
            const auto right = -acrossU;
            const auto towardsPole = clamp(select(upright, acrossV, right), NegativeOne<Float8>(), One<Float8>());
            const auto latitudes = angles(complement(towardsPole), towardsPole);
            const auto longitudes = angles(alongAxis, select(upright, right, acrossV));
            verticals = select(upright, latitudes, longitudes);
            horizontals = select(upright, longitudes, latitudes);

            // angles listed from 0 on: both sides alike
            verticals = select(verticalAngles.front() >= Zero<Float>(), vectorization::abs(verticals), verticals);
            horizontals =
                select(horizontalAngles.front() >= Zero<Float>(), vectorization::abs(horizontals), horizontals);
            if (horizontalAngles.size() > 1)
            {
                listed = within(horizontalAngles, horizontals);
            }
        }

        Float8 verticalStarts, verticalShares, horizontalStarts, horizontalShares;
        intervals(verticalAngles, verticals, verticalStarts, verticalShares);
        intervals(horizontalAngles, horizontals, horizontalStarts, horizontalShares);

        // the four values around each lane, gathered, then mixed
        const auto verticalCount = verticalAngles.size();
        const auto verticalStep = verticalCount > 1 ? One<ASizeT>() : Zero<ASizeT>();
        const auto horizontalStep = horizontalAngles.size() > 1 ? verticalCount : Zero<ASizeT>();
        const auto firsts =
            convert<Int8>(horizontalStarts * Float8(static_cast<Float>(verticalCount)) + verticalStarts);
        const auto* const table = values.data();
        const auto lowStart = gather(table, firsts);
        const auto highStart = gather(table + horizontalStep, firsts);
        const auto low = multiplyAdd(gather(table + verticalStep, firsts) - lowStart, verticalShares, lowStart);
        const auto high = multiplyAdd(
            gather(table + horizontalStep + verticalStep, firsts) - highStart, verticalShares, highStart
        );
        const auto mixed = multiplyAdd(high - low, horizontalShares, low);
        return select(listed & within(verticalAngles, verticals), mixed, Zero<Float8>());
    }

    Float PhotometricProfile::tiltFactor(const Float degrees) const noexcept
    {
        if (tiltAngles.empty())
        {
            return One<Float>();
        }
        const auto tilt = tiltAngles.back() <= static_cast<Float>(90) && degrees > static_cast<Float>(90)
                              ? Degrees - degrees
                              : degrees;
        Float8 starts, shares;
        intervals(tiltAngles, Float8(tilt), starts, shares);
        const auto start = static_cast<ASizeT>(x1(starts));
        const auto next = std::min(start + One<ASizeT>(), tiltFactors.size() - One<ASizeT>());
        return multiplyAdd(tiltFactors[next] - tiltFactors[start], x1(shares), tiltFactors[start]);
    }

    PhotometryType PhotometricProfile::type() const noexcept
    {
        return photometry;
    }

    const PhotometricOpening& PhotometricProfile::opening() const noexcept
    {
        return luminousOpening;
    }

    Float PhotometricProfile::openingRadianceBound() const noexcept
    {
        return radianceBound;
    }

    bool PhotometricProfile::lightsBehind() const noexcept
    {
        return behind;
    }

    bool PhotometricProfile::lightsEdgeOn() const noexcept
    {
        return edgeOn;
    }

    const std::vector<Float>& PhotometricProfile::vertical() const noexcept
    {
        return verticalAngles;
    }

    const std::vector<Float>& PhotometricProfile::horizontal() const noexcept
    {
        return horizontalAngles;
    }
}
