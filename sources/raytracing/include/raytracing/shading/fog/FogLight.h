#pragma once

#include "raytracing/shading/LightParts.h"

#include <primitives.h>
#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    struct LightInfo;
    class EnvironmentPortals;

    namespace spectral
    {
        struct Spectrum;
    }

    // A light as the samples of the fog along a ray are picked: where its light reaches and about how much of it there
    // is at a point, its power per the squared distance from a center. Only the picks go by it (FogRow): what a sample
    // brings is the light's own (LightFluence), so it may be rough, but nothing may light a point outside the bounds.
    struct FogLight
    {
        // the light among the scene's (SceneShader::getLights)
        ASizeT index{};

        // a photometric light, whose light differs by the direction as its profile says
        bool photometric{};

        // the bounces off a spot's mirrored hull that no mirror images give (SpotHullWays), a light of their own beside
        // the spot's direct one
        bool traced{};

        // the environment, whose index is the number of the scene's lights
        bool environment{};

        // the environment's portals, for it and the directional lights (its sun), which come into a room through them:
        // null without any
        const EnvironmentPortals* portals{};

        // a directional light: the same from everywhere, from the direction axis, its cone's edge at the slope spread
        bool distant{};
        Float spread{};

        // the point the light falls off from by the squared distance (a spot's lies behind its shutter, where its cone
        // comes together), what adds to it because the light has a size, and the light at the distance 1, summed over
        // the wavelengths (a distant light's everywhere)
        Float4 center;
        Float sizeSquared{};
        Float power{};

        // The parts of a light whose light doesn't come from about its center: none for the others
        LightParts parts;

        // The same at the wavelengths of FogContext's reference: alike in every spectral context, also in those whose
        // wavelengths miss a lamp's lines (their power is 0)
        Float brightness{};

        // where it reaches: in front of a plane (through opening, across axis, from the height start on), and there
        // within a cone around the axis, as wide as coneRadius at the height start and coneSlope wider per height. The
        // beam's edge is soft from the cone of coreSlope on, within which the whole emitter shows
        bool frontOnly{};
        bool cone{};
        Float4 opening;
        Float4 axis;
        Float start{};
        Float coneRadius{};
        Float coneSlope{};
        Float coreSlope{};

        // Shortens the part of the ray between the distances to where the light reaches: false where there is none
        [[nodiscard]] bool clip(const Ray& ray, Float& from, Float& to) const noexcept;

        // About the share of the light that reaches 8 points of the ray within those bounds: less towards a beam's
        // edge, to the side of a surface that glows from its front (by Lambert's cosine, 1 on the mean), and in a room
        // with portals, which the environment lights through these (not for the directional lights: PortalShafts)
        [[nodiscard]] Float8 sharesAt(const Ray& ray, const Float8& distances) const noexcept;

        // Whether the light shines from about its center in all directions, so that the fog without samples needs no
        // row (FogRow) for what it brings (FogLightLanes::estimates)
        [[nodiscard]] bool isEstimated() const noexcept;

        // Whether what it brings can be guessed without its bounds where it is too faint to show: not a beam's, which
        // misses most rays, nor a distant light's (FogLightLanes::guesses)
        [[nodiscard]] bool isGuessed() const noexcept;

        // The same as add() with the power per the light's emittance, and no brightness
        static void addUnits(const LightInfo& light, ASizeT index, std::vector<FogLight>& lights);

        // Adds the light with the index to the list: none for a dark one, two for a spot with a mirrored hull.
        // emittance: its emitted spectrum in the context, reference: the one in FogContext's reference
        static void
        add(const LightInfo& light, ASizeT index, const spectral::Spectrum& emittance,
            const spectral::Spectrum& reference, std::vector<FogLight>& lights);
    };
}
