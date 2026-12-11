#pragma once

#include "SpotGoboPlane.h"
#include "SpotShape.h"

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    class SpotGobo;
    struct SpotHull;

    namespace spectral
    {
        struct CumulativeSpectrum;
    }

    // The luminaire of a spot light (LightInfo::spot): a Lambertian emitter inside a closed black hull whose only
    // opening is the shutter, length in front of the emitter. The light's position is the shutter's center, the
    // emitter's center lies length behind it along the axis. The emitter's sides run along tangentU and tangentV, the
    // shutter's too unless it is tilted (shutterTilt: turned about its sides). The emitter emits towards the shutter
    // only, and the light leaves through the shutter only, so the beam and its soft edge follow from the sizes: in the
    // far field all of the emitter shows up to the beam angle, tan = (a - e) / length, none of it beyond the field
    // angle, tan = (a + e) / length (e and a the emitter's and the shutter's radius or half size).
    //
    // A thin lens may fill the shutter (lensPower): then the emitter's outline projects sharp at the distance where
    // 1 / distance = lensPower - 1 / length, the shutter (the lens's aperture) sets how soft it gets elsewhere. A lens
    // in a tilted shutter turns the plane of that sharp image (Scheimpflug): its distances count along its normal. Barn
    // doors may limit the beam further: a rectangular opening in front of the shutter, the flaps running to it from the
    // shutter's bounding rectangle.
    //
    // The light's emittance is the emitter's radiance, or the intensity along the axis of a point emitter (one without
    // area: a disc of radius 0 or a rectangle with a side 0, at the emitter's center), which falls off with the cosine
    // to the axis (the limit of a disc).
    struct SpotLightGeometry
    {
        // the unit axis out of the shutter (the aim) and the unit directions of the rectangles' sides: u x v = axis
        Float4 axis;
        Float4 tangentU;
        Float4 tangentV;

        // a disc of the radius x, or a rectangle of the half sizes x along tangentU and y along tangentV (the shutter's
        // along its own sides)
        Float4 emitterHalfSize;
        Float4 shutterHalfSize;
        SpotShape emitterShape;
        SpotShape shutterShape;

        // A gobo: a transmission texture (opaque beyond it; none without) in the gate over the emitter or in the
        // shutter's plane (goboPlane), spanning the bounding square of the plane's outline, turned by the angle whose
        // cosine and sine goboTurn holds (x, y)
        std::shared_ptr<const SpotGobo> gobo;
        SpotGoboPlane goboPlane;
        Float4 goboTurn;

        // The shutter's tilt against the emitter: the cosine and the sine of its turn about its side u (x, y), then of
        // its turn about its side v (z, w); (1, 0, 1, 0) for a shutter parallel to the emitter
        Float4 shutterTilt;

        // Barn doors: the half sizes of their rectangular opening along the shutter's sides (x, y; zero for none),
        // barnDoorDistance in front of the shutter's plane
        Float4 barnDoorHalfSize;
        Float barnDoorDistance;

        // the distance between the emitter's and the shutter's centers along the axis
        Float length;

        // A honeycomb filter in the shutter (anti-glare): 1 / tan of its cut-off angle, 0 for none (passthrough). Its
        // square cells along the shutter's sides, averaged over the cells, let light of a direction pass by
        // max(0, 1 - slope |tan_u|) * max(0, 1 - slope |tan_v|), tan_u and tan_v the direction's slopes along the
        // sides (its components along them per its cosine to the shutter's normal).
        Float honeycombSlope;

        // A thin converging lens that fills the shutter, in its plane: 1 / its focal length, 0 for none
        Float lensPower;

        // A mirror lining the hull: its reflectance per bounce (linear sRGB, w 0) and its walls (buildHull); none for the
        // black hull
        Float4 hullReflectance;
        std::shared_ptr<const SpotHull> hull;
        // A measured reflector's reflectance by wavelength (a colour picked as a spectrum), which the bounces take
        // instead of hullReflectance's reflectance spectrum (SpectralContext::hullReflectanceOf); hullReflectance is its
        // colour under D65. Null for none
        std::shared_ptr<const spectral::CumulativeSpectrum> hullSpectrum;

        // The most mirror bounces the light's paths through the hull take, and those among them that come as mirror
        // images (flat walls, mirrorImages; at most 4 + 4 * 3 + 4 * 3 * 3 images, few of which a point sees): the
        // others are traced (SceneShader::samplePatchLight)
        static constexpr ASizeT MaxTracedBounces = 16;
        static constexpr ASizeT MaxImageBounces = 3;

        // A point emitter aimed down (-y), behind a disc shutter of radius 0.05 at the length 0.1, without honeycomb,
        // tilt, lens, barn doors or gobo (a gel is the light's, LightInfo::gel)
        SpotLightGeometry() noexcept;

        [[nodiscard]] Float emitterArea() const noexcept;
        [[nodiscard]] Float shutterArea() const noexcept;

        // Whether the emitter is a point (it has no area)
        [[nodiscard]] bool pointEmitter() const noexcept;

        // Whether the shutter is tilted, has a lens, has barn doors
        [[nodiscard]] bool tilted() const noexcept;
        [[nodiscard]] bool hasLens() const noexcept;
        [[nodiscard]] bool hasBarnDoors() const noexcept;

        // Whether a gobo shapes the light (colours it too), whether the hull mirrors it
        [[nodiscard]] bool hasGobo() const noexcept;
        [[nodiscard]] bool hasColoredGobo() const noexcept;
        [[nodiscard]] bool hasReflector() const noexcept;

        // Whether a mirrored hull's paths of up to MaxImageBounces are mirror images (SpotLightPatch: rectangles behind
        // an untilted shutter without a lens, flat walls) rather than traced samples
        [[nodiscard]] bool mirrorImages() const noexcept;

        // The most bounces whose paths the traced samples leave out: the mirror images' where the hull has them, else 0
        // (the emitter seen straight)
        [[nodiscard]] ASizeT untracedBounces() const noexcept;

        // Lines the hull with a mirror of the reflectance (its walls from the luminaire as it is: set the outlines,
        // length and tilt first); a zero reflectance takes it out
        void buildHull(const Float4& reflectance);

        // Whether a point emitter's light needs more than the point lights' lanes (PointLightLanes: a cone through a
        // parallel shutter): a tilt, a lens, barn doors or a gobo
        [[nodiscard]] bool extended() const noexcept;

        // The emitter's center relative to the shutter's (the light's position): length behind it along the axis
        [[nodiscard]] Float4 emitterOffset() const noexcept;

        // The shutter's frame as the rows of a matrix: the directions of its sides u and v and its normal out of the
        // hull (u x v = normal), the spot's tangents and axis for a shutter that isn't tilted
        [[nodiscard]] MFloat4x4 shutterFrame() const noexcept;
        [[nodiscard]] Float4 shutterNormal() const noexcept;
        [[nodiscard]] Float4 shutterTangentU() const noexcept;
        [[nodiscard]] Float4 shutterTangentV() const noexcept;

        // The share of light in the unit direction (out of the shutter) that the honeycomb lets pass, 1 without one; 0
        // for a direction that doesn't leave through the shutter's plane
        [[nodiscard]] Float transmission(const Float4& direction) const noexcept;

        // The transmission of 8 directions, one per lane
        [[nodiscard]] Float8 transmission(const Float3x8& directions) const noexcept;

        // An offset's coordinates in the spot's frame: along tangentU, tangentV and the axis (x, y, z; w 0)
        [[nodiscard]] Float4 frameCoordinates(const Float4& offset) const noexcept;

        // An offset's coordinates in the shutter's frame: along its sides and its normal (x, y, z; w 0)
        [[nodiscard]] Float4 shutterCoordinates(const Float4& offset) const noexcept;

        // Whether a point at the coordinates along the sides (x and y of frameCoordinates from the emitter's center, or
        // of shutterCoordinates from the shutter's; z is left out) lies within the emitter's or the shutter's outline,
        // widened by the margin
        [[nodiscard]] bool withinEmitter(const Float4& coordinates) const noexcept;
        [[nodiscard]] bool withinShutter(const Float4& coordinates, Float margin) const noexcept;

        // The half sizes of the space between the barn doors' flaps at a height over the shutter's plane (x, y): from
        // the shutter's bounding rectangle at 0 to the barn doors' opening at barnDoorDistance
        [[nodiscard]] Float4 barnDoorReach(Float height) const noexcept;

        // Whether a point at the coordinates in the shutter's frame (shutterCoordinates), no farther from the shutter's
        // plane than the barn doors' opening, lies between the flaps
        [[nodiscard]] bool betweenBarnDoors(const Float4& coordinates) const noexcept;

        // Whether the straight way from 8 points of the shutter (along its sides) to the point in front of it (in the
        // shutter's frame) passes the barn doors, 1 or 0 per lane: through their opening, or between the flaps for a
        // point closer than it; 1 without barn doors
        [[nodiscard]] Float8
        barnDoorTransmissions(const Float8& u, const Float8& v, const Float4& point) const noexcept;

        // The way into the hull of a ray that goes through the shutter's plane at a point (relative to its center) in
        // the direction (of any length, into the hull), and of 8 such rays: bent by the lens towards its axis, by the
        // point's offset times the lens's power. Not a unit direction: it goes 1 deep along the shutter's normal.
        [[nodiscard]] Float4 intoHull(const Float4& onShutter, const Float4& direction) const noexcept;
        [[nodiscard]] Float3x8 intoHull(const Float3x8& onShutter, const Float3x8& directions) const noexcept;

        // A gobo's transmission: of the channel it lets pass most, and each channel's (a coloured gobo's colour, whose
        // spectrum per the peak's the samples that carry the peak take: SceneShader's goboShare; the peak in each for
        // a greyscale gobo, 1 without a gobo; linear RGB, w 0), of one ray and of 8, one per lane
        struct GoboTransmission
        {
            Float peak{};
            Float4 color;
        };

        struct GoboTransmissions
        {
            Float8 peaks;
            Float3x8 colors;
        };

        // The gobo's transmission at a point of its plane, at the coordinates along the plane's sides from its center
        // (x, y: of frameCoordinates from the emitter's center for the gate, of shutterCoordinates from the shutter's
        // for the shutter's plane); 1 without a gobo
        [[nodiscard]] GoboTransmission goboTransmission(const Float4& coordinates) const noexcept;

        // The gobo's transmission for the light along a ray from a point of the shutter's plane (relative to its center)
        // in the unit direction into the hull, and along 8 such rays: where the ray crosses the gobo's plane, bent by the
        // lens on its way to the gate; 0 for a ray that doesn't go into the hull, 1 without a gobo
        [[nodiscard]] GoboTransmission goboAlong(const Float4& onShutter, const Float4& direction) const noexcept;
        [[nodiscard]] GoboTransmissions goboAlong(const Float3x8& onShutter, const Float3x8& directions) const noexcept;

        // The gobo's transmission at 8 points of its plane (along its sides, as goboTransmission has them); 1 without
        [[nodiscard]] GoboTransmissions goboAt(const Float8& u, const Float8& v) const noexcept;

        // What a ray sees of the emitter at a point of the opening: the share of its radiance, the honeycomb's and the
        // gobo's transmission along the ray (of the gobo's peak channel; its colour apart, as GoboTransmission's),
        // and the bounces off a mirrored hull's walls on the way to the emitter (0 straight to it), whose
        // reflectance the caller takes to them
        struct OpeningView
        {
            Float4 goboColor;
            Float factor{};
            ASizeT bounces{};
        };

        // What a ray in the direction (of any length, into the shutter's opening) from its origin sees at a point of
        // the opening (both relative to the shutter's center), bent by the lens and traced on into the hull to where it
        // meets the emitter: the factor 0 where it meets the black hull, where barn doors block it, for a ray from
        // behind the shutter's plane and for a point emitter (no radiance to see). The opening glows by it: a spot's
        // emitter object (ObjectShader::setLightEmitter) is its opening, the same in every direction, times this.
        [[nodiscard]] OpeningView openingView(
            const Float4& fromShutter, const Float4& direction, const Float4& originFromShutter
        ) const noexcept;

        // How a point emitter lights a point (relative to the shutter's center): the unit direction its light comes
        // from (towards the emitter, or through a lens towards the point of the lens it comes through), the distance
        // there and the distance to the shutter's plane along it (where its shadow ray ends), and the irradiance per
        // the intensity along the axis and per the cosine to the surface's normal (for a cone through a plain shutter
        // the cosine to the axis times the transmission per the squared distance; through a lens the light's flux per
        // area along the lens's plane, per the cosine of its direction to the lens's normal; of a coloured gobo's peak
        // channel, its colour apart, as GoboTransmission's); 0 outside the light.
        struct PointEmitterIncidence
        {
            Float4 direction;
            Float distance{};
            Float shadowDistance{};
            Float factor{};
            Float4 goboColor;
        };

        [[nodiscard]] PointEmitterIncidence pointEmitterIncidence(const Float4& fromShutter) const noexcept;

        // The share of a point emitter's intensity along the axis that reaches a point (relative to the shutter's
        // center) through a shutter without tilt, lens or barn doors (not extended): the cosine to the axis times the
        // honeycomb's transmission where the line from the emitter through the point passes the shutter and the point
        // lies in front of the shutter, 0 elsewhere
        [[nodiscard]] Float pointEmitterFactor(const Float4& fromShutter) const noexcept;
    };
}
