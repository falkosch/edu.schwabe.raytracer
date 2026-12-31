#pragma once

#include <vectorization.h>

#include <limits>

namespace raytracer::sky
{
    using namespace vectorization;

    // A straight way through the air, whose ground curves away below it: in metres, y up from the ground under its
    // start. One that falls ends at the ground, unless it misses it or ends at a surface
    class AirPath
    {
    public:
        // Farther than any
        static constexpr auto Never = std::numeric_limits<Float>::max();

        // direction: a unit vector; from: where it starts, on the ground at the lowest; end: how far it goes, to a
        // surface there, which may lie below the ground too, or to the ground or out of the air
        AirPath(const Float4& direction, const Float4& from = Zero<Float4>(), Float end = Never) noexcept;

        [[nodiscard]] const Float4& direction() const noexcept;
        [[nodiscard]] const Float4& start() const noexcept;
        [[nodiscard]] Float startHeight() const noexcept;

        // How far it goes: to the given end, else to the ground, or Never
        [[nodiscard]] Float length() const noexcept;

        // At a distance along it: the height above the ground, the sine of its direction above the level there, the
        // direction from the planet's middle, and 8 places at once, their heights in y
        [[nodiscard]] Float heightAt(Float distance) const noexcept;
        [[nodiscard]] Float sineAt(Float distance) const noexcept;
        [[nodiscard]] Float4 upAt(Float distance) const noexcept;
        [[nodiscard]] Float3x8 placesAt(const Float8& distances) const noexcept;

        // Where it falls to a height below its start, and where it rises to one, after it has fallen below it if it
        // started above; Never where it doesn't
        [[nodiscard]] Float fallsTo(Float height) const noexcept;
        [[nodiscard]] Float risesTo(Float height) const noexcept;

    private:
        Float4 way;
        Float4 from;
        // how fast the ground falls away from it: half its height's second derivative
        Float bend;
        Float end;
    };
}
