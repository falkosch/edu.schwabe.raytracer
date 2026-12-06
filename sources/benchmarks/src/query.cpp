#include "query.h"

#include <raytracing/geometry/forms/SpanList.h>

namespace benchmarks
{
    const char* nameOf(const Query query) noexcept
    {
        return query == Query::Nearest ? "nearest" : query == Query::Any ? "any" : "spans";
    }

    Float trace(const Query query, const Mesh& mesh, const RayCast& rayCast, FacetIntersection& intersection) noexcept
    {
        if (query == Query::Spans)
        {
            SpanList spans;
            mesh.findSpans(rayCast, spans);
            for (const auto& span : spans)
            {
                const auto ahead = span.entry.distance >= Zero<Float>() ? span.entry.distance : span.exit.distance;
                if (ahead >= Zero<Float>())
                {
                    return ahead < rayCast.maxDistance ? ahead : rayCast.maxDistance;
                }
            }
            return rayCast.maxDistance;
        }
        return query == Query::Nearest
                   ? mesh.findNearestIntersection(rayCast, nullptr, intersection)
                   : mesh.findAnyIntersection(rayCast, nullptr, intersection);
    }
}
