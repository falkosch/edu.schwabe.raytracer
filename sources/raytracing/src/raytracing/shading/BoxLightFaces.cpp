#include "raytracing/shading/BoxLightFaces.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

#include <bit>

namespace raytracer
{
    namespace
    {
        // A face's clipped polygon in the face's own coordinates: along its tangents U and V, from -1 to 1 between
        // its sides; a corner per lane, zeros past them
        struct LocalPolygon
        {
            Float8 x;
            Float8 y;
        };
        static_assert(BoxLightFaces::MaxVertices <= Float8::SIZE);

        // the corners center - U - V, center + U - V, center + U + V, center - U + V in the face's own coordinates
        constexpr Float CornerX[4] = {-1, 1, 1, -1};
        constexpr Float CornerY[4] = {-1, -1, 1, 1};

        // Sutherland-Hodgman: the part of the quadrilateral above the plane through the origin, from the corners'
        // heights over it, also in the face's own coordinates (local). A convex polygon crosses the plane twice at
        // most; the guard only keeps rounding from writing past the end. One corner after the other: with the edges'
        // crossings and the corners as 8 candidates in lanes, gathered into their places by the corners' sides, a face
        // took 16 to 18 ns against 7 to 8 ns.
        [[nodiscard]] ASizeT clipAtHorizon(
            const Float4 (&corners)[4], const Float (&heights)[4], Float4 (&clipped)[BoxLightFaces::MaxVertices],
            LocalPolygon& local
        ) noexcept
        {
            auto count = Zero<ASizeT>();
            auto previous = corners[3];
            auto previousHeight = heights[3];
            auto previousX = CornerX[3];
            auto previousY = CornerY[3];
            for (auto i = Zero<ASizeT>(); i < 4; ++i)
            {
                const auto& corner = corners[i];
                const auto height = heights[i];
                if ((height >= Zero<Float>()) != (previousHeight >= Zero<Float>())
                    && count < BoxLightFaces::MaxVertices)
                {
                    const auto t = previousHeight / (previousHeight - height);
                    clipped[count] = previous + (corner - previous) * t;
                    local.x[count] = previousX + (CornerX[i] - previousX) * t;
                    local.y[count] = previousY + (CornerY[i] - previousY) * t;
                    ++count;
                }
                if (height >= Zero<Float>() && count < BoxLightFaces::MaxVertices)
                {
                    clipped[count] = corner;
                    local.x[count] = CornerX[i];
                    local.y[count] = CornerY[i];
                    ++count;
                }
                previous = corner;
                previousHeight = height;
                previousX = CornerX[i];
                previousY = CornerY[i];
            }
            return count;
        }

        // A face whose corners reach less than this share of its center's distance lights by the far field (its area at
        // its polygon's centroid): an error below 1e-4, where Lambert's formula would lose more to rounding
        constexpr auto FarFieldReach = static_cast<Float>(1e-2);

        // the corners of a box, one per lane: lane i lies on the positive side of the axis a where its bit a is set
        Float8 cornerSigns(const ASizeT axis) noexcept
        {
            switch (axis)
            {
            case 0:
                return Float8(
                    NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(),
                    One<Float>(), NegativeOne<Float>(), One<Float>()
                );
            case 1:
                return Float8(
                    NegativeOne<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>(), NegativeOne<Float>(),
                    NegativeOne<Float>(), One<Float>(), One<Float>()
                );
            default:
                return Float8(
                    NegativeOne<Float>(), NegativeOne<Float>(), NegativeOne<Float>(), NegativeOne<Float>(),
                    One<Float>(), One<Float>(), One<Float>(), One<Float>()
                );
            }
        }

