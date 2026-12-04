#include "raytracing/shading/PhotometricProfile.h"
#include "../../stdafx.h"

#include <algorithm>
#include <charconv>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;

        // The numbers of an LM-63 file's data, separated by white space or commas
        class NumberReader
        {
            std::string_view text;

        public:
            explicit NumberReader(const std::string_view textIn) noexcept : text(textIn)
            {
            }

            // The next number; none at the end or where the text isn't one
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
                if (error != std::errc{})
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
                && std::is_sorted(angles.begin(), angles.end());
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
            alignas(YMM_ALIGNMENT) Float lanesStart[Lanes];
            store(passed, lanesStart);
            alignas(YMM_ALIGNMENT) Float lows[Lanes];
            alignas(YMM_ALIGNMENT) Float highs[Lanes];
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                const auto start = static_cast<ASizeT>(lanesStart[lane]);
                lows[lane] = angles[start];
                highs[lane] = angles[start + 1];
            }
            const auto widths = Float8(highs) - Float8(lows);
            shares = clamp(
                (values - Float8(lows)) / select(widths > Zero<Float8>(), widths, One<Float8>()), Zero<Float8>(),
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
    }

    std::optional<PhotometricProfile> PhotometricProfile::parse(const std::string_view text, const TiltFile& tiltFile)
    {
        // the keywords up to the TILT line: no tilt, its data included or in a file of its own
        const auto tilt = text.find("TILT=");
        if (tilt == std::string_view::npos)
        {
            return std::nullopt;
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
                return std::nullopt;
            }
        }
        else if (tiltValue != "NONE" && tiltFile)
        {
            if (const auto data = tiltFile(tiltValue))
            {
                NumberReader tiltReader{*data};
                if (!readTilt(tiltReader, profile.tiltAngles, profile.tiltFactors))
                {
                    return std::nullopt;
                }
            }
        }

        // lamps, lumens per lamp, the candela multiplier, the counts of vertical and horizontal angles, the type of
        // photometry, the units, the luminous opening's width, length and height; the ballast factor, a future use, the
        // input watts
        std::vector<Float> numbers;
        if (!reader.read(3, numbers))
        {
            return std::nullopt;
        }
        const auto multiplier = numbers[2];
        const auto verticalCount = reader.nextCount();
        const auto horizontalCount = reader.nextCount();
        if (!verticalCount || !horizontalCount || !reader.read(8, numbers))
        {
            return std::nullopt;
        }
        profile.photometry = static_cast<PhotometryType>(static_cast<int>(numbers[0]));
        if (profile.photometry != PhotometryType::C && profile.photometry != PhotometryType::B
            && profile.photometry != PhotometryType::A)
        {
            return std::nullopt;
        }
        if (!reader.read(*verticalCount, profile.verticalAngles)
            || !reader.read(*horizontalCount, profile.horizontalAngles)
            || !reader.read(*verticalCount * *horizontalCount, profile.values))
        {
            return std::nullopt;
        }
        if (!std::is_sorted(profile.verticalAngles.begin(), profile.verticalAngles.end())
            || !std::is_sorted(profile.horizontalAngles.begin(), profile.horizontalAngles.end()))
        {
            return std::nullopt;
        }
        // per the peak (the multiplier and the lamps cancel)
        auto peak = Zero<Float>();
        for (const auto value : profile.values)
        {
            peak = std::max(peak, value * multiplier);
        }
        if (!(peak > Zero<Float>()))
        {
            return std::nullopt;
        }
        for (auto& value : profile.values)
        {
            value = std::max(value * multiplier / peak, Zero<Float>());
        }
        return profile;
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

        // the four values around each lane, gathered lane by lane, then mixed
        const auto verticalCount = verticalAngles.size();
        const auto verticalStep = verticalCount > 1 ? One<ASizeT>() : Zero<ASizeT>();
        const auto horizontalStep = horizontalAngles.size() > 1 ? verticalCount : Zero<ASizeT>();
        alignas(YMM_ALIGNMENT) Float lanesVertical[Lanes];
        alignas(YMM_ALIGNMENT) Float lanesHorizontal[Lanes];
        store(verticalStarts, lanesVertical);
        store(horizontalStarts, lanesHorizontal);
        alignas(YMM_ALIGNMENT) Float corners[4][Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto first = static_cast<ASizeT>(lanesHorizontal[lane]) * verticalCount
                + static_cast<ASizeT>(lanesVertical[lane]);
            corners[0][lane] = values[first];
            corners[1][lane] = values[first + verticalStep];
            corners[2][lane] = values[first + horizontalStep];
            corners[3][lane] = values[first + horizontalStep + verticalStep];
        }
        const auto low = multiplyAdd(Float8(corners[1]) - Float8(corners[0]), verticalShares, Float8(corners[0]));
        const auto high = multiplyAdd(Float8(corners[3]) - Float8(corners[2]), verticalShares, Float8(corners[2]));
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
        alignas(YMM_ALIGNMENT) Float lanesStart[Lanes];
        alignas(YMM_ALIGNMENT) Float lanesShare[Lanes];
        store(starts, lanesStart);
        store(shares, lanesShare);
        const auto start = static_cast<ASizeT>(lanesStart[0]);
        const auto next = std::min(start + One<ASizeT>(), tiltFactors.size() - One<ASizeT>());
        return multiplyAdd(tiltFactors[next] - tiltFactors[start], lanesShare[0], tiltFactors[start]);
    }

    PhotometryType PhotometricProfile::type() const noexcept
    {
        return photometry;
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
