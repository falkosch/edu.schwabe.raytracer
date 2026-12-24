#pragma once

#include "../geometry/forms/Form.h"

#include <vectorization.h>

#include <optional>
#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A flat-sided form as the shape of a light (FormLightGeometry): its facets in world space, relative to the light's
    // position, each lighting by its exact form factor (Lambert's, clipped at the horizon). Shadow rays go to the
    // facets by the light they bring, to points spread evenly over them. Facets that hide others do so as any object,
    // by the shadow rays. An open mesh's facets light from both sides (each twice, once turned around). Goursat's
    // surface, a lathe and a CSG form of curved operands light as facets between points
    // of them, and as much as the surfaces themselves; their shadow rays go through them to the surfaces
    // (SurfaceLightView).
    struct FacetEmitter
    {
        // a box frame has 96, an open Goursat surface 576, finer meshes are too many to weigh at every hit
        static constexpr ASizeT MaxFacets = 576;

        // 8 facets in lanes: a corner, the edges to the other two, the outward unit normal and the area (0 for a lane
        // without a facet)
        struct Block
        {
            Float3x8 corners;
            Float3x8 firstEdges;
            Float3x8 secondEdges;
            Float3x8 normals;
            Float8 areas;
        };

        // One facet, for the samples
        struct Facet
        {
            Float4 corner;
            Float4 firstEdge;
            Float4 secondEdge;
            Float4 normal;
            Float area{};
        };

        // The facets as a point sees them: where each one's share of the light begins (and the last one's ends), and
        // the light of all per radiance, without what they hide of each other. The starts are scalars on purpose: a
        // running sum in the facets' order, read by a binary search and by index, never as a vector.
        struct View
        {
            Float starts[MaxFacets + 1];
            Float projectedSolidAngle{};
            // the same with each facet's light times its weight (weights): what the starts add up to
            Float weightedSolidAngle{};
        };

        // Points of the facets relative to the point that sees them, and the solid angle per unit of the two sample
        // variables there (1 / density)
        struct Samples
        {
            Float3x8 toPoints;
            Float8 solidAngles;
            // the weights of the points' facets (1 without weights)
            Float8 weights;
        };

        std::vector<Block> blocks;
        std::vector<Facet> facets;

        // A weight per facet, in the blocks' lanes, by which the samples pick it besides its light (an image's
        // brightness on it: weigh_facets_by_image.h); empty for none. With weights of mean 1 over the light a point
        // sees, the weighted light is that light: a ratio estimator takes the samples' weights in its denominator
        std::vector<Float8> weights;

        // How far the form's surface is from the facets that stand for it, and its area per theirs (a flat-sided form's
        // own: 0 and 1)
        Float depth{Zero<Float>()};
        Float areaScale{One<Float>()};

        // The form's, its points placed by the matrix (a box's, a truncated pyramid's, a slab solid's, a mesh's, a
        // Goursat surface's, a lathe's, or a finite CSG node's or layer's: the parts of its operands' facets on its
        // surface, csgFacets, of as many steps around a full turn as fit, 48 to 4), or none if it isn't one of these or
        // has too many facets (more than maxFacets: MaxFacets for a light of its own, more for the facets of a
        // FacetTreeEmitter)
        [[nodiscard]] static std::optional<FacetEmitter>
        of(const Form& form, const MFloat4x4& model, ASizeT maxFacets = MaxFacets);

        // Up to 8 facets in the lanes of a block, the other lanes without area
        [[nodiscard]] static Block blockOf(const Facet* facets, ASizeT count) noexcept;

        [[nodiscard]] Float area() const noexcept;

        // Sets the weights, one per facet (none for an empty list)
        void weigh(std::span<const Float> perFacet);

        // The light per radiance that each of a block's facets brings to a point (relative to the light's position) of
        // a surface of the normal: its exact form factor, clipped at the horizon
        [[nodiscard]] static Float8 lightOf(const Block& block, const Float4& point, const Float4& normal) noexcept;

        // What a point (relative to the light's position) of a surface of the normal sees of the facets
        [[nodiscard]] View viewFrom(const Float4& point, const Float4& normal) const noexcept;

        // The points for 8 values of two sample variables in [0, 1)
        [[nodiscard]] Samples
        sample(const View& view, const Float4& point, const Float8& xiX, const Float8& xiY) const noexcept;

        // The density per solid angle with which sample gives the direction to the point of the surface, relative to
        // the view's
        [[nodiscard]] Float
        density(const View& view, const Float4& point, const Float4& toPoint, Float tolerance) const noexcept;
    };
}
