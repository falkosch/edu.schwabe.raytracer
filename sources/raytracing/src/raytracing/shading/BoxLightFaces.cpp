#include "raytracing/shading/BoxLightFaces.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

namespace raytracer
{
    namespace
    {
        // Sutherland-Hodgman: the part of the quadrilateral above the plane through the origin, from the corners'
        // heights over it. A convex polygon crosses the plane twice at most; the guard only keeps rounding from
        // writing past the end.
        ASizeT clipAtHorizon(
            const Float4 (&corners)[4], const Float (&heights)[4], Float4 (&clipped)[BoxLightFaces::MaxVertices]
        ) noexcept
        {
            auto count = Zero<ASizeT>();
            auto previous = corners[3];
            auto previousHeight = heights[3];
            for (auto i = Zero<ASizeT>(); i < 4; ++i)
            {
                const auto& corner = corners[i];
                const auto height = heights[i];
                if ((height >= Zero<Float>()) != (previousHeight >= Zero<Float>())
                    && count < BoxLightFaces::MaxVertices)
                {
                    clipped[count++] = previous + (corner - previous) * (previousHeight / (previousHeight - height));
                }
                if (height >= Zero<Float>() && count < BoxLightFaces::MaxVertices)
                {
                    clipped[count++] = corner;
                }
                previous = corner;
                previousHeight = height;
            }
            return count;
        }

        // the corners of a box, one per lane: lane i lies on the positive side of the axis a where its bit a is set
        constexpr ASizeT BoxCorners = Float3x8::SIZE_SOA;

        Float8 cornerSigns(const ASizeT axis) noexcept
        {
            switch (axis)
            {
            case 0:
                return Float8(-1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f);
            case 1:
                return Float8(-1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f);
            default:
                return Float8(-1.0f, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
            }
        }

        // the triangles and edges of the faces' polygons, padded to blocks of 8 lanes
        constexpr ASizeT MaxTriangleLanes = 2 * Float3x8::SIZE_SOA;
        constexpr ASizeT MaxEdgeLanes = 2 * Float3x8::SIZE_SOA;
        static_assert(BoxLightFaces::MaxFaces * (BoxLightFaces::MaxVertices - 2) <= MaxTriangleLanes);
        static_assert(BoxLightFaces::MaxFaces * BoxLightFaces::MaxVertices <= MaxEdgeLanes);

        // The point of the segment from a to b closest to the origin
        Float4 nearestOnSegment(const Float4& a, const Float4& b) noexcept
        {
            const auto edge = b - a;
            const auto edgeLengthSquared = dot3(edge, edge);
            const auto t = edgeLengthSquared > Zero<Float>()
                               ? clamp(-dot3(a, edge) / edgeLengthSquared, Zero<Float>(), One<Float>())
                               : Zero<Float>();
            return a + edge * t;
        }

        // The point of a face's convex polygon closest to the origin
        Float4 nearestOnFace(const BoxLightFaces::Face& face) noexcept
        {
            // the foot of the perpendicular onto the face's plane, if it lies inside the polygon: on the same side of
            // all edges
            const auto foot = face.normal * dot3(face.center, face.normal);
            auto inFront = false;
            auto behind = false;
            for (auto i = Zero<ASizeT>(); i < face.vertexCount; ++i)
            {
                const auto& a = face.vertices[i];
                const auto& b = face.vertices[(i + One<ASizeT>()) % face.vertexCount];
                const auto side = dot3(face.normal, cross3(b - a, foot - a));
                inFront = inFront || side > Zero<Float>();
                behind = behind || side < Zero<Float>();
            }
            if (!(inFront && behind))
            {
                return foot;
            }

            auto nearest = face.vertices[0];
            auto nearestDistanceSquared = dot3(nearest, nearest);
            for (auto i = Zero<ASizeT>(); i < face.vertexCount; ++i)
            {
                const auto candidate = nearestOnSegment(
                    face.vertices[i], face.vertices[(i + One<ASizeT>()) % face.vertexCount]
                );
                const auto distanceSquared = dot3(candidate, candidate);
                if (distanceSquared < nearestDistanceSquared)
                {
                    nearest = candidate;
                    nearestDistanceSquared = distanceSquared;
                }
            }
            return nearest;
        }
    }

    BoxLightFaces::Face::Face()
        : vertices(), vertexCount(), triangleAreas(), area(), projectedSolidAngle(), normal(), center(), tangentU(),
          tangentV()
    {
    }

