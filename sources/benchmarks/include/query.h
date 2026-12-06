#pragma once

#include <raytracing/geometry/FacetIntersection.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

namespace benchmarks
{
    using namespace vectorization;
    using namespace primitives;
    using namespace raytracer;

    // the nearest hit, any hit, or the spans inside the mesh (a closed one, as a CSG operand) with their first entry
    enum class Query { Nearest, Any, Spans };

    [[nodiscard]] const char* nameOf(Query query) noexcept;

    // the mesh's nearest or any-hit query through its production entry point; for the spans the distance of the first
    // bound ahead within the ray's reach, an entry or, where the ray starts inside, an exit (the reach where there is
    // none): the nearest hit where the ray culls nothing, or back faces from outside
    [[nodiscard]] Float
    trace(Query query, const Mesh& mesh, const RayCast& rayCast, FacetIntersection& intersection) noexcept;
}
