#include "raytracing/geometry/forms/meshes/parse_off.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/meshes/next_line.h"
#include "raytracing/geometry/forms/meshes/take_number.h"

namespace raytracer
{
    bool parseOFF(
        std::string_view text, std::vector<Float4>& vertices, std::vector<UInt3>& facetIndices, std::string& error
    )
    {
        vertices.clear();
        facetIndices.clear();
        const auto fail = [&vertices, &facetIndices, &error](std::string reason)
        {
            vertices.clear();
            facetIndices.clear();
            error = std::move(reason);
            return false;
        };

        std::string_view line;
        auto header = false;
        while (!header && nextLine(text, line))
        {
            header = line == "OFF";
        }
        if (!header)
        {
            return fail("it has no line OFF");
        }

        auto vertexCount = Zero<ASizeT>();
        auto facetCount = Zero<ASizeT>();
        if (!nextLine(text, line) || !takeNumber(line, vertexCount) || !takeNumber(line, facetCount))
        {
            return fail("its numbers of vertices and facets don't read");
        }
        if (vertexCount == Zero<ASizeT>() || facetCount == Zero<ASizeT>())
        {
            return fail("it has no vertices or no facets");
        }
        // a line per vertex and facet, each of five characters or more ("0 0 0"): no room for more of them
        constexpr ASizeT LeastLineLength = 5;
        if (vertexCount > text.size() / LeastLineLength || facetCount > text.size() / LeastLineLength)
        {
            return fail(
                "it names " + std::to_string(vertexCount) + " vertices and " + std::to_string(facetCount)
                + " facets, more than it holds"
            );
        }

        vertices.resize(vertexCount);
        for (auto index = Zero<ASizeT>(); index < vertexCount; ++index)
        {
            if (!nextLine(text, line))
            {
                return fail(
                    "it ends after " + std::to_string(index) + " of " + std::to_string(vertexCount) + " vertices"
                );
            }
            auto x = Zero<Float>();
            auto y = Zero<Float>();
            auto z = Zero<Float>();
            if (!takeNumber(line, x) || !takeNumber(line, y) || !takeNumber(line, z))
            {
                return fail("its vertex " + std::to_string(index) + " doesn't read");
            }
            vertices[index] = Float4{x, y, z, One<Float>()};
        }

        facetIndices.resize(facetCount);
        for (auto index = Zero<ASizeT>(); index < facetCount; ++index)
        {
            if (!nextLine(text, line))
            {
                return fail("it ends after " + std::to_string(index) + " of " + std::to_string(facetCount) + " facets");
            }
            auto corners = Zero<ASizeT>();
            if (!takeNumber(line, corners) || corners != 3)
            {
                return fail("its facet " + std::to_string(index) + " isn't a triangle");
            }
            auto v0 = Zero<UInt>();
            auto v1 = Zero<UInt>();
            auto v2 = Zero<UInt>();
            if (!takeNumber(line, v0) || !takeNumber(line, v1) || !takeNumber(line, v2))
            {
                return fail("its facet " + std::to_string(index) + " doesn't read");
            }
            if (v0 >= vertexCount || v1 >= vertexCount || v2 >= vertexCount)
            {
                return fail("its facet " + std::to_string(index) + " names a vertex that isn't there");
            }
            facetIndices[index] = UInt3{v0, v1, v2};
        }
        return true;
    }
}