    BoxLightFaces::BoxLightFaces(const LightInfo& light, const Float4& point, const Float4& normal) noexcept
        : faces(), faceCount(), area(), projectedSolidAngle(), triangleStarts(), triangleAreas(), triangleFaces(),
          triangleIndices(), triangleCount()
    {
        // the box's axes as rows: the columns of the orientation
        const auto axes = transpose(light.orientation);
        const Float4 axisDirections[3] = {axes.row0, axes.row1, axes.row2};
        const auto toCenter = zeroW(light.position - point);
        // the point's heights over the box's center along the three axes at once
        alignas(XMM_ALIGNMENT) Float heights[Float4::SIZE];
        store(-(axes * toCenter), heights);
        alignas(XMM_ALIGNMENT) Float halfExtents[Float4::SIZE];
        store(light.halfExtents, halfExtents);

        // the face on the point's side along an axis emits towards it if the point lies beyond its plane
        ASizeT faceAxes[MaxFaces];
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            const auto positive = heights[axis] > Zero<Float>();
            const auto u = (axis + One<ASizeT>()) % 3;
            const auto v = (axis + Two<ASizeT>()) % 3;
            if (vectorization::abs(heights[axis]) <= halfExtents[axis]
                || !(light.emittingFaces & LightInfo::faceBit(axis, positive))
                || !(halfExtents[u] > Zero<Float>() && halfExtents[v] > Zero<Float>()))
            {
                continue;
            }
            faceAxes[faceCount++] = axis;
        }
        if (faceCount == Zero<ASizeT>())
        {
            return;
        }

        // the box's 8 corners relative to the point and their heights over the point's horizon, in lanes
        const auto normal3 = convert<Float3>(normal);
        auto corners = Float3x8(convert<Float3>(toCenter));
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            corners = multiplyAdd(
                Float3x8(convert<Float3>(axisDirections[axis])), cornerSigns(axis) * Float8(halfExtents[axis]), corners
            );
        }
        Float3 boxCorners[BoxCorners];
        alignas(YMM_ALIGNMENT) Float cornerHeights[BoxCorners];
        store(corners, boxCorners);
        store(dot(corners, normal3), cornerHeights);

        // the faces' rectangles clipped at the horizon
        const auto candidates = faceCount;
        faceCount = Zero<ASizeT>();
        for (auto candidate = Zero<ASizeT>(); candidate < candidates; ++candidate)
        {
            const auto axis = faceAxes[candidate];
            const auto positive = heights[axis] > Zero<Float>();
            const auto u = (axis + One<ASizeT>()) % 3;
            const auto v = (axis + Two<ASizeT>()) % 3;

            auto& face = faces[faceCount];
            face.normal = positive ? axisDirections[axis] : -axisDirections[axis];
            face.center = toCenter + face.normal * halfExtents[axis];
            face.tangentU = axisDirections[u] * halfExtents[u];
            face.tangentV = axisDirections[v] * halfExtents[v];
            // center - U - V, center + U - V, center + U + V, center - U + V among the box's corners
            const auto side = positive ? One<ASizeT>() << axis : Zero<ASizeT>();
            const auto alongU = One<ASizeT>() << u;
            const auto alongV = One<ASizeT>() << v;
            const ASizeT cornerLanes[4] = {side, side | alongU, side | alongU | alongV, side | alongV};
            Float4 faceCorners[4];
            Float faceHeights[4];
            for (auto i = Zero<ASizeT>(); i < 4; ++i)
            {
                faceCorners[i] = convert<Float4>(boxCorners[cornerLanes[i]]);
                faceHeights[i] = cornerHeights[cornerLanes[i]];
            }
            face.vertexCount = clipAtHorizon(faceCorners, faceHeights, face.vertices);
            if (face.vertexCount >= 3)
            {
                ++faceCount;
            }
        }
        if (faceCount == Zero<ASizeT>())
        {
            return;
        }

        // the polygons' triangles (vertices[0], vertices[i + 1], vertices[i + 2]) and edges (from the vertex before
        // to each vertex), those of all faces side by side; the lanes beyond them hold zero vectors
        Float3 triangleOrigins[MaxTriangleLanes];
        Float3 triangleFirsts[MaxTriangleLanes];
        Float3 triangleSeconds[MaxTriangleLanes];
        Float3 edgeStarts[MaxEdgeLanes];
        Float3 edgeEnds[MaxEdgeLanes];
        auto triangles = Zero<ASizeT>();
        auto edges = Zero<ASizeT>();
        for (auto f = Zero<ASizeT>(); f < faceCount; ++f)
        {
            const auto& face = faces[f];
            for (auto i = Zero<ASizeT>(); i + Two<ASizeT>() < face.vertexCount; ++i, ++triangles)
            {
                triangleOrigins[triangles] = convert<Float3>(face.vertices[0]);
                triangleFirsts[triangles] = convert<Float3>(face.vertices[i + One<ASizeT>()]);
                triangleSeconds[triangles] = convert<Float3>(face.vertices[i + Two<ASizeT>()]);
            }
            auto previous = convert<Float3>(face.vertices[face.vertexCount - One<ASizeT>()]);
            for (auto i = Zero<ASizeT>(); i < face.vertexCount; ++i, ++edges)
            {
                edgeStarts[edges] = previous;
                previous = convert<Float3>(face.vertices[i]);
                edgeEnds[edges] = previous;
            }
        }

