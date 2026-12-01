#include "raytracing/shading/SpotLightPatch.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT MaxVertices = SpotLightPatch::MaxVertices;
        constexpr ASizeT DiscEdges = SpotLightPatch::DiscEdges;

        // the smallest cosine and area divided by: a direction along the shutter's plane, a triangle without area
        constexpr Float Tiny = 1e-12f;

        // A part of the emitter whose corners reach less than this share of its distance from its centroid lights by the
        // far field (its area at its centroid): an error below 1e-4, where Lambert's formula would lose more to rounding
        constexpr Float FarFieldReach = 1e-2f;

        // The unit disc as a polygon of DiscEdges corners with the disc's area, the first corner on the u axis
        struct DiscCorners
        {
            Float u[DiscEdges];
            Float v[DiscEdges];

            // the radius of the corners, sqrt(2 pi / (n sin(2 pi / n))), and of the circle inscribed in the polygon
            Float cornerRadius;
            Float inscribedRadius;

            DiscCorners() noexcept : u(), v(), cornerRadius(), inscribedRadius()
            {
                const auto edges = static_cast<double>(DiscEdges);
                const auto step = 2.0 * std::numbers::pi / edges;
                const auto radius = std::sqrt(2.0 * std::numbers::pi / (edges * std::sin(step)));
                cornerRadius = static_cast<Float>(radius);
                inscribedRadius = static_cast<Float>(radius * std::cos(0.5 * step));
                for (auto i = Zero<ASizeT>(); i < DiscEdges; ++i)
                {
                    const auto angle = step * static_cast<double>(i);
                    u[i] = static_cast<Float>(radius * std::cos(angle));
                    v[i] = static_cast<Float>(radius * std::sin(angle));
                }
            }
        };

        const DiscCorners& discCorners() noexcept
        {
            static const DiscCorners corners;
            return corners;
        }

        // The disc of the radius around the center as a polygon of the disc's area
        ASizeT discPolygon(
            const Float centerU, const Float centerV, const Float radius, Float (&u)[MaxVertices],
            Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            for (auto i = Zero<ASizeT>(); i < DiscEdges; ++i)
            {
                u[i] = centerU + radius * corners.u[i];
                v[i] = centerV + radius * corners.v[i];
            }
            return DiscEdges;
        }

        // The rectangle from (u0, v0) to (u1, v1), its corners counterclockwise
        ASizeT rectanglePolygon(
            const Float u0, const Float v0, const Float u1, const Float v1, Float (&u)[MaxVertices],
            Float (&v)[MaxVertices]
        ) noexcept
        {
            u[0] = u0;
            v[0] = v0;
            u[1] = u1;
            v[1] = v0;
            u[2] = u1;
            v[2] = v1;
            u[3] = u0;
            v[3] = v1;
            return 4;
        }

        // Sutherland-Hodgman: the part of the convex polygon where a * u + b * v + c >= 0. A convex polygon crosses the
        // line twice at most; the guard only keeps rounding from writing past the end.
        ASizeT clip(
            Float (&u)[MaxVertices], Float (&v)[MaxVertices], const ASizeT count, const Float a, const Float b,
            const Float c
        ) noexcept
        {
            if (count == Zero<ASizeT>())
            {
                return count;
            }
            Float sides[MaxVertices];
            auto inside = Zero<ASizeT>();
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                sides[i] = a * u[i] + b * v[i] + c;
                inside += sides[i] >= Zero<Float>() ? One<ASizeT>() : Zero<ASizeT>();
            }
            if (inside == count || inside == Zero<ASizeT>())
            {
                return inside;
            }

            Float clippedU[MaxVertices];
            Float clippedV[MaxVertices];
            auto clipped = Zero<ASizeT>();
            auto previous = count - One<ASizeT>();
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                if ((sides[i] >= Zero<Float>()) != (sides[previous] >= Zero<Float>()) && clipped < MaxVertices)
                {
                    const auto t = sides[previous] / (sides[previous] - sides[i]);
                    clippedU[clipped] = u[previous] + (u[i] - u[previous]) * t;
                    clippedV[clipped] = v[previous] + (v[i] - v[previous]) * t;
                    ++clipped;
                }
                if (sides[i] >= Zero<Float>() && clipped < MaxVertices)
                {
                    clippedU[clipped] = u[i];
                    clippedV[clipped] = v[i];
                    ++clipped;
                }
                previous = i;
            }
            for (auto i = Zero<ASizeT>(); i < clipped; ++i)
            {
                u[i] = clippedU[i];
                v[i] = clippedV[i];
            }
            return clipped;
        }

        // The intersection of two discs (centers and radii) as a polygon: the smaller disc where it lies inside the
        // other, else the lens of the arc of each disc inside the other, both on the circles of the polygons' corners
        // (which have the discs' areas), with as many corners per angle as the discs' polygons
        ASizeT lens(
            const Float u1, const Float v1, const Float r1, const Float u2, const Float v2, const Float r2,
            Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            const auto radius1 = r1 * corners.cornerRadius;
            const auto radius2 = r2 * corners.cornerRadius;
            const auto du = u2 - u1;
            const auto dv = v2 - v1;
            const auto distance = vectorization::sqrt(sqr(du) + sqr(dv));
            if (!(distance < radius1 + radius2))
            {
                return Zero<ASizeT>();
            }
            if (distance <= vectorization::abs(radius1 - radius2))
            {
                return r1 <= r2 ? discPolygon(u1, v1, r1, u, v) : discPolygon(u2, v2, r2, u, v);
            }

            // the arc of disc 1 within the half angle alpha1 around the direction to disc 2, counterclockwise, then the
            // arc of disc 2 within alpha2 around the opposite direction: the first arc ends where the second begins
            const auto towards = std::atan2(dv, du);
            const auto alpha1 = std::acos(clamp(
                (sqr(distance) + sqr(radius1) - sqr(radius2)) / (Two<Float>() * distance * radius1), NegativeOne<Float>(),
                One<Float>()
            ));
            const auto alpha2 = std::acos(clamp(
                (sqr(distance) + sqr(radius2) - sqr(radius1)) / (Two<Float>() * distance * radius2), NegativeOne<Float>(),
                One<Float>()
            ));
            const auto perAngle = static_cast<Float>(DiscEdges) / Pi<Float>();
            const auto segments1 = std::max(One<ASizeT>(), static_cast<ASizeT>(std::ceil(alpha1 * perAngle)));
            const auto segments2 = std::max(One<ASizeT>(), static_cast<ASizeT>(std::ceil(alpha2 * perAngle)));
            const auto count = segments1 + segments2;
            assert(count <= MaxVertices);

            // the corners' angles, centers and radii; their sines and cosines 8 at a time in lanes
            alignas(YMM_ALIGNMENT) Float angles[MaxVertices];
            alignas(YMM_ALIGNMENT) Float centersU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float centersV[MaxVertices];
            alignas(YMM_ALIGNMENT) Float radii[MaxVertices];
            for (auto i = Zero<ASizeT>(); i < segments1; ++i)
            {
                angles[i] = towards - alpha1 + Two<Float>() * alpha1 * static_cast<Float>(i) / static_cast<Float>(segments1);
                centersU[i] = u1;
                centersV[i] = v1;
                radii[i] = radius1;
            }
            for (auto i = Zero<ASizeT>(); i < segments2; ++i)
            {
                const auto corner = segments1 + i;
                angles[corner] = towards + Pi<Float>() - alpha2
                    + Two<Float>() * alpha2 * static_cast<Float>(i) / static_cast<Float>(segments2);
                centersU[corner] = u2;
                centersV[corner] = v2;
                radii[corner] = radius2;
            }
            for (auto i = count; i < MaxVertices; ++i)
            {
                angles[i] = Zero<Float>();
                centersU[i] = Zero<Float>();
                centersV[i] = Zero<Float>();
                radii[i] = Zero<Float>();
            }
            alignas(YMM_ALIGNMENT) Float lanesU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float lanesV[MaxVertices];
            for (auto first = Zero<ASizeT>(); first < count; first += Float8::SIZE)
            {
                Float8 sines, cosines;
                sincos(Float8(angles + first), sines, cosines);
                const auto laneRadii = Float8(radii + first);
                store(multiplyAdd(laneRadii, cosines, Float8(centersU + first)), lanesU + first);
                store(multiplyAdd(laneRadii, sines, Float8(centersV + first)), lanesV + first);
            }
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                u[i] = lanesU[i];
                v[i] = lanesV[i];
            }
            return count;
        }

        // The intersection of a disc (center and radius) and the rectangle from (u0, v0) to (u1, v1) as a polygon
        ASizeT discInRectangle(
            const Float centerU, const Float centerV, const Float radius, const Float u0, const Float v0, const Float u1,
            const Float v1, Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            const auto reach = radius * corners.cornerRadius;
            if (!(u0 < u1 && v0 < v1) || centerU + reach <= u0 || centerU - reach >= u1 || centerV + reach <= v0
                || centerV - reach >= v1)
            {
                return Zero<ASizeT>();
            }
            if (centerU - reach >= u0 && centerU + reach <= u1 && centerV - reach >= v0 && centerV + reach <= v1)
            {
                return discPolygon(centerU, centerV, radius, u, v);
            }
            // the rectangle within the circle inscribed in the disc's polygon: its farthest corner
            const auto farU = std::max(vectorization::abs(u0 - centerU), vectorization::abs(u1 - centerU));
            const auto farV = std::max(vectorization::abs(v0 - centerV), vectorization::abs(v1 - centerV));
            if (sqr(farU) + sqr(farV) <= sqr(radius * corners.inscribedRadius))
            {
                return rectanglePolygon(u0, v0, u1, v1, u, v);
            }
            auto count = discPolygon(centerU, centerV, radius, u, v);
            count = clip(u, v, count, One<Float>(), Zero<Float>(), -u0);
            count = clip(u, v, count, NegativeOne<Float>(), Zero<Float>(), u1);
            count = clip(u, v, count, Zero<Float>(), One<Float>(), -v0);
            return clip(u, v, count, Zero<Float>(), NegativeOne<Float>(), v1);
        }
    }

    SpotLightPatch::SpotLightPatch(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept
        : u(), v(), vertexCount(), origin(), tangentU(), tangentV(), normal(), height(), area(), projectedSolidAngle(),
          centroid(), triangleStarts(), triangleAreas(), triangleCount()
    {
        assert(light.isSpot());
        const auto& spot = *light.spot;
        tangentU = spot.tangentU;
        tangentV = spot.tangentV;
        normal = spot.axis;
        const auto fromShutter = zeroW(point - light.position);
        origin = spot.emitterOffset() - fromShutter;
        height = dot3(fromShutter, spot.axis);
        if (!(height > Zero<Float>()) || spot.pointEmitter() || !(spot.shutterArea() > Zero<Float>()))
        {
            return;
        }

        // the shutter seen from the point, projected onto the emitter's plane: scaled and shifted
        const auto scale = (height + spot.length) / height;
        const auto shift = -spot.length / height;
        const auto shutterU = shift * dot3(fromShutter, tangentU);
        const auto shutterV = shift * dot3(fromShutter, tangentV);
        const auto shutterDisc = spot.shutterShape == SpotShape::Disc;
        const auto shutterHalfU = scale * x(spot.shutterHalfSize);
        const auto shutterHalfV = scale * (shutterDisc ? x(spot.shutterHalfSize) : y(spot.shutterHalfSize));
        const auto emitterDisc = spot.emitterShape == SpotShape::Disc;
        const auto emitterHalfU = x(spot.emitterHalfSize);
        const auto emitterHalfV = emitterDisc ? emitterHalfU : y(spot.emitterHalfSize);

        if (emitterDisc && shutterDisc)
        {
            vertexCount = lens(Zero<Float>(), Zero<Float>(), emitterHalfU, shutterU, shutterV, shutterHalfU, u, v);
        }
        else if (emitterDisc)
        {
            vertexCount = discInRectangle(
                Zero<Float>(), Zero<Float>(), emitterHalfU, shutterU - shutterHalfU, shutterV - shutterHalfV,
                shutterU + shutterHalfU, shutterV + shutterHalfV, u, v
            );
        }
        else if (shutterDisc)
        {
            vertexCount = discInRectangle(
                shutterU, shutterV, shutterHalfU, -emitterHalfU, -emitterHalfV, emitterHalfU, emitterHalfV, u, v
            );
        }
        else
        {
            const auto u0 = std::max(-emitterHalfU, shutterU - shutterHalfU);
            const auto u1 = std::min(emitterHalfU, shutterU + shutterHalfU);
            const auto v0 = std::max(-emitterHalfV, shutterV - shutterHalfV);
            const auto v1 = std::min(emitterHalfV, shutterV + shutterHalfV);
            vertexCount = u0 < u1 && v0 < v1 ? rectanglePolygon(u0, v0, u1, v1, u, v) : Zero<ASizeT>();
        }

        // above the point's horizon: the heights over it along the polygon's plane
        vertexCount = clip(
            u, v, vertexCount, dot3(tangentU, pointNormal), dot3(tangentV, pointNormal), dot3(origin, pointNormal)
        );
        if (vertexCount < 3)
        {
            vertexCount = Zero<ASizeT>();
            return;
        }

        // the triangles (0, i + 1, i + 2), the area and the centroid
        auto centroidU = Zero<Float>();
        auto centroidV = Zero<Float>();
        triangleCount = vertexCount - Two<ASizeT>();
        for (auto i = Zero<ASizeT>(); i < triangleCount; ++i)
        {
            const auto firstU = u[i + 1] - u[0];
            const auto firstV = v[i + 1] - v[0];
            const auto secondU = u[i + 2] - u[0];
            const auto secondV = v[i + 2] - v[0];
            const auto triangleArea = Half<Float>() * vectorization::abs(firstU * secondV - firstV * secondU);
            triangleStarts[i] = area;
            triangleAreas[i] = triangleArea;
            area += triangleArea;
            centroidU += triangleArea * (u[0] + u[i + 1] + u[i + 2]);
            centroidV += triangleArea * (v[0] + v[i + 1] + v[i + 2]);
        }
        if (!(area > Zero<Float>()))
        {
            vertexCount = Zero<ASizeT>();
            triangleCount = Zero<ASizeT>();
            area = Zero<Float>();
            return;
        }
        const auto perThirdArea = One<Float>() / (Float{3.0f} * area);
        const auto centerU = centroidU * perThirdArea;
        const auto centerV = centroidV * perThirdArea;
        centroid = at(centerU, centerV);

        // the edges' corners around the centroid, from the corner before to each corner, and how far they reach from
        // it; the lanes beyond them hold zeros
        alignas(YMM_ALIGNMENT) Float startsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float startsV[MaxVertices];
        alignas(YMM_ALIGNMENT) Float endsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float endsV[MaxVertices];
        auto reachSquared = Zero<Float>();
        auto previous = vertexCount - One<ASizeT>();
        for (auto i = Zero<ASizeT>(); i < MaxVertices; ++i)
        {
            if (i >= vertexCount)
            {
                startsU[i] = Zero<Float>();
                startsV[i] = Zero<Float>();
                endsU[i] = Zero<Float>();
                endsV[i] = Zero<Float>();
                continue;
            }
            startsU[i] = u[previous] - centerU;
            startsV[i] = v[previous] - centerV;
            endsU[i] = u[i] - centerU;
            endsV[i] = v[i] - centerV;
            reachSquared = std::max(reachSquared, sqr(endsU[i]) + sqr(endsV[i]));
            previous = i;
        }

        // A part small for its distance (FarFieldReach) lights as its area at its centroid would: Lambert's formula
        // sums terms that cancel to first order around the polygon, which rounding would dominate
        const auto centerDistanceSquared = dot3(centroid, centroid);
        if (reachSquared < sqr(FarFieldReach) * centerDistanceSquared)
        {
            const auto centerDistance = vectorization::sqrt(centerDistanceSquared);
            const auto cosine = max(dot3(centroid, pointNormal) / centerDistance, Zero<Float>());
            const auto emitterCosine = max(-dot3(centroid, normal) / centerDistance, Zero<Float>());
            projectedSolidAngle = area * cosine * emitterCosine / centerDistanceSquared;
            return;
        }

        // The projected solid angle of the convex polygon above the horizon (Lambert's contour integral): half the sum
        // over the edges of the angle they span times the cosine between the normal and the normal of the plane through
        // the edge and the point (as BoxLightFaces), 8 edges at a time. The products of an edge's ends c + a and c + b
        // (c the centroid relative to the point, a and b along the tangents U and V around it) come from the edge in
        // the plane, so that they don't cancel for a part far away for its size, as the products of its corners
        // relative to the point would: (c + a) x (c + b) = c x (b - a) + a x b = (b - a)_u c x U + (b - a)_v c x V +
        // (a_u b_v - a_v b_u) U x V, and (c + a) . (c + b) = c . c + (a + b)_u c . U + (a + b)_v c . V + a_u b_u + a_v b_v.
        const auto normal3 = convert<Float3>(pointNormal);
        const auto centerCrossU = Float3x8(convert<Float3>(cross3(centroid, tangentU)));
        const auto centerCrossV = Float3x8(convert<Float3>(cross3(centroid, tangentV)));
        const auto planeNormal = Float3x8(convert<Float3>(cross3(tangentU, tangentV)));
        const auto centerDotU = Float8(dot3(centroid, tangentU));
        const auto centerDotV = Float8(dot3(centroid, tangentV));
        const auto centerDotCenter = Float8(centerDistanceSquared);
        auto edgeSum = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < vertexCount; first += Float3x8::SIZE_SOA)
        {
            const auto aU = Float8(startsU + first);
            const auto aV = Float8(startsV + first);
            const auto bU = Float8(endsU + first);
            const auto bV = Float8(endsV + first);
            const auto edgeNormals = multiplyAdd(
                centerCrossU, bU - aU, multiplyAdd(centerCrossV, bV - aV, planeNormal * (aU * bV - aV * bU))
            );
            const auto cosines = centerDotCenter + (aU + bU) * centerDotU + (aV + bV) * centerDotV + aU * bU + aV * bV;
            const auto sines = length(edgeNormals);
            const auto angles = vectorization::atan2(cosines, sines);
            edgeSum += select(sines > Zero<Float8>(), angles * dot(edgeNormals, normal3) / sines, Zero<Float8>());
        }
        projectedSolidAngle = Half<Float>() * vectorization::abs(horizontalSum(edgeSum));
    }

    Float4 SpotLightPatch::at(const Float pointU, const Float pointV) const noexcept
    {
        return origin + tangentU * pointU + tangentV * pointV;
    }

    Float3x8 SpotLightPatch::samplePoints(const Float8& xiX, const Float8& xiY) const noexcept
    {
        assert(triangleCount > Zero<ASizeT>());
        // each lane's triangle: the number of triangles that begin at or before its share of the area, past the first
        const auto shares = xiX * Float8(area);
        auto passed = Zero<Float8>();
        for (auto triangle = One<ASizeT>(); triangle < triangleCount; ++triangle)
        {
            passed += select(shares >= Float8(triangleStarts[triangle]), One<Float8>(), Zero<Float8>());
        }
        alignas(YMM_ALIGNMENT) Float lanesPassed[Float8::SIZE];
        store(passed, lanesPassed);

        alignas(YMM_ALIGNMENT) Float starts[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float areas[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float firstsU[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float firstsV[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float secondsU[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float secondsV[Float8::SIZE];
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            const auto triangle = static_cast<ASizeT>(lanesPassed[lane]);
            starts[lane] = triangleStarts[triangle];
            areas[lane] = triangleAreas[triangle];
            firstsU[lane] = u[triangle + 1];
            firstsV[lane] = v[triangle + 1];
            secondsU[lane] = u[triangle + 2];
            secondsV[lane] = v[triangle + 2];
        }

        // equal areas of the triangles by the square root of the share of their own area
        const auto s = vectorization::sqrt(
            clamp((shares - Float8(starts)) / max(Float8(areas), Float8(Tiny)), Zero<Float8>(), One<Float8>())
        );
        const auto alongSecond = s * xiY;
        const auto alongFirst = s - alongSecond;
        const auto originU = Float8(u[0]);
        const auto originV = Float8(v[0]);
        const auto pointsU = multiplyAdd(
            Float8(secondsU) - originU, alongSecond, multiplyAdd(Float8(firstsU) - originU, alongFirst, originU)
        );
        const auto pointsV = multiplyAdd(
            Float8(secondsV) - originV, alongSecond, multiplyAdd(Float8(firstsV) - originV, alongFirst, originV)
        );
        return multiplyAdd(
            Float3x8(convert<Float3>(tangentV)), pointsV,
            multiplyAdd(Float3x8(convert<Float3>(tangentU)), pointsU, Float3x8(convert<Float3>(origin)))
        );
    }

    Float8 SpotLightPatch::shutterDistances(const Float3x8& directions) const noexcept
    {
        return Float8(height) / max(-dot(directions, convert<Float3>(normal)), Float8(Tiny));
    }

    bool SpotLightPatch::contains(const Float pointU, const Float pointV) const noexcept
    {
        // the edges from each corner to the next, the lanes beyond them zeros
        alignas(YMM_ALIGNMENT) Float startsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float startsV[MaxVertices];
        alignas(YMM_ALIGNMENT) Float edgesU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float edgesV[MaxVertices];
        const auto laneCount = (vertexCount + Float8::SIZE - One<ASizeT>()) / Float8::SIZE * Float8::SIZE;
        for (auto i = Zero<ASizeT>(); i < laneCount; ++i)
        {
            const auto corner = i < vertexCount;
            const auto next = corner ? (i + One<ASizeT>()) % vertexCount : i;
            startsU[i] = corner ? u[i] : Zero<Float>();
            startsV[i] = corner ? v[i] : Zero<Float>();
            edgesU[i] = corner ? u[next] - u[i] : Zero<Float>();
            edgesV[i] = corner ? v[next] - v[i] : Zero<Float>();
        }

        // inside: on the same side of every edge (whichever way the polygon runs), 8 edges at a time
        auto highest = Zero<Float8>();
        auto lowest = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < laneCount; first += Float8::SIZE)
        {
            const auto sides = Float8(edgesU + first) * (Float8(pointV) - Float8(startsV + first))
                - Float8(edgesV + first) * (Float8(pointU) - Float8(startsU + first));
            highest = max(highest, sides);
            lowest = min(lowest, sides);
        }
        return vertexCount >= 3 && !(max(highest) > Zero<Float>() && min(lowest) < Zero<Float>());
    }

    Float4 SpotLightPatch::representativePoint(const Float4& reflectedDirection) const noexcept
    {
        assert(vertexCount >= 3);
        // the emitter's plane lies below the point along the normal, at origin's height
        const auto planeHeight = dot3(origin, normal);
        const auto directionHeight = dot3(reflectedDirection, normal);

        // where the ray meets the plane; a ray that runs away from it gets the plane's point far along it
        Float4 onPlane;
        if (directionHeight < -1e-6f)
        {
            onPlane = reflectedDirection * (planeHeight / directionHeight);
        }
        else
        {
            const auto distant = 1e3f * (length3(origin) + vectorization::sqrt(area));
            onPlane = normal * planeHeight + (reflectedDirection - normal * directionHeight) * distant;
        }
        const auto offset = onPlane - origin;
        const auto pointU = dot3(offset, tangentU);
        const auto pointV = dot3(offset, tangentV);

        if (contains(pointU, pointV))
        {
            return at(pointU, pointV);
        }

        // else the nearest point of its edges
        auto nearestU = u[0];
        auto nearestV = v[0];
        auto nearestDistanceSquared = sqr(u[0] - pointU) + sqr(v[0] - pointV);
        for (auto i = Zero<ASizeT>(); i < vertexCount; ++i)
        {
            const auto next = (i + One<ASizeT>()) % vertexCount;
            const auto edgeU = u[next] - u[i];
            const auto edgeV = v[next] - v[i];
            const auto edgeLengthSquared = sqr(edgeU) + sqr(edgeV);
            const auto t = edgeLengthSquared > Zero<Float>()
                               ? clamp(((pointU - u[i]) * edgeU + (pointV - v[i]) * edgeV) / edgeLengthSquared,
                                       Zero<Float>(), One<Float>())
                               : Zero<Float>();
            const auto candidateU = u[i] + edgeU * t;
            const auto candidateV = v[i] + edgeV * t;
            const auto distanceSquared = sqr(candidateU - pointU) + sqr(candidateV - pointV);
            if (distanceSquared < nearestDistanceSquared)
            {
                nearestU = candidateU;
                nearestV = candidateV;
                nearestDistanceSquared = distanceSquared;
            }
        }
        return at(nearestU, nearestV);
    }
}
