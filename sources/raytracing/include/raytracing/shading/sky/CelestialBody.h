#pragma once

#include "../fog/WispNoise.h"
#include "../spectral/RGBUpsampling.h"
#include "../spectral/TabulatedSpectrum.h"
#include "BodyHeat.h"
#include "BodyLight.h"
#include "BodyLook.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // A moon or a planet in the sky, a ball that the suns light: a ray that reaches it finds the point it sees, and
    // that point's surface comes from noise, so that it has details at every size and needs no image. A ball of rock
    // reflects as dust does (Lommel and Seeliger's law: a full disc is evenly bright) and brightest straight back, as
    // the Moon (Hapke's and Schoenberg's terms as Jensen et al. 2001 have them); a ball of gas as clouds do (Lambert).
    // Its rings scatter the light once, are lit from below too, and throw their shadow on it as it does on them.
    // What is smaller than a ray's footprint fades, and a body smaller than that shows as large as it, as bright as
    // its light is in all. Its light is in a sky's scale (SkyShader).
    class CelestialBody
    {
    public:
        // What a ray sees of it: its light, and the share of the light behind it that passes
        struct View
        {
            Float8 radiance;
            Float passed;
        };

        // noise: of the look's seed; direction: the unit one towards its middle; angularRadius: within (0, pi / 2);
        // axes: its own in the world, the matrix's columns, y its pole; lights: what lights it; brightness: the factor
        // of its light; distance: in the unit of the suns' (SkyLight::distance): it hides those farther away; turn: how
        // long it takes to turn once (days), infinite for one that turns the same side to its sun
        CelestialBody(
            BodyLook look, std::shared_ptr<const WispNoise> noise, const Float4& direction, Float angularRadius,
            const MFloat4x4& axes, std::vector<BodyLight> lights, Float brightness, Float distance = One<Float>(),
            Float turn = MoonsTurn
        );
        static constexpr auto MoonsTurn = static_cast<Float>(27.3217);

        // What a ray of a unit direction that spreads by the angle (radians) sees at the wavelengths (nm)
        [[nodiscard]] View view(
            const Float4& direction, Float spread, const Float8& wavelengths, const spectral::RGBUpsampling& upsampling
        ) const noexcept;

        // The same for a thermal camera: what its lights' power warms it to. What it takes in it sends out again as
        // heat. A ball of rock without air does so where the light falls, by the angle: 390 K where the Sun stands
        // straight above the Moon. Its night side has what the ground gives back of the day's, by how long the night
        // lasts and the thermal inertia of dust (55 J / (m^2 K s^(1/2)), Hayne et al. 2017, "Global Regolith
        // Thermophysical Properties of the Moon"): about 100 K there, more the faster it turns, up to a ball that is
        // as warm all over. A ball of gas is that: its winds spread the heat. The rings' grains are so too
        [[nodiscard]] BodyHeat heat(const Float4& direction, Float spread) const noexcept;

        // The share of the light behind it that passes (View::passed)
        [[nodiscard]] Float passes(const Float4& direction, Float spread) const noexcept;

        // Its light on a surface facing it, per the Sun's outside the air (SkyLight::perSunlight): the sum of what is
        // seen of it over its disc and its rings
        [[nodiscard]] std::shared_ptr<const spectral::TabulatedSpectrum> perSunlight() const;

        [[nodiscard]] const Float4& getDirection() const noexcept;
        // The sine of its angular radius
        [[nodiscard]] Float getSine() const noexcept;
        // How far its rings reach from its middle, in its radii (1 without)
        [[nodiscard]] Float getReach() const noexcept;
        [[nodiscard]] Float getDistance() const noexcept;

    private:
        // A place on the rings: their optical depth along their axis (0: none there), and the share of a footprint
        // there that lies on them
        struct RingPlace
        {
            Float depth;
            Float share;
        };

        // Where a ray passes it, in its radii from its middle
        struct Sight
        {
            // The body's share of the ray, and the rings where it passes their plane
            Float cover;
            RingPlace rings;
            // The point of the ray that is nearest to the middle, and that on the rings
            Float4 nearest;
            Float4 onRings;
            bool ringsInFront;
            // The ray's footprint
            Float pixel;
            // A body smaller than the footprint is shown as large as it: the share of its light and shade
            Float share;
        };

        // A point's surface: its normal bent by the relief, and what becomes of the body's reflectance there, its
        // power times a factor
        struct Surface
        {
            Float4 normal;
            Float power;
            Float factor;
        };

        [[nodiscard]] Sight sightOf(const Float4& direction, Float spread) const noexcept;
        // The rings at a point of their plane, seen along a direction that rises from it by rise, as sharp as the
        // footprint across the direction allows
        [[nodiscard]] RingPlace
        ringsAt(const Float4& point, const Float4& direction, Float rise, Float footprint) const noexcept;
        // The share of the light that passes the rings there along a direction that rises from their plane by rise
        [[nodiscard]] static Float passesRings(const RingPlace& rings, Float rise) noexcept;
        [[nodiscard]] Surface surfaceAt(const Float4& normal, Float footprint) const noexcept;
        // The slopes of the craters at a place of the ball, a share of them left out
        [[nodiscard]] Float4 craterSlopes(const Float4& place, Float footprint, Float density) const noexcept;
        // What a light sends to a point (from the middle, in its radii), as far as no other body's shadow lies there,
        // times the factor
        [[nodiscard]] static Float8 arriving(
            const BodyLight& from, const Float4& point, Float footprint, const Float8& wavelengths, Float factor
        ) noexcept;
        // The point that a ray sees: at the disc's edge just within it; towardsEye: the cosine there
        [[nodiscard]] static Float4
        normalAt(const Sight& sight, const Float4& direction, Float& towardsEye) noexcept;
        // The light that the surface and the rings reflect, at the wavelengths
        [[nodiscard]] Float8 surfaceLight(
            const Sight& sight, const Float4& direction, const Float8& sun, const Float8& wavelengths,
            const spectral::RGBUpsampling& upsampling
        ) const noexcept;
        [[nodiscard]] Float8 ringLight(
            const Sight& sight, const Float4& direction, const Float8& sun, const Float8& wavelengths,
            const spectral::RGBUpsampling& upsampling
        ) const noexcept;

        BodyLook look;
        std::shared_ptr<const WispNoise> noise;
        Float4 center;
        Float4 pole;
        MFloat4x4 toWorld;
        MFloat4x4 toBody;
        Float sine;
        Float reach;
        Float densestRing;
        Float brightness;
        // getDistance
        Float away;
        std::vector<BodyLight> lights;
        // Per light: how much less than straight back rock reflects at its angle
        std::vector<Float> phases;
        // What of the lights' power it reflects, all of it (the Bond albedo), and what its surface sends out at night
        // and where it is as warm all over (W / m^2, all wavelengths)
        Float bondAlbedo;
        Float nightly;
        Float evenly;
    };
}