        // The point of a face's convex polygon closest to the origin. Its edges in lanes: 12.5 to 18 ns against 30 to
        // 43 ns one by one where the point lies beside the face, 7 to 8 ns against 11 to 12 ns in front of it.
        Float4 nearestOnFace(const BoxLightFaces::Face& face) noexcept
        {
            // the foot of the perpendicular onto the face's plane, if it lies inside the polygon: on the same side of
            // all edges
            const auto foot = face.normal * dot3v(face.center, face.normal);
            // an edge per lane, from a corner to the next one around the polygon; the lanes past them from the first
            // corner to itself: on no side of it, and the corner its nearest point
            Float3 from[Float3x8::SIZE_SOA];
            Float3 to[Float3x8::SIZE_SOA];
            const auto first = convert<Float3>(face.vertices[0]);
            for (auto i = Zero<ASizeT>(); i < Float3x8::SIZE_SOA; ++i)
            {
                from[i] = i < face.vertexCount ? convert<Float3>(face.vertices[i]) : first;
                to[i] =
                    i + One<ASizeT>() < face.vertexCount ? convert<Float3>(face.vertices[i + One<ASizeT>()]) : first;
            }
            const auto a = Float3x8(from);
            const auto edges = Float3x8(to) - a;
            const auto sides = dot(cross(edges, Float3x8(convert<Float3>(foot)) - a), convert<Float3>(face.normal));
            if (isNegative(sides > Zero<Float8>()) == 0 || isNegative(sides < Zero<Float8>()) == 0)
            {
                return foot;
            }

            // the edges' points closest to the origin, and the nearest of them
            const auto lengthsSquared = dot(edges, edges);
            const auto t = select(
                lengthsSquared > Zero<Float8>(),
                clamp(-dot(a, edges) / lengthsSquared, Zero<Float8>(), One<Float8>()), Zero<Float8>()
            );
            const auto candidates = a + edges * t;
            const auto distancesSquared = dot(candidates, candidates);
            // a lane of the bits' 8; the first corner (lane 0's edge starts there) where no distance is a number
            const auto equal = static_cast<UInt_32>(isNegative(distancesSquared == minv(distancesSquared)));
            if (equal == Zero<UInt_32>())
            {
                return face.vertices[0];
            }
            return convert<Float4>(aos(candidates, static_cast<ASizeT>(std::countr_zero(equal))));
        }
    }

    BoxLightFaces::Face::Face() noexcept
        : vertices(), vertexCount(), triangleAreas(), area(), projectedSolidAngle()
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
        const auto heights = -(axes * toCenter);
        const auto& halfExtents = light.halfExtents;

        // the face on the point's side along an axis emits towards it if the point lies beyond its plane: the axes
        // beyond whose face the point lies and whose face has an area (its two other extents), and the sides, as bits
        const auto beyond = static_cast<UInt_32>(isNegative(
            ~(abs(heights) <= halfExtents)
            & (yzxw(halfExtents) > Zero<Float4>()) & (zxyw(halfExtents) > Zero<Float4>())
        ));
        const auto positives = static_cast<UInt_32>(isNegative(heights > Zero<Float4>()));
        ASizeT faceAxes[MaxFaces];
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            const auto positive = ((positives >> axis) & One<UInt_32>()) != Zero<UInt_32>();
            if (((beyond >> axis) & One<UInt_32>()) == Zero<UInt_32>()
                || !(light.emittingFaces & LightInfo::faceBit(axis, positive)))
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
        const auto cornerHeights = dot(corners, normal3);

