#pragma once

#include "FacetEmitter.h"
#include "FacetTreeEmitter.h"
#include "TubeEmitter.h"

#include <vectorization.h>

#include <variant>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;
    struct FormLightGeometry;

    // What a point sees of a form light that isn't lit by its outline (LightInfo::form, a tube or facets): its
    // irradiance per radiance without shadows, those of its own parts included (exact for facets, for a tube the mean
    // of fixed points all along it, which the even samples make as good as exact), and the points its shadow rays go
    // to. Of a tree of facets (FacetTreeEmitter) the irradiance is an estimate only (estimated): its light is the mean
    // of its samples, each a point's cosine times its solid angle, and its samples take a third variable, which
    // picks the facet (picks).
    struct SurfaceLightView
    {
        // Points relative to the point that sees them: their unit directions and distances, and the solid angle per
        // unit of the two sample variables there (1 / density), 0 for a point that doesn't light it
        struct Samples
        {
            Float3x8 directions;
            Float8 distances;
            Float8 solidAngles;
            // the weights of the points' facets (FacetEmitter::weights; 1 for the others): what the lit share's
            // denominator takes besides the cosine and the solid angle
            Float8 weights;
        };

        // irradiance per radiance: the integral of the cosine to the point's normal over the solid angle
        Float projectedSolidAngle;

        // the same with weighted facets' light times their weights (the same without): what the lit share, with the
        // samples' weights in its denominator, is a share of
        Float weightedSolidAngle;

        // whether that is an estimate only, for the cutoffs of dim lights: the samples' mean is the light then
        bool estimated;

        SurfaceLightView(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept;

        // The points for 8 values of two sample variables in [0, 1), and of a third that picks a tree's facet; only
        // the first count of them count: each costs a way down a tree, and a ray to the surface that facets stand for
        [[nodiscard]] Samples sample(
            const Float8& xiX, const Float8& xiY, const Float8& xiPick = Zero<Float8>(),
            ASizeT count = Float8::SIZE
        ) const noexcept;

        // Whether the samples take the third variable
        [[nodiscard]] bool picks() const noexcept;

        // The density per solid angle with which sample gives the point of the light, relative to the point
        [[nodiscard]] Float density(const Float4& toPoint) const noexcept;

    private:
        // The distances of points on facets that stand for a surface (FacetEmitter::depth) moved along their unit
        // directions onto it. Those that a part before them hides stay behind it.
        [[nodiscard]] Float8
        onSurface(const Float3x8& directions, const Float8& distances, ASizeT count) const noexcept;

        // The points with the width of a tube's ends' edges (TubeEmitter::sample)
        [[nodiscard]] Samples sampleTube(const Float8& xiX, const Float8& xiY, Float edgeWidth) const noexcept;

        const FormLightGeometry* geometry;

        // the point relative to the light's position, for a tube in its form's space
        Float4 fromCenter;
        std::variant<TubeEmitter::View, FacetEmitter::View, FacetTreeEmitter::View> view;
    };
}
