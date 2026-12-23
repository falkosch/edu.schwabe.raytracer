#pragma once

#include "../common/HDRImage.h"

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // What a box, disc or tube light's glowing surface does to its radiance (LightInfo::surface): images on it, and a
    // honeycomb grid in front of it.
    // An image is a factor of the radiance per linear sRGB channel by the point, as a screen, a slide or a stained
    // panel has it. A box light has an
    // image per face (LightInfo::faceIndex; a rectangle's, a box without an extent along an axis, is that of its
    // positive face where that emits, else its negative one's, seen mirrored from the other side): seen from outside,
    // u runs to the right and v up on the faces around the box's y axis; on the top u along the box's x and v against
    // its z, on the bottom v along its z (as seen from below). A disc's image lies in its square, u
    // along tangentU and v along tangentV (as seen from its front); a tube's wraps its side, u around the axis from
    // -tangentU on and v along it, and its caps glow plainly. A surface without an image glows plainly (the factor 1).
    // The image's values count up to `most` (1 for a transmission, which only takes light away), times the image's
    // scale: 1 over its mean (meanOf) keeps the light's power, as a screen's image spreads it.
    // The honeycomb (a softbox's grid; a box's faces and a disc, not a tube) lets light of a direction pass as a spot's
    // does (SpotLightGeometry::honeycombSlope): by max(0, 1 - slope |tan_u|) * max(0, 1 - slope |tan_v|), the
    // direction's slopes along the face's sides against its normal; it only takes light away.
    struct LightSurface
    {
        static constexpr ASizeT MaxImages = 6;

        // The factors at 8 points as the light's samples carry them: their largest channel, and the factor per that
        // (the colour whose largest channel is 1; white where the image has no colours)
        struct Factors
        {
            Float8 peaks;
            Float3x8 colors;
        };

        // The most an image's value counts as
        Float most;

        // The honeycomb's cell depth per its width: light at the angle atan(1 / slope) from a face's normal and
        // beyond doesn't pass; 0 for none
        Float honeycombSlope;

        explicit LightSurface(Float most = Infinity<Float>(), Float honeycombSlope = Zero<Float>()) noexcept;

        // The image of a face (the first for a disc or a tube), not owned: the resources', which outlive the light;
        // null for none
        void setImage(ASizeT index, const HDRImage* image, Float scale) noexcept;
        [[nodiscard]] const HDRImage* getImage(ASizeT index) const noexcept;
        [[nodiscard]] Float getScale(ASizeT index) const noexcept;

        // Whether any image's channels differ: the light's spectrum takes the factor's colour then
        [[nodiscard]] bool isColored() const noexcept;

        // The most a factor's largest channel gets, at least 1 (a plain surface's)
        [[nodiscard]] Float radianceBound() const noexcept;

        // The factors at points of the light's glowing surface, relative to its position, for the light they send in
        // the unit directions `towards`
        [[nodiscard]] Factors
        factorsAt(const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards) const noexcept;

        // The factor at one point: its colour (the largest channel 1), in w its largest channel
        [[nodiscard]] Float4
        factorAt(const LightInfo& light, const Float4& fromCenter, const Float4& toward) const noexcept;

        // The mean luminance of an image's values, each up to most: over the image, or over the disc in its square
        [[nodiscard]] static Float meanOf(const HDRImage& image, bool disc, Float most) noexcept;

    private:
        const HDRImage* images[MaxImages];
        Float scales[MaxImages];
        Float bound;
        bool colored;
    };
}
