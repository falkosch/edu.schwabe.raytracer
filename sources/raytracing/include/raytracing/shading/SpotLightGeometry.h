#pragma once

#include "SpotGoboPlane.h"
#include "SpotShape.h"

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    class HDRImage;
    struct SpotHull;

    // The luminaire of a spot light (LightInfo::spot): a Lambertian emitter inside a closed black hull whose only
    // opening is the shutter, length in front of the emitter. The light's position is the shutter's center, the
    // emitter's center lies length behind it along the axis. The emitter's sides run along tangentU and tangentV, the
    // shutter's too unless it is tilted (shutterTilt: turned about its sides). The emitter emits towards the shutter
    // only, and the light leaves through the shutter only, so the beam and its soft edge follow from the sizes: in the
    // far field all of the emitter shows up to the beam angle, tan = (a - e) / length, none of it beyond the field
    // angle, tan = (a + e) / length (e and a the emitter's and the shutter's radius or half size).
    //
    // A thin lens may fill the shutter (lensPower): then the emitter's outline projects sharp at the distance where
    // 1 / distance = lensPower - 1 / length, the shutter (the lens's aperture) sets how soft it gets elsewhere. Barn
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
        SpotShape emitterShape;
        Float4 emitterHalfSize;
        SpotShape shutterShape;
        Float4 shutterHalfSize;

        // the distance between the emitter's and the shutter's centers along the axis
        Float length;

        // A honeycomb filter in the shutter (anti-glare): 1 / tan of its cut-off angle, 0 for none (passthrough). Its
        // square cells along the shutter's sides, averaged over the cells, let light of a direction pass by
        // max(0, 1 - slope |tan_u|) * max(0, 1 - slope |tan_v|), tan_u and tan_v the direction's slopes along the
        // sides (its components along them per its cosine to the shutter's normal).
        Float honeycombSlope;

        // The shutter's tilt against the emitter: the cosine and the sine of its turn about its side u (x, y), then of
        // its turn about its side v (z, w); (1, 0, 1, 0) for a shutter parallel to the emitter
        Float4 shutterTilt;

        // A thin converging lens that fills the shutter: 1 / its focal length, 0 for none. Only in a shutter parallel
        // to the emitter.
        Float lensPower;

        // Barn doors: the half sizes of their rectangular opening along the shutter's sides (x, y; zero for none),
        // barnDoorDistance in front of the shutter's plane
        Float4 barnDoorHalfSize;
        Float barnDoorDistance;

        // A colour gel in the shutter: its transmission per linear sRGB channel ((1, 1, 1) for none, w 0). The light's
        // spectrum takes its reflectance spectrum (SpectralContext), the glowing opening's radiance its colour.
        Float4 gel;

        // A gobo: a transmission texture (the luminance of the image, opaque beyond it; none without an image) in the
        // gate over the emitter or in the shutter's plane (goboPlane), spanning the bounding square of the plane's
        // outline, turned by the angle whose cosine and sine goboTurn holds (x, y)
        const HDRImage* gobo;
        SpotGoboPlane goboPlane;
        Float4 goboTurn;

        // A mirror lining the hull: its reflectance per bounce (linear sRGB, w 0) and its walls (buildHull); none for the
        // black hull
        Float4 hullReflectance;
        std::shared_ptr<const SpotHull> hull;

        // The most mirror bounces the light's paths through the hull take: traced (a curved hull), or as mirror images
        // (flat walls, mirrorImages)
        static constexpr ASizeT MaxTracedBounces = 8;
        static constexpr ASizeT MaxImageBounces = 3;

        // A point emitter aimed down (-y), behind a disc shutter of radius 0.05 at the length 0.1, without honeycomb,
        // tilt, lens, barn doors, gel or gobo
        SpotLightGeometry();

        Float emitterArea() const noexcept;
        Float shutterArea() const noexcept;

        // Whether the emitter is a point (it has no area)
        bool pointEmitter() const noexcept;

        // Whether the shutter is tilted, has a lens, has barn doors
        bool tilted() const noexcept;
        bool hasLens() const noexcept;
        bool hasBarnDoors() const noexcept;

        // Whether a gel colours or a gobo shapes the light, whether the hull mirrors it
        bool hasGel() const noexcept;
        bool hasGobo() const noexcept;
        bool hasReflector() const noexcept;

        // Whether a mirrored hull's paths are mirror images (SpotLightPatch: rectangles behind an untilted shutter
        // without a lens, flat walls) rather than traced samples
        bool mirrorImages() const noexcept;

        // Lines the hull with a mirror of the reflectance (its walls from the luminaire as it is: set the outlines,
        // length and tilt first); a zero reflectance takes it out
        void buildHull(const Float4& reflectance);

        // Whether a point emitter's light needs more than the point lights' lanes (PointLightLanes: a cone through a
        // parallel shutter): a tilt, a lens, barn doors or a gobo
        bool extended() const noexcept;

        // The emitter's center relative to the shutter's (the light's position): length behind it along the axis
        Float4 emitterOffset() const noexcept;

        // The shutter's frame as the rows of a matrix: the directions of its sides u and v and its normal out of the
        // hull (u x v = normal), the spot's tangents and axis for a shutter that isn't tilted
        MFloat4x4 shutterFrame() const noexcept;
        Float4 shutterNormal() const noexcept;
        Float4 shutterTangentU() const noexcept;
        Float4 shutterTangentV() const noexcept;

        // The share of light in the unit direction (out of the shutter) that the honeycomb lets pass, 1 without one; 0
        // for a direction that doesn't leave through the shutter's plane
        Float transmission(const Float4& direction) const noexcept;

        // The transmission of 8 directions, one per lane
        Float8 transmission(const Float3x8& directions) const noexcept;

        // An offset's coordinates in the spot's frame: along tangentU, tangentV and the axis (x, y, z; w 0)
        Float4 frameCoordinates(const Float4& offset) const noexcept;

        // An offset's coordinates in the shutter's frame: along its sides and its normal (x, y, z; w 0)
        Float4 shutterCoordinates(const Float4& offset) const noexcept;

        // Whether a point at the coordinates along the sides (x and y of frameCoordinates from the emitter's center, or
        // of shutterCoordinates from the shutter's; z is left out) lies within the emitter's or the shutter's outline,
        // widened by the margin
        bool withinEmitter(const Float4& coordinates) const noexcept;
        bool withinShutter(const Float4& coordinates, Float margin) const noexcept;

        // The half sizes of the space between the barn doors' flaps at a height over the shutter's plane (x, y): from
        // the shutter's bounding rectangle at 0 to the barn doors' opening at barnDoorDistance
        Float4 barnDoorReach(Float height) const noexcept;

        // Whether a point at the coordinates in the shutter's frame (shutterCoordinates), no farther from the shutter's
        // plane than the barn doors' opening, lies between the flaps
        bool betweenBarnDoors(const Float4& coordinates) const noexcept;

        // The gobo's transmission at a point of its plane, at the coordinates along the plane's sides from its center
        // (x, y: of frameCoordinates from the emitter's center for the gate, of shutterCoordinates from the shutter's
        // for the shutter's plane); 1 without a gobo
        Float goboTransmission(const Float4& coordinates) const noexcept;

        // The gobo's transmission for the light along a ray from a point of the shutter's plane (relative to its center)
        // in the unit direction into the hull, and along 8 such rays: where the ray crosses the gobo's plane, bent by the
        // lens on its way to the gate; 0 for a ray that doesn't go into the hull, 1 without a gobo
        Float goboAlong(const Float4& onShutter, const Float4& direction) const noexcept;
        Float8 goboAlong(const Float3x8& onShutter, const Float3x8& directions) const noexcept;

        // The gobo's transmission at 8 points of its plane (along its sides, as goboTransmission has them); 1 without
        Float8 goboAt(const Float8& u, const Float8& v) const noexcept;

        // The share of the emitter's radiance that a ray in the direction (of any length, into the shutter's opening)
        // from its origin sees at a point of the opening (both relative to the shutter's center): the honeycomb's and
        // the gobo's transmission along the ray where the ray, bent by the lens and traced on into the hull, meets the
        // emitter; 0 where it meets the black hull, where barn doors block it, for a ray from behind the shutter's plane
        // and for a point emitter (no radiance to see). The opening glows by it: a spot's emitter object
        // (ObjectShader::setLightEmitter) is its opening, the same in every direction, times this.
        // A mirrored hull: the ray traced on through its bounces, which bounces tells (0 straight to the emitter; the
        // caller takes the reflectance to them).
        Float openingFactor(
            const Float4& fromShutter, const Float4& direction, const Float4& originFromShutter,
            ASizeT* bounces = nullptr
        ) const noexcept;

        // How a point emitter lights a point (relative to the shutter's center): the unit direction its light comes
        // from (towards the emitter, or through a lens towards the point of the lens it comes through), the distance
        // there and the distance to the shutter's plane along it (where its shadow ray ends), and the irradiance per
        // the intensity along the axis and per the cosine to the surface's normal (for a cone through a plain shutter
        // the cosine to the axis times the transmission per the squared distance; through a lens the light's flux per
        // area across the axis, per the cosine of its direction to the axis); 0 outside the light.
        struct PointEmitterIncidence
        {
            Float4 direction;
            Float distance;
            Float shadowDistance;
            Float factor;
        };

        PointEmitterIncidence pointEmitterIncidence(const Float4& fromShutter) const noexcept;

        // The share of a point emitter's intensity along the axis that reaches a point (relative to the shutter's
        // center) through a shutter without tilt, lens or barn doors (not extended): the cosine to the axis times the
        // honeycomb's transmission where the line from the emitter through the point passes the shutter and the point
        // lies in front of the shutter, 0 elsewhere
        Float pointEmitterFactor(const Float4& fromShutter) const noexcept;
    };
}
