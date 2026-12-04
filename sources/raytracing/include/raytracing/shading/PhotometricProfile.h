#pragma once

#include "PhotometryType.h"

#include <vectorization.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A luminaire's measured intensity by the direction: the candela table of an IES LM-63 file, normalized to its
    // brightest direction, and its lamp's output by the luminaire's tilt. Its angles are those of the file's type of
    // photometry. The listed ones tell the symmetry: type C's horizontal angles one (about the axis), up to 90 degrees
    // (both vertical planes), up to 180 (the plane C 0-180), from 90 to 270 (the plane C 90-270), up to 360 (none);
    // types B's and A's angles from 0 on both sides alike, from negative ones none. Bilinear in both angles, 0 beyond
    // the angles it lists.
    class PhotometricProfile
    {
    public:
        // The text of a tilt file that an LM-63 file names; none where there is no such file
        using TiltFile = std::function<std::optional<std::string>(std::string_view name)>;

        // The profile of an LM-63 file's text; none where it doesn't read. Its tilt data may be included, in a file of
        // its own (TILT=<name>: the same data; without the file the lamp's output doesn't depend on the tilt) or NONE.
        [[nodiscard]] static std::optional<PhotometricProfile>
        parse(std::string_view text, const TiltFile& tiltFile = {});

        // The intensity per the peak towards 8 unit directions, one per lane, by their components along the luminaire's
        // axis (type C's nadir) and across it: towards C = 0 and C = 90, for types B and A to the left as the beam goes
        // and up
        [[nodiscard]] Float8
        intensities(const Float8& alongAxis, const Float8& acrossU, const Float8& acrossV) const noexcept;

        // The lamp's output, per that of the luminaire pointing straight down, of the luminaire tilted from there by
        // the angle in degrees (0 to 180): linear between the file's angles, beyond 90 as at 180 minus the angle where
        // they end there; 1 without tilt data
        [[nodiscard]] Float tiltFactor(Float degrees) const noexcept;

        [[nodiscard]] PhotometryType type() const noexcept;

        // The candela table's angles (degrees, ascending) and values per the peak, all vertical angles of each
        // horizontal one in turn
        [[nodiscard]] const std::vector<Float>& vertical() const noexcept;
        [[nodiscard]] const std::vector<Float>& horizontal() const noexcept;

    private:
        PhotometryType photometry{PhotometryType::C};
        std::vector<Float> verticalAngles;
        std::vector<Float> horizontalAngles;
        std::vector<Float> values;

        // the tilt data: angles in degrees (ascending) and the lamp's factors there
        std::vector<Float> tiltAngles;
        std::vector<Float> tiltFactors;
    };
}
