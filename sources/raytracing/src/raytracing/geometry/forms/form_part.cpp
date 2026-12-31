#include "raytracing/geometry/forms/form_part.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/form_facets.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <vector>

namespace raytracer
{
    namespace
    {
        // The steps around a full turn of the facets that stand for a CSG form's operands
        constexpr ASizeT Detail = 48;

        // The material that the form's surface names at the middle of a facet of it, seen from close before it
        [[nodiscard]] UInt_32 materialAt(const Form& form, const Facet& facet) noexcept
        {
            constexpr auto Third = static_cast<Float>(1.0 / 3.0);
            constexpr auto Close = static_cast<Float>(0.05);
            const auto first = zeroW(facet.v1 - facet.v0);
            const auto second = zeroW(facet.v2 - facet.v0);
            const auto normal = cross3(first, second);
            const auto doubleArea = length3(normal);
            if (!(doubleArea > Zero<Float>()))
            {
                return Zero<UInt_32>();
            }
            const auto unit = normal / Float4(doubleArea);
            const auto away = Close * vectorization::sqrt(doubleArea);
            const auto middle = (facet.v0 + facet.v1 + facet.v2) * Float4(Third);
            FacetIntersection hit{};
            const auto ray = RayCast(
                Ray(oneW(middle + unit * Float4(away)), -unit), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(),
                Infinity<Float>()
            );
            return form.findNearestIntersection(ray, nullptr, hit) < Infinity<Float>() ? hit.material : Zero<UInt_32>();
        }
    }

    std::shared_ptr<const Mesh> formPart(const Form& form, const UInt_32 material, FormParts& parts)
    {
        const auto key = std::pair(&form, material);
        if (const auto known = parts.find(key); known != parts.end())
        {
            return known->second;
        }
        const auto* const mesh = dynamic_cast<const Mesh*>(&form);
        std::vector<Facet> facets;
        if (mesh)
        {
            facets = mesh->getCoveredFacets(material);
        }
        else
        {
            facets = formFacets(form, Detail);
            std::erase_if(facets, [&](const Facet& facet) { return materialAt(form, facet) != material; });
        }
        auto part = std::shared_ptr<const Mesh>();
        if (!facets.empty())
        {
            part = Mesh::buildPartMesh(
                facets, mesh ? !mesh->isTwoSided() : form.isSolid(),
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }
        parts.emplace(key, part);
        return part;
    }
}