        // the faces' rectangles clipped at the horizon, also in their own coordinates
        LocalPolygon locals[MaxFaces];
        const auto candidates = faceCount;
        faceCount = Zero<ASizeT>();
        for (auto candidate = Zero<ASizeT>(); candidate < candidates; ++candidate)
        {
            const auto axis = faceAxes[candidate];
            const auto positive = ((positives >> axis) & One<UInt_32>()) != Zero<UInt_32>();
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
                faceCorners[i] = convert<Float4>(aos(corners, cornerLanes[i]));
                faceHeights[i] = cornerHeights[cornerLanes[i]];
            }
            face.vertexCount = clipAtHorizon(faceCorners, faceHeights, face.vertices, locals[faceCount]);
            if (face.vertexCount >= 3)
            {
                ++faceCount;
            }
        }
        if (faceCount == Zero<ASizeT>())
        {
            return;
        }

        // The projected solid angle of a convex polygon above the horizon of the normal, seen from the origin
        // (Lambert's contour integral): half the sum over the edges of the angle they span times the cosine between the
        // normal and the normal of the plane through the edge and the origin. The edges' terms 8 at a time: the cross
        // product of an edge's ends is that plane's normal times the sine of the angle and the ends' lengths, their dot
        // product the cosine times the lengths. atan2 of both stays accurate for the short edges of a distant light,
        // acos doesn't. Both products of the ends c + a and c + b (c the face's center, a and b along its tangents U
        // and V) come from the edge in the face's own coordinates, so that they don't cancel for a face far away for its
        // size, as the products of its corners relative to the origin would: (c + a) x (c + b) = (b - a)_x c x U +
        // (b - a)_y c x V + (a_x b_y - a_y b_x) U x V, and (c + a) . (c + b) = c . c + (a + b)_x c . U + (a + b)_y c . V
        // + a_x b_x U . U + a_y b_y V . V (U and V orthogonal).
        //
        // Each face's polygon in a block of its own, a corner per lane, in the face's own coordinates: its triangles
        // (0, i + 1, i + 2) and its edges (from the corner before to each corner) are its corners one and two lanes
        // on and one lane back, gathered; the face's scale |U| |V| (the triangles' areas) and the products its edges'
        // terms take are the same in every lane. The lanes past a polygon's triangles and edges aren't read.
        using Index = Int8::ValueType;
        const auto nextCorners = Int8(1, 2, 3, 4, 5, 6, 7, 7);
        const auto secondNextCorners = Int8(2, 3, 4, 5, 6, 7, 7, 7);
        Float8 areas[MaxFaces];
        Float8 edgeTerms[MaxFaces];
        for (auto f = Zero<ASizeT>(); f < faceCount; ++f)
        {
            const auto& face = faces[f];
            const auto& [localX, localY] = locals[f];
            const auto* const xs = &localX[Zero<ASizeT>()];
            const auto* const ys = &localY[Zero<ASizeT>()];

            // the triangles' areas from their own coordinates
            const auto scale = length3(face.tangentU) * length3(face.tangentV);
            const auto x0 = Float8(xs[0]);
            const auto y0 = Float8(ys[0]);
            const auto doubled = (gather(xs, nextCorners) - x0) * (gather(ys, secondNextCorners) - y0)
                - (gather(ys, nextCorners) - y0) * (gather(xs, secondNextCorners) - x0);
            areas[f] = Half<Float8>() * vectorization::abs(doubled) * Float8(scale);

            const auto previousCorners =
                Int8(static_cast<Index>(face.vertexCount - One<ASizeT>()), 0, 1, 2, 3, 4, 5, 6);
            const auto aX = gather(xs, previousCorners);
            const auto aY = gather(ys, previousCorners);
            const auto& bX = localX;
            const auto& bY = localY;
            const auto edgeNormals = multiplyAdd(
                Float3x8(convert<Float3>(cross3(face.center, face.tangentU))), bX - aX,
                multiplyAdd(
                    Float3x8(convert<Float3>(cross3(face.center, face.tangentV))), bY - aY,
                    Float3x8(convert<Float3>(cross3(face.tangentU, face.tangentV))) * (aX * bY - aY * bX)
                )
            );
            const auto cosines = Float8(dot3(face.center, face.center))
                + (aX + bX) * Float8(dot3(face.center, face.tangentU))
                + (aY + bY) * Float8(dot3(face.center, face.tangentV))
                + aX * bX * Float8(dot3(face.tangentU, face.tangentU))
                + aY * bY * Float8(dot3(face.tangentV, face.tangentV));
            const auto sines = length(edgeNormals);
            const auto angles = vectorization::atan2(cosines, sines);
            edgeTerms[f] = select(sines > Zero<Float8>(), angles * dot(edgeNormals, normal3) / sines, Zero<Float8>());
        }

        // per face, without the faces that have no area
        const auto clipped = faceCount;
        faceCount = Zero<ASizeT>();
        for (auto f = Zero<ASizeT>(); f < clipped; ++f)
        {
            auto& face = faces[f];
            const auto& [localX, localY] = locals[f];
            face.area = Zero<Float>();
            auto centroidX = Zero<Float>();
            auto centroidY = Zero<Float>();
            for (auto i = Zero<ASizeT>(); i + Two<ASizeT>() < face.vertexCount; ++i)
            {
                const auto triangleArea = areas[f][i];
                face.triangleAreas[i] = triangleArea;
                face.area += triangleArea;
                centroidX += triangleArea * (localX[0] + localX[i + One<ASizeT>()] + localX[i + Two<ASizeT>()]);
                centroidY += triangleArea * (localY[0] + localY[i + One<ASizeT>()] + localY[i + Two<ASizeT>()]);
            }
            auto sum = Zero<Float>();
            for (auto i = Zero<ASizeT>(); i < face.vertexCount; ++i)
            {
                sum += edgeTerms[f][i];
            }
            face.projectedSolidAngle = Half<Float>() * vectorization::abs(sum);
            if (!(face.area > Zero<Float>()))
            {
                continue;
            }

            // a face small for its distance lights by the far field: Lambert's terms cancel to first order around it,
            // which rounding would dominate
            if (const auto centerDistanceSquared = dot3(face.center, face.center);
                dot3(face.tangentU, face.tangentU) + dot3(face.tangentV, face.tangentV)
                < sqr(FarFieldReach) * centerDistanceSquared)
            {
                const auto perThirdArea = One<Float>() / (static_cast<Float>(3) * face.area);
                const auto toCentroid =
                    face.center + face.tangentU * (centroidX * perThirdArea) + face.tangentV * (centroidY *
                        perThirdArea);
                const auto distanceSquared = dot3(toCentroid, toCentroid);
                const auto distance = vectorization::sqrt(distanceSquared);
                const auto cosine = max(dot3(toCentroid, normal) / distance, Zero<Float>());
                const auto faceCosine = max(-dot3(toCentroid, face.normal) / distance, Zero<Float>());
                face.projectedSolidAngle = face.area * cosine * faceCosine / distanceSquared;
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
        // rounding runs past it), and with it the triangle's start and area: those of the last start a lane has reached
        const auto shares = xiX * Float8(area);
        auto passed = Zero<Float8>();
        auto starts = Float8(triangleStarts[0]);
        auto areas = Float8(triangleAreas[0]);
        for (auto triangle = One<ASizeT>(); triangle < triangleCount; ++triangle)
        {
            const auto start = Float8(triangleStarts[triangle]);
            const auto reached = shares >= start;
            passed += select(reached, One<Float8>(), Zero<Float8>());
            starts = select(reached, start, starts);
            areas = select(reached, Float8(triangleAreas[triangle]), areas);
        }

        Float3 origins[Float3x8::SIZE_SOA];
        Float3 firsts[Float3x8::SIZE_SOA];
        Float3 seconds[Float3x8::SIZE_SOA];
        Float3 normals[Float3x8::SIZE_SOA];
        for (auto lane = Zero<ASizeT>(); lane < Float3x8::SIZE_SOA; ++lane)
        {
            const auto triangle = static_cast<ASizeT>(passed[lane]);
            const auto& face = faces[triangleFaces[triangle]];
            const auto index = triangleIndices[triangle];
            origins[lane] = convert<Float3>(face.vertices[0]);
            firsts[lane] = convert<Float3>(face.vertices[index + One<UInt_32>()]);
            seconds[lane] = convert<Float3>(face.vertices[index + Two<UInt_32>()]);
            normals[lane] = convert<Float3>(face.normal);
        }
        faceNormals = Float3x8(normals);

        // equal areas of the triangles by the square root of the share of their own area
        const auto s = vectorization::sqrt(
            clamp((shares - starts) / areas, Zero<Float8>(), One<Float8>())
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
            if (const auto distanceSquared = dot3(candidate, candidate); distanceSquared < nearestDistanceSquared)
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
        const auto centerHeight = dot3v(f.center, f.normal);
        const auto directionHeight = dot3v(reflectedDirection, f.normal);
        const auto tangentUSquared = dot3v(f.tangentU, f.tangentU);
        const auto tangentVSquared = dot3v(f.tangentV, f.tangentV);

        // where the ray meets the face's plane; a ray that runs away from it gets the plane's point far along it
        Float4 onPlane;
        if (x(directionHeight) < static_cast<Float>(-1e-6))
        {
            onPlane = reflectedDirection * (centerHeight / directionHeight);
        }
        else
        {
            // the lengths of the center and the tangents: one root of their squares in lanes
            const auto squares = blend<false, true, false, false>(
                blend<false, false, true, true>(dot3v(f.center, f.center), tangentVSquared), tangentUSquared
            );
            const auto distant = Float4(static_cast<Float>(1e3)) * horizontalSum3v(sqrt(squares));
            onPlane = f.normal * centerHeight + (reflectedDirection - f.normal * directionHeight) * distant;
        }

        // clamped to the face: along U and V in the lanes x and y (5.7 to 9.3 ns against 7.4 to 11.2 ns one by one)
        const auto along = MFloat4x4(f.tangentU, f.tangentV, Zero<Float4>(), Zero<Float4>()) * (onPlane - f.center);
        const auto squares = blend<false, true, true, true>(
            tangentUSquared, blend<false, false, true, true>(tangentVSquared, One<Float4>())
        );
        const auto uv = clamp(along / squares, NegativeOne<Float4>(), One<Float4>());
        return f.center + f.tangentU * xxxx(uv) + f.tangentV * yyyy(uv);
    }
}
