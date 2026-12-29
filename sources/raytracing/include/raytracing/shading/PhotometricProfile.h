#pragma once

#include "PhotometricOpening.h"
#include "PhotometryType.h"

#include <vectorization.h>

#include <expected>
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
    // the angles it lists. It keeps the file's luminous opening (PhotometricOpening).
    class PhotometricProfile
    {
    public:
        // The text of a tilt file that an LM-63 file names; none where there is no such file
        using TiltFile = std::function<std::optional<std::string>(std::string_view name)>;

        // The profile of an LM-63 file's text, or the reason why it doesn't read. Its tilt data may be included, in a
        // file of its own (TILT=<name>: the same data; without the file the lamp's output doesn't depend on the tilt)
        // or NONE.
        [[nodiscard]] static std::expected<PhotometricProfile, std::string>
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

        // The luminaire's luminous opening as the file tells it: none for a point
        [[nodiscard]] const PhotometricOpening& opening() const noexcept;

        // The least cosine between a direction and the luminaire's axis that the radiance of a flat opening across the
        // axis counts with: the intensity per the opening's area projected onto the direction, which goes to 0 at
        // grazing directions. Beyond it (84 degrees from the axis) the opening sends less than the profile.
        static constexpr auto MinOpeningCosine = static_cast<Float>(0.1);

        // The most the intensity per the peak over that cosine gets in any direction (at points of the table's cells a
        // quarter to half a degree apart: up to 2 % less than between them), and whether a direction against the
        // axis, behind such an opening, gets light
        [[nodiscard]] Float openingRadianceBound() const noexcept;
        [[nodiscard]] bool lightsBehind() const noexcept;

        // Whether a direction within that cosine of the opening's plane gets light (at those points): what a flat
        // opening's radiance leaves out there (PhotometricLightGeometry::restFactor)
        [[nodiscard]] bool lightsEdgeOn() const noexcept;

        // The candela table's angles (degrees, ascending) and values per the peak, all vertical angles of each
        // horizontal one in turn
        [[nodiscard]] const std::vector<Float>& vertical() const noexcept;
        [[nodiscard]] const std::vector<Float>& horizontal() const noexcept;

    private:
        PhotometryType photometry{PhotometryType::C};
        std::vector<Float> verticalAngles;
        std::vector<Float> horizontalAngles;
        std::vector<Float> values;
        PhotometricOpening luminousOpening;
        Float radianceBound{};
        bool behind{false};
        bool edgeOn{false};

        // Sets radianceBound, behind and edgeOn from the table
        void boundOpeningRadiance() noexcept;

        // the tilt data: angles in degrees (ascending) and the lamp's factors there
        std::vector<Float> tiltAngles;
        std::vector<Float> tiltFactors;
    };
}