        // the triangles' areas, 8 at a time
        alignas(YMM_ALIGNMENT) Float areas[MaxTriangleLanes];
        for (auto first = Zero<ASizeT>(); first < triangles; first += Float3x8::SIZE_SOA)
        {
            const auto origins = Float3x8(triangleOrigins + first);
            store(
                Float8(Half<Float>())
                    * length(cross(Float3x8(triangleFirsts + first) - origins, Float3x8(triangleSeconds + first) - origins)),
                areas + first
            );
        }
        // The projected solid angle of a convex polygon above the horizon of the normal, seen from the origin
        // (Lambert's contour integral): half the sum over the edges of the angle they span times the cosine between the
        // normal and the normal of the plane through the edge and the origin. The edges' terms 8 at a time: the cross
        // product of an edge's ends is that plane's normal times the sine of the angle and the ends' lengths, their dot
        // product the cosine times the lengths. atan2 of both stays accurate for the short edges of a distant light,
        // acos doesn't.
        alignas(YMM_ALIGNMENT) Float edgeTerms[MaxEdgeLanes];
        for (auto first = Zero<ASizeT>(); first < edges; first += Float3x8::SIZE_SOA)
        {
            const auto starts = Float3x8(edgeStarts + first);
            const auto ends = Float3x8(edgeEnds + first);
            const auto edgeNormals = cross(starts, ends);
            const auto sines = length(edgeNormals);
            const auto angles = vectorization::atan2(dot(starts, ends), sines);
            store(
                select(sines > Zero<Float8>(), angles * dot(edgeNormals, normal3) / sines, Zero<Float8>()),
                edgeTerms + first
            );
        }

