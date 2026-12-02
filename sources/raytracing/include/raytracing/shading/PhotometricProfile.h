#pragma once

#include <vectorization.h>

#include <optional>
#include <string_view>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A luminaire's measured intensity by the direction: the candela table of an IES LM-63 file of type C photometry
    // (the vertical angle gamma from the nadir, 0 to 180 degrees, the horizontal angle C around it), normalized to its
    // brightest direction. Its horizontal angles tell its symmetry: one (about the nadir), up to 90 degrees (both
    // vertical planes), up to 180 (the plane C 0-180), up to 360 (none). Bilinear in both angles, 0 beyond the
    // vertical angles it lists.
    class PhotometricProfile
    {
    public:
        // The profile of an LM-63 file's text (TILT=NONE or INCLUDE, type C); none where it doesn't read
        static std::optional<PhotometricProfile> parse(std::string_view text);

        // The intensity per the peak towards 8 directions, one per lane, by their cosines to the nadir and their
        // components towards C = 0 and C = 90 (any length)
        Float8 intensities(const Float8& nadirCosines, const Float8& alongC0, const Float8& alongC90) const noexcept;

        // The candela table's angles (degrees, ascending) and values per the peak, all vertical angles of each
        // horizontal one in turn
        const std::vector<Float>& vertical() const noexcept;
        const std::vector<Float>& horizontal() const noexcept;

    private:
        std::vector<Float> verticalAngles;
        std::vector<Float> horizontalAngles;
        std::vector<Float> values;
    };
}
