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
            explicit NumberReader(const std::string_view textIn) : text(textIn)
            {
            }

            // The next number; none at the end or where the text isn't one
            std::optional<Float> next() noexcept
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

            // The next count of numbers into the list; false where they don't read
            bool read(const ASizeT count, std::vector<Float>& values) noexcept
            {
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
    }

    std::optional<PhotometricProfile> PhotometricProfile::parse(const std::string_view text)
    {
        // the keywords up to the TILT line: no tilt, or its data included (skipped: the light doesn't tilt)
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
        std::vector<Float> numbers;
        if (tiltValue == "INCLUDE")
        {
            // the lamp's geometry, the count of angles, the angles and their factors
            if (!reader.read(2, numbers))
            {
                return std::nullopt;
            }
            const auto pairs = static_cast<ASizeT>(numbers[1]);
            if (!reader.read(2 * pairs, numbers))
            {
                return std::nullopt;
            }
        }
        else if (tiltValue != "NONE")
        {
            return std::nullopt;
        }

        // lamps, lumens per lamp, the candela multiplier, the counts of vertical and horizontal angles, the type of
        // photometry (1: C), the units, the luminous opening's width, length and height; the ballast factor, a future
        // use, the input watts
        if (!reader.read(13, numbers))
        {
            return std::nullopt;
        }
        const auto multiplier = numbers[2];
        const auto verticalCount = static_cast<ASizeT>(numbers[3]);
        const auto horizontalCount = static_cast<ASizeT>(numbers[4]);
        if (static_cast<int>(numbers[5]) != 1 || verticalCount < 1 || horizontalCount < 1)
        {
            return std::nullopt;
        }
        PhotometricProfile profile;
        if (!reader.read(verticalCount, profile.verticalAngles) || !reader.read(horizontalCount, profile.horizontalAngles)
            || !reader.read(verticalCount * horizontalCount, profile.values))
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

    Float8 PhotometricProfile::intensities(const Float8& nadirCosines, const Float8& alongC0, const Float8& alongC90) const
        noexcept
    {
        // gamma, the angle from the nadir: of the point (cos, sin); C around it in [0, 360): of (along C0, along C90)
        const auto Degrees = 180.f / Pi<Float>();
        const auto cosines = clamp(nadirCosines, NegativeOne<Float8>(), One<Float8>());
        const auto gammas = atan2(cosines, vectorization::sqrt(max(One<Float8>() - cosines * cosines, Zero<Float8>())))
            * Float8(Degrees);
        const auto turns = atan2(alongC0, alongC90) * Float8(Degrees);
        auto planes = select(turns < Zero<Float8>(), turns + Float8(360.f), turns);

        // the symmetry the horizontal angles tell: about the nadir, both vertical planes, the plane C 0-180
        const auto span = horizontalAngles.back();
        if (horizontalAngles.size() == 1)
        {
            planes = Zero<Float8>();
        }
        else if (span <= 90.f)
        {
            const auto half = select(planes >= Float8(180.f), planes - Float8(180.f), planes);
            planes = select(half > Float8(90.f), Float8(180.f) - half, half);
        }
        else if (span <= 180.f)
        {
            planes = select(planes > Float8(180.f), Float8(360.f) - planes, planes);
        }

        Float8 verticalStarts, verticalShares, horizontalStarts, horizontalShares;
        intervals(verticalAngles, gammas, verticalStarts, verticalShares);
        intervals(horizontalAngles, planes, horizontalStarts, horizontalShares);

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
        const auto listed = (gammas >= Float8(verticalAngles.front())) & (gammas <= Float8(verticalAngles.back()));
        return select(listed, mixed, Zero<Float8>());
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