        // per face, without the faces that have no area
        const auto clipped = faceCount;
        faceCount = Zero<ASizeT>();
        auto triangle = Zero<ASizeT>();
        auto edge = Zero<ASizeT>();
        for (auto f = Zero<ASizeT>(); f < clipped; ++f)
        {
            auto& face = faces[f];
            face.area = Zero<Float>();
            for (auto i = Zero<ASizeT>(); i + Two<ASizeT>() < face.vertexCount; ++i, ++triangle)
            {
                face.triangleAreas[i] = areas[triangle];
                face.area += areas[triangle];
            }
            auto sum = Zero<Float>();
            for (auto i = Zero<ASizeT>(); i < face.vertexCount; ++i, ++edge)
            {
                sum += edgeTerms[edge];
            }
            face.projectedSolidAngle = Half<Float>() * vectorization::abs(sum);
            if (!(face.area > Zero<Float>()))
            {
                continue;
            }

            // where the face's triangles lie in the total area
            for (auto i = Zero<ASizeT>(); i + Two<ASizeT>() < face.vertexCount; ++i, ++triangleCount)
            {
                triangleStarts[triangleCount] = area;
                triangleAreas[triangleCount] = face.triangleAreas[i];
                triangleFaces[triangleCount] = static_cast<UInt_32>(faceCount);
                triangleIndices[triangleCount] = static_cast<UInt_32>(i);
                area += face.triangleAreas[i];
            }
            projectedSolidAngle += face.projectedSolidAngle;
            if (faceCount != f)
            {
                faces[faceCount] = face;
            }
            ++faceCount;
        }
    }

    BoxLightFaces::Triangle BoxLightFaces::triangleAt(const Float x) const noexcept
    {
        // walk the triangles to the one that covers x of the total area, the last one if rounding runs past it
        auto remaining = x * area;
        for (auto f = Zero<ASizeT>(); f < faceCount; ++f)
        {
            for (auto i = Zero<ASizeT>(); i + Two<ASizeT>() < faces[f].vertexCount; ++i)
            {
                const auto triangleArea = faces[f].triangleAreas[i];
                if (remaining < triangleArea)
                {
                    return {f, i, remaining / triangleArea};
                }
                remaining -= triangleArea;
            }
        }
        const auto last = faceCount - One<ASizeT>();
        return {last, faces[last].vertexCount - Two<ASizeT>() - One<ASizeT>(), One<Float>()};
    }

    Float4 BoxLightFaces::samplePoint(const Float4& xi, ASizeT& face) const noexcept
    {
        const auto triangle = triangleAt(x(xi));
        face = triangle.face;

        // equal areas of the triangle by the square root of x
        const auto& vertices = faces[face].vertices;
        const auto& a = vertices[0];
        const auto s = vectorization::sqrt(triangle.x);
        return a + (vertices[triangle.index + One<ASizeT>()] - a) * (s * (One<Float>() - y(xi)))
            + (vertices[triangle.index + Two<ASizeT>()] - a) * (s * y(xi));
    }

    Float3x8 BoxLightFaces::samplePoints(const Float8& xiX, const Float8& xiY, Float3x8& faceNormals) const noexcept
    {
        // each lane's triangle: the number of triangles that end before its share of the total area (the last one if
        // rounding runs past it)
        const auto shares = xiX * Float8(area);
        auto passed = Zero<Float8>();
        for (auto triangle = One<ASizeT>(); triangle < triangleCount; ++triangle)
        {
            passed += select(shares >= Float8(triangleStarts[triangle]), One<Float8>(), Zero<Float8>());
        }
        alignas(YMM_ALIGNMENT) Float lanesPassed[Float3x8::SIZE_SOA];
        store(passed, lanesPassed);

        alignas(YMM_ALIGNMENT) Float starts[Float3x8::SIZE_SOA];
        alignas(YMM_ALIGNMENT) Float areas[Float3x8::SIZE_SOA];
        Float3 origins[Float3x8::SIZE_SOA];
        Float3 firsts[Float3x8::SIZE_SOA];
        Float3 seconds[Float3x8::SIZE_SOA];
        Float3 normals[Float3x8::SIZE_SOA];
        for (auto lane = Zero<ASizeT>(); lane < Float3x8::SIZE_SOA; ++lane)
        {
            const auto triangle = static_cast<ASizeT>(lanesPassed[lane]);
            const auto& face = faces[triangleFaces[triangle]];
            const auto index = triangleIndices[triangle];
            starts[lane] = triangleStarts[triangle];
            areas[lane] = triangleAreas[triangle];
            origins[lane] = convert<Float3>(face.vertices[0]);
            firsts[lane] = convert<Float3>(face.vertices[index + One<UInt_32>()]);
            seconds[lane] = convert<Float3>(face.vertices[index + Two<UInt_32>()]);
            normals[lane] = convert<Float3>(face.normal);
        }
        faceNormals = Float3x8(normals);

        // equal areas of the triangles by the square root of the share of their own area
        const auto s = vectorization::sqrt(
            clamp((shares - Float8(starts)) / Float8(areas), Zero<Float8>(), One<Float8>())
        );
        const auto alongSecond = s * xiY;
        const auto a = Float3x8(origins);
        return multiplyAdd(
            Float3x8(seconds) - a, alongSecond, multiplyAdd(Float3x8(firsts) - a, s - alongSecond, a)
        );
    }

    Float4 BoxLightFaces::nearestPoint(ASizeT& face) const noexcept
    {
        face = Zero<ASizeT>();
        auto nearest = nearestOnFace(faces[0]);
        auto nearestDistanceSquared = dot3(nearest, nearest);
        for (auto f = One<ASizeT>(); f < faceCount; ++f)
        {
            const auto candidate = nearestOnFace(faces[f]);
            const auto distanceSquared = dot3(candidate, candidate);
            if (distanceSquared < nearestDistanceSquared)
            {
                face = f;
                nearest = candidate;
                nearestDistanceSquared = distanceSquared;
            }
        }
        return nearest;
    }

    Float4 BoxLightFaces::representativePoint(const ASizeT face, const Float4& reflectedDirection) const noexcept
    {
        const auto& f = faces[face];
        // the point lies in front of the face: dot3(center, normal) < 0
        const auto centerHeight = dot3(f.center, f.normal);
        const auto directionHeight = dot3(reflectedDirection, f.normal);

        // where the ray meets the face's plane; a ray that runs away from it gets the plane's point far along it
        Float4 onPlane;
        if (directionHeight < -1e-6f)
        {
            onPlane = reflectedDirection * (centerHeight / directionHeight);
        }
        else
        {
            const auto distant = 1e3f * (length3(f.center) + length3(f.tangentU) + length3(f.tangentV));
            onPlane = f.normal * centerHeight + (reflectedDirection - f.normal * directionHeight) * distant;
        }

        // clamped to the face
        const auto offset = onPlane - f.center;
        const auto u = clamp(
            dot3(offset, f.tangentU) / dot3(f.tangentU, f.tangentU), NegativeOne<Float>(), One<Float>()
        );
        const auto v = clamp(
            dot3(offset, f.tangentV) / dot3(f.tangentV, f.tangentV), NegativeOne<Float>(), One<Float>()
        );
        return f.center + f.tangentU * u + f.tangentV * v;
    }
}
