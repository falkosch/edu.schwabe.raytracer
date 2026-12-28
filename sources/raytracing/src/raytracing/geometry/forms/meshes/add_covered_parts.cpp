#include "raytracing/geometry/forms/meshes/add_covered_parts.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // How often a facet is quartered at an outline: at least, whatever its size (a card's leaf then takes 64 parts
        // or more), and at most
        constexpr ASizeT LeastSplits = 3;
        constexpr ASizeT MostSplits = 6;

        void addParts(
            const Facet& facet, const FacetTexCoords4& texCoords, const CutoutMask& mask, const Float leastArea,
            const ASizeT splits, std::vector<Facet>& parts
        )
        {
            const auto covered = mask.coverageWithin(
                min(texCoords.v0, min(texCoords.v1, texCoords.v2)), max(texCoords.v0, max(texCoords.v1, texCoords.v2))
            );
            if (!(covered > Zero<Float>()))
            {
                return;
            }
            const auto area = Half<Float>() * length3(cross3(facet.v1 - facet.v0, facet.v2 - facet.v0));
            if (covered >= One<Float>() || splits == MostSplits || (splits >= LeastSplits && area <= leastArea))
            {
                const auto middle =
                    (texCoords.v0 + texCoords.v1 + texCoords.v2) * Float4(static_cast<Float>(1.0 / 3.0));
                if (covered >= One<Float>() || mask.covers(middle))
                {
                    parts.push_back(facet);
                }
                return;
            }
            const auto between = [](const Float4& a, const Float4& b) { return Half<Float4>() * (a + b); };
            const auto p01 = between(facet.v0, facet.v1);
            const auto p12 = between(facet.v1, facet.v2);
            const auto p20 = between(facet.v2, facet.v0);
            const auto t01 = between(texCoords.v0, texCoords.v1);
            const auto t12 = between(texCoords.v1, texCoords.v2);
            const auto t20 = between(texCoords.v2, texCoords.v0);
            const auto next = splits + One<ASizeT>();
            addParts(Facet{facet.v0, p01, p20}, FacetTexCoords4{texCoords.v0, t01, t20}, mask, leastArea, next, parts);
            addParts(Facet{p01, facet.v1, p12}, FacetTexCoords4{t01, texCoords.v1, t12}, mask, leastArea, next, parts);
            addParts(Facet{p20, p12, facet.v2}, FacetTexCoords4{t20, t12, texCoords.v2}, mask, leastArea, next, parts);
            addParts(Facet{p01, p12, p20}, FacetTexCoords4{t01, t12, t20}, mask, leastArea, next, parts);
        }
    }

    void addCoveredParts(
        const Facet& facet, const FacetTexCoords4& texCoords, const CutoutMask& mask, const Float leastArea,
        std::vector<Facet>& parts
    )
    {
        addParts(facet, texCoords, mask, leastArea, Zero<ASizeT>(), parts);
    }
}
