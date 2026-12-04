#include "raytracing/shading/SpotLightPatch.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/ShapeLightGeometry.h"
#include "raytracing/shading/SpotLightGeometry.h"
#include "raytracing/shading/tangent_frame.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT MaxVertices = SpotLightPatch::MaxVertices;
        constexpr ASizeT DiscEdges = SpotLightPatch::DiscEdges;
        constexpr ASizeT Lanes = Float8::SIZE;
        static_assert(MaxVertices % Lanes == 0 && DiscEdges % Lanes == 0);

        // the smallest cosine and area divided by: a direction along the shutter's plane, a triangle without area
        constexpr auto Tiny = static_cast<Float>(1e-12);

        // A part of the emitter whose corners reach less than this share of its distance from its centroid lights by the
        // far field (its area at its centroid): an error below 1e-4, where Lambert's formula would lose more to rounding
        constexpr auto FarFieldReach = static_cast<Float>(1e-2);

        // The steps that find a form's outline (2 to 4 from most points), and the change per length they end at
        constexpr ASizeT MaxOutlineSteps = 12;
        constexpr auto OutlineTolerance = static_cast<Float>(1e-5);

        // The least depth of a form's point per its center's: it lies in front of the point, but its scaled outline may
        // not
        constexpr auto NearestDepth = static_cast<Float>(1e-4);

        // The lanes needed for the count of values: whole blocks of 8
        [[nodiscard]] ASizeT laneCount(const ASizeT count) noexcept
        {
            return (count + Lanes - One<ASizeT>()) / Lanes * Lanes;
        }

        // The index of each lane in a block, 0 to 7
        Float8 laneIndices() noexcept
        {
            alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
            return Float8(Indices);
        }

        // The values from the offset on, around the count of them (value (i + offset) mod count in lane i), zeros in
        // the lanes past them: a corner's neighbours, side by side with it
        void aroundLanes(
            const Float (&values)[MaxVertices], const ASizeT count, const ASizeT offset, Float (&lanes)[MaxVertices]
        ) noexcept
        {
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                lanes[i] = values[(i + offset) % count];
            }
            for (auto i = count; i < laneCount(count); ++i)
            {
                lanes[i] = Zero<Float>();
            }
        }

        // The unit disc as a polygon of DiscEdges corners with the disc's area, the first corner on the u axis. The
        // table is computed once in double precision.
        struct DiscCorners
        {
            alignas(YMM_ALIGNMENT) Float u[DiscEdges];
            alignas(YMM_ALIGNMENT) Float v[DiscEdges];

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

        [[nodiscard]] const DiscCorners& discCorners() noexcept
        {
            static const DiscCorners corners;
            return corners;
        }

        // The disc of the radius around the center as a polygon of the disc's area, 8 corners at a time
        [[nodiscard]] ASizeT discPolygon(
            const Float centerU, const Float centerV, const Float radius, Float (&u)[MaxVertices],
            Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            const auto radii = Float8(radius);
            for (auto first = Zero<ASizeT>(); first < DiscEdges; first += Lanes)
            {
                store(multiplyAdd(radii, Float8(corners.u + first), Float8(centerU)), u + first);
                store(multiplyAdd(radii, Float8(corners.v + first), Float8(centerV)), v + first);
            }
            return DiscEdges;
        }

        // The rectangle from (u0, v0) to (u1, v1), its corners counterclockwise
        [[nodiscard]] ASizeT rectanglePolygon(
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

        // Sutherland-Hodgman: the part of the convex polygon where a * u + b * v + c >= 0. The corners' heights over
        // the line and the edges' crossings of it come 8 at a time in lanes; the corners then pass in order. A convex
        // polygon crosses the line twice at most; the guard only keeps rounding from writing past the end.
        [[nodiscard]] ASizeT clip(
            Float (&u)[MaxVertices], Float (&v)[MaxVertices], const ASizeT count, const Float a, const Float b,
            const Float c
        ) noexcept
        {
            if (count == Zero<ASizeT>())
            {
                return count;
            }
            const auto lanes = laneCount(count);
            alignas(YMM_ALIGNMENT) Float sides[MaxVertices];
            auto insideLanes = Zero<Float8>();
            for (auto first = Zero<ASizeT>(); first < lanes; first += Lanes)
            {
                const auto heights = multiplyAdd(
                    Float8(a), Float8(u + first), multiplyAdd(Float8(b), Float8(v + first), Float8(c))
                );
                store(heights, sides + first);
                const auto corners = laneIndices() < Float8(static_cast<Float>(count - first));
                insideLanes += select(corners & (heights >= Zero<Float8>()), One<Float8>(), Zero<Float8>());
            }
            const auto inside = static_cast<ASizeT>(horizontalSum(insideLanes));
            if (inside == count || inside == Zero<ASizeT>())
            {
                return inside;
            }

            // each edge from the corner before: where it crosses the line
            alignas(YMM_ALIGNMENT) Float previousSides[MaxVertices];
            alignas(YMM_ALIGNMENT) Float previousU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float previousV[MaxVertices];
            aroundLanes(sides, count, count - One<ASizeT>(), previousSides);
            aroundLanes(u, count, count - One<ASizeT>(), previousU);
            aroundLanes(v, count, count - One<ASizeT>(), previousV);
            alignas(YMM_ALIGNMENT) Float crossingsU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float crossingsV[MaxVertices];
            for (auto first = Zero<ASizeT>(); first < lanes; first += Lanes)
            {
                const auto before = Float8(previousSides + first);
                const auto heights = Float8(sides + first);
                const auto difference = before - heights;
                const auto t = before / select(difference != Zero<Float8>(), difference, One<Float8>());
                const auto fromU = Float8(previousU + first);
                const auto fromV = Float8(previousV + first);
                store(multiplyAdd(Float8(u + first) - fromU, t, fromU), crossingsU + first);
                store(multiplyAdd(Float8(v + first) - fromV, t, fromV), crossingsV + first);
            }

            alignas(YMM_ALIGNMENT) Float clippedU[MaxVertices] = {};
            alignas(YMM_ALIGNMENT) Float clippedV[MaxVertices] = {};
            auto clipped = Zero<ASizeT>();
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                const auto isInside = sides[i] >= Zero<Float>();
                if (isInside != (previousSides[i] >= Zero<Float>()) && clipped < MaxVertices)
                {
                    clippedU[clipped] = crossingsU[i];
                    clippedV[clipped] = crossingsV[i];
                    ++clipped;
                }
                if (isInside && clipped < MaxVertices)
                {
                    clippedU[clipped] = u[i];
                    clippedV[clipped] = v[i];
                    ++clipped;
                }
            }
            for (auto first = Zero<ASizeT>(); first < laneCount(clipped); first += Lanes)
            {
                store(Float8(clippedU + first), u + first);
                store(Float8(clippedV + first), v + first);
            }
            return clipped;
        }

        // The intersection of two discs (centers and radii) as a polygon: the smaller disc where it lies inside the
        // other, else the lens of the arc of each disc inside the other, both on the circles of the polygons' corners
        // (which have the discs' areas), with as many corners per angle as the discs' polygons
        [[nodiscard]] ASizeT lens(
            const Float u1, const Float v1, const Float r1, const Float u2, const Float v2, const Float r2,
            Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            // the corners' circles' radii (x, y) and their squares, the way from disc 1 to disc 2 (z, w)
            const auto radii = Float4(r1, r2, Zero<Float>(), Zero<Float>()) * Float4(corners.cornerRadius);
            const auto way = Float4(Zero<Float>(), Zero<Float>(), u2 - u1, v2 - v1);
            const auto distances = length3v(swizzle<2, 3, 0, 1>(way));
            const auto distance = x(distances);
            if (!(distance < x(radii) + y(radii)))
            {
                return Zero<ASizeT>();
            }
            if (distance <= vectorization::abs(x(radii) - y(radii)))
            {
                return r1 <= r2 ? discPolygon(u1, v1, r1, u, v) : discPolygon(u2, v2, r2, u, v);
            }

            // The direction to disc 2 and the half angles alpha1, alpha2 of the arcs around it (the law of cosines), at
            // once as the angles of the points (du, dv), (cos alpha1, sin alpha1) and (cos alpha2, sin alpha2): the arc
            // of disc 1 within alpha1 around the direction to disc 2, counterclockwise, then the arc of disc 2 within
            // alpha2 around the opposite direction, which begins where the first ends
            const auto squares = radii * radii;
            const auto cosines = clamp(
                (distances * distances + squares - yxwz(squares)) / (Two<Float4>() * distances * radii),
                NegativeOne<Float4>(), One<Float4>()
            );
            const auto sines = sqrt(max(One<Float4>() - cosines * cosines, Zero<Float4>()));
            // the lanes (towards, alpha1, alpha2, -)
            const auto pointsX = blend<true, false, false, false>(swizzle<3, 0, 1, 3>(cosines), zzzz(way));
            const auto pointsY = blend<true, false, false, false>(swizzle<3, 0, 1, 3>(sines), wwww(way));
            const auto angles = atan2(pointsX, pointsY);
            const auto perAngle = Float4(static_cast<Float>(DiscEdges) / Pi<Float>());
            const auto segments = max(ceil(angles * perAngle), One<Float4>());
            const auto segments1 = static_cast<ASizeT>(y(segments));
            const auto segments2 = static_cast<ASizeT>(z(segments));
            const auto count = segments1 + segments2;
            assert(count <= MaxVertices);

            // each corner's angle, center and radius: arc 1 in the lanes below segments1, arc 2 after them; their
            // sines and cosines 8 at a time
            const auto towards = Float8(x(angles));
            const auto alpha1 = Float8(y(angles));
            const auto alpha2 = Float8(z(angles));
            const auto firstArcEnd = Float8(static_cast<Float>(segments1));
            const auto step1 = Two<Float8>() * alpha1 / firstArcEnd;
            const auto step2 = Two<Float8>() * alpha2 / Float8(static_cast<Float>(segments2));
            const auto start1 = towards - alpha1;
            const auto start2 = towards + Float8(Pi<Float>()) - alpha2;
            for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
            {
                const auto indices = laneIndices() + Float8(static_cast<Float>(first));
                const auto onFirst = indices < firstArcEnd;
                const auto cornerAngles = select(
                    onFirst, multiplyAdd(step1, indices, start1), multiplyAdd(step2, indices - firstArcEnd, start2)
                );
                const auto cornerRadii = select(onFirst, Float8(x(radii)), Float8(y(radii)));
                Float8 cornerSines, cornerCosines;
                sincos(cornerAngles, cornerSines, cornerCosines);
                store(multiplyAdd(cornerRadii, cornerCosines, select(onFirst, Float8(u1), Float8(u2))), u + first);
                store(multiplyAdd(cornerRadii, cornerSines, select(onFirst, Float8(v1), Float8(v2))), v + first);
            }
            return count;
        }

        // The intersection of a disc (center and radius) and the rectangle from (u0, v0) to (u1, v1) as a polygon
        [[nodiscard]] ASizeT discInRectangle(
            const Float centerU, const Float centerV, const Float radius, const Float u0, const Float v0, const Float u1,
            const Float v1, Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            const auto& corners = discCorners();
            // the disc's and the rectangle's sides along u and v (in both halves of the lanes)
            const auto reach = Float4(radius * corners.cornerRadius);
            const auto center = Float4(centerU, centerV, centerU, centerV);
            const auto rectangle = Float4(u0, v0, u1, v1);
            const auto rectangleLow = xyxy(rectangle);
            const auto rectangleHigh = zwzw(rectangle);
            const auto discLow = center - reach;
            const auto discHigh = center + reach;
            // an empty rectangle, or one apart from the disc
            if (!allTrue(rectangleLow < rectangleHigh) || anyTrue(discHigh <= rectangleLow)
                || anyTrue(discLow >= rectangleHigh))
            {
                return Zero<ASizeT>();
            }
            if (allTrue(discLow >= rectangleLow) && allTrue(discHigh <= rectangleHigh))
            {
                return discPolygon(centerU, centerV, radius, u, v);
            }
            // the rectangle within the circle inscribed in the disc's polygon: its farthest corner
            const auto farthest = max(abs(rectangleLow - center), abs(rectangleHigh - center))
                * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            if (dot3(farthest, farthest) <= sqr(radius * corners.inscribedRadius))
            {
                return rectanglePolygon(u0, v0, u1, v1, u, v);
            }
            auto count = discPolygon(centerU, centerV, radius, u, v);
            count = clip(u, v, count, One<Float>(), Zero<Float>(), -u0);
            count = clip(u, v, count, NegativeOne<Float>(), Zero<Float>(), u1);
            count = clip(u, v, count, Zero<Float>(), One<Float>(), -v0);
            return clip(u, v, count, Zero<Float>(), NegativeOne<Float>(), v1);
        }

        // The outline of a shape and half size (a disc's radius in x) as a polygon around the origin
        [[nodiscard]] ASizeT outlinePolygon(
            const SpotShape shape, const Float4& halfSize, Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            return shape == SpotShape::Disc
                       ? discPolygon(Zero<Float>(), Zero<Float>(), x(halfSize), u, v)
                       : rectanglePolygon(-x(halfSize), -y(halfSize), x(halfSize), y(halfSize), u, v);
        }

        // The part of a shutter parallel to the emitter (in the spot's frame) through which the point (inShutter: along
        // the tangents, its height h over the shutter in z) sees the emitter, also through a lens, around the anchor
        // (in the shutter's frame, x and y). A ray from the point through the shutter's point s meets the emitter's
        // plane at e = s * scale + shift, scale = (h + length) / h - length * lensPower, shift = -length / h times the
        // point's offset from the axis. The intersection is built in the emitter's plane around the center of the
        // smaller of the emitter and the shutter's image there (its center shift, scaled by |scale|), where it stays
        // precise also for a part tiny for its offset (a small emitter far off the axis, the shutter near the focus),
        // and divided by the scale into the shutter's plane. In focus (scale 0) the point sees one point of the
        // emitter through the whole shutter.
        [[nodiscard]] ASizeT parallelPolygon(
            const SpotLightGeometry& spot, const Float4& inShutter, Float (&u)[MaxVertices], Float (&v)[MaxVertices],
            Float4& anchor
        ) noexcept
        {
            anchor = Zero<Float4>();
            const auto heights = zzzz(inShutter);
            const auto lengths = Float4(spot.length);
            const auto scales = (heights + lengths) / heights - lengths * Float4(spot.lensPower);
            const auto shifts = -lengths / heights * inShutter;
            const auto shutterDisc = spot.shutterShape == SpotShape::Disc;
            const auto emitterDisc = spot.emitterShape == SpotShape::Disc;
            if (!(vectorization::abs(x(scales)) > Tiny))
            {
                return spot.withinEmitter(shifts) ? outlinePolygon(spot.shutterShape, spot.shutterHalfSize, u, v)
                                                  : Zero<ASizeT>();
            }

            // both half sizes along u and v (a disc's radius in both), the emitter's center relative to the shutter's
            // image: around the smaller one's center
            const auto shutterHalf =
                abs(scales) * select(shutterDisc, xxxx(spot.shutterHalfSize), spot.shutterHalfSize);
            const auto emitterHalf = select(emitterDisc, xxxx(spot.emitterHalfSize), spot.emitterHalfSize);
            const auto sides = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto aroundEmitter = max(emitterHalf * sides) < max(shutterHalf * sides);
            const auto reference = select(aroundEmitter, -shifts, Zero<Float4>());
            const auto emitterCenter = -shifts - reference;
            const auto shutterCenter = -reference;
            auto count = Zero<ASizeT>();
            if (emitterDisc && shutterDisc)
            {
                count = lens(
                    x(emitterCenter), y(emitterCenter), x(emitterHalf), x(shutterCenter), y(shutterCenter),
                    x(shutterHalf), u, v
                );
            }
            else if (emitterDisc)
            {
                const auto low = shutterCenter - shutterHalf;
                const auto high = shutterCenter + shutterHalf;
                count = discInRectangle(
                    x(emitterCenter), y(emitterCenter), x(emitterHalf), x(low), y(low), x(high), y(high), u, v
                );
            }
            else if (shutterDisc)
            {
                const auto low = emitterCenter - emitterHalf;
                const auto high = emitterCenter + emitterHalf;
                count = discInRectangle(
                    x(shutterCenter), y(shutterCenter), x(shutterHalf), x(low), y(low), x(high), y(high), u, v
                );
            }
            else
            {
                const auto low = max(emitterCenter - emitterHalf, shutterCenter - shutterHalf);
                const auto high = min(emitterCenter + emitterHalf, shutterCenter + shutterHalf);
                // overlapping along u and v (the lanes z and w hold nothing)
                const auto overlaps =
                    (low < high) | (Float4(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>()) > Zero<Float4>());
                if (allTrue(overlaps))
                {
                    count = rectanglePolygon(x(low), y(low), x(high), y(high), u, v);
                }
            }

            // into the shutter's plane, 8 corners at a time, and the reference with them
            const auto reciprocalScale = One<Float>() / x(scales);
            anchor = reference * Float4(reciprocalScale);
            const auto reciprocalScales = Float8(reciprocalScale);
            for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
            {
                store(Float8(u + first) * reciprocalScales, u + first);
                store(Float8(v + first) * reciprocalScales, v + first);
            }
            return count;
        }

        // The largest image of the emitter on a tilted shutter, per the shutter's size, that tiltedPolygon projects: a
        // larger one (a lens about in focus) clips the shutter instead
        constexpr auto MaxImageScale = static_cast<Float>(100);

        // Clips the polygon (around the anchor) by the shutter's edges: a rectangle's four, the disc's polygon's
        // (counterclockwise: inside on the left of each edge) unless the polygon lies inside the circle inscribed in it
        [[nodiscard]] ASizeT clipByShutter(
            const SpotLightGeometry& spot, Float (&u)[MaxVertices], Float (&v)[MaxVertices], ASizeT count,
            const Float4& anchor
        ) noexcept
        {
            const auto anchorU = x(anchor);
            const auto anchorV = y(anchor);
            if (spot.shutterShape == SpotShape::Rectangle)
            {
                const auto halfU = x(spot.shutterHalfSize);
                const auto halfV = y(spot.shutterHalfSize);
                count = clip(u, v, count, One<Float>(), Zero<Float>(), halfU + anchorU);
                count = clip(u, v, count, NegativeOne<Float>(), Zero<Float>(), halfU - anchorU);
                count = clip(u, v, count, Zero<Float>(), One<Float>(), halfV + anchorV);
                return clip(u, v, count, Zero<Float>(), NegativeOne<Float>(), halfV - anchorV);
            }
            const auto& corners = discCorners();
            const auto radius = x(spot.shutterHalfSize);
            auto reachSquared = Zero<Float8>();
            for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
            {
                const auto cornersU = Float8(u + first) + Float8(anchorU);
                const auto cornersV = Float8(v + first) + Float8(anchorV);
                const auto inCount = laneIndices() < Float8(static_cast<Float>(count - first));
                reachSquared = max(
                    reachSquared, select(inCount, multiplyAdd(cornersU, cornersU, cornersV * cornersV), Zero<Float8>())
                );
            }
            if (max(reachSquared) <= sqr(radius * corners.inscribedRadius))
            {
                return count;
            }
            for (auto edge = Zero<ASizeT>(); edge < DiscEdges && count > Zero<ASizeT>(); ++edge)
            {
                const auto next = (edge + One<ASizeT>()) % DiscEdges;
                const auto fromU = radius * corners.u[edge] - anchorU;
                const auto fromV = radius * corners.v[edge] - anchorV;
                const auto alongEdgeU = radius * corners.u[next] - radius * corners.u[edge];
                const auto alongEdgeV = radius * corners.v[next] - radius * corners.v[edge];
                count = clip(u, v, count, -alongEdgeV, alongEdgeU, alongEdgeV * fromU - alongEdgeU * fromV);
            }
            return count;
        }

        // The shutter's polygon clipped by the emitter's outline as a tilted lens about in focus shows it: the ray from
        // the point p (at the height h) through the shutter's point s, bent by the lens, meets the emitter's plane at
        // its coordinates N_u / D and N_v / D, all three linear in s (a central projection from the point's image).
        // With kappa = the lens's power - 1 / h, c the emitter's center, a its normal and A, B its sides (in the
        // shutter's frame) and y = kappa c + (p / h, 1): D = a . y + kappa a . (s - c), N_u = (a . y) A . (s - c) - (A
        // . y) a . (s - c), N_v alike. Rays with D > 0 go towards the emitter's plane, so each of its edges is one line
        // across the shutter.
        [[nodiscard]] ASizeT shutterSeeingEmitter(
            const SpotLightGeometry& spot, const Float4& inShutter, Float (&u)[MaxVertices], Float (&v)[MaxVertices]
        ) noexcept
        {
            auto count = outlinePolygon(spot.shutterShape, spot.shutterHalfSize, u, v);
            const auto frame = spot.shutterFrame();
            const auto center = frame * spot.emitterOffset();
            const auto alongU = frame * spot.tangentU;
            const auto alongV = frame * spot.tangentV;
            const auto axis = frame * spot.axis;
            const auto reciprocalHeights = One<Float4>() / zzzz(inShutter);
            const auto kappa = Float4(spot.lensPower) - reciprocalHeights;
            const auto view = multiplyAdd(
                kappa, center, blend<false, false, true, false>(inShutter * reciprocalHeights, One<Float4>())
            );
            // the three lines' coefficients of s (x, y) and their constants (z)
            const auto axisView = dot3v(axis, view);
            const auto linear = [&center](const Float4& side)
            {
                return blend<false, false, true, false>(side, -dot3v(side, center));
            };
            const auto acrossAxis = linear(axis);
            const auto numeratorU = axisView * linear(alongU) - dot3v(alongU, view) * acrossAxis;
            const auto numeratorV = axisView * linear(alongV) - dot3v(alongV, view) * acrossAxis;
            const auto denominator = multiplyAdd(kappa, acrossAxis, OneZ<Float4>() * axisView);
            const auto clipBy = [&](const Float4& line)
            {
                count = clip(u, v, count, x(line), y(line), z(line));
            };
            clipBy(denominator);
            if (spot.emitterShape == SpotShape::Rectangle)
            {
                const auto reachU = denominator * xxxx(spot.emitterHalfSize);
                const auto reachV = denominator * yyyy(spot.emitterHalfSize);
                clipBy(reachU + numeratorU);
                clipBy(reachU - numeratorU);
                clipBy(reachV + numeratorV);
                clipBy(reachV - numeratorV);
                return count;
            }
            const auto& corners = discCorners();
            const auto radius = x(spot.emitterHalfSize);
            for (auto edge = Zero<ASizeT>(); edge < DiscEdges && count > Zero<ASizeT>(); ++edge)
            {
                const auto next = (edge + One<ASizeT>()) % DiscEdges;
                const auto alongEdgeU = corners.u[next] - corners.u[edge];
                const auto alongEdgeV = corners.v[next] - corners.v[edge];
                const auto offset = radius * (alongEdgeV * corners.u[edge] - alongEdgeU * corners.v[edge]);
                clipBy(multiplyAdd(
                    numeratorV, Float4(alongEdgeU),
                    multiplyAdd(numeratorU, Float4(-alongEdgeV), denominator * Float4(offset))
                ));
            }
            return count;
        }

        // The part of a tilted shutter through which the point (inShutter: in the shutter's frame, p along its sides, h
        // over it) sees the emitter, also through a lens, around the anchor (in the shutter's frame, x and y): the
        // emitter's polygon projected from the point (through a lens from its image) onto the shutter's plane, clipped
        // by the shutter's edges. Each corner c = c0 + d (c0 the emitter's center), deep(c) behind the plane, is seen
        // through s = (c + p deep(c) / h) / w, w = 1 - kappa deep(c), kappa = the lens's power - 1 / h (without a lens
        // w = 1 + deep(c) / h). Its offset from the center's, (d + (p / h + kappa s0) deep(d)) / w, stays precise for
        // an emitter tiny for its offset, around which the polygon is built where the emitter's image is smaller than
        // the shutter. 8 corners at a time. A lens about in focus spreads the corners beyond all bounds, or to both
        // sides (w's sign changes): there the shutter is clipped by the emitter's edges.
        [[nodiscard]] ASizeT tiltedPolygon(
            const SpotLightGeometry& spot, const Float4& inShutter, Float (&u)[MaxVertices], Float (&v)[MaxVertices],
            Float4& anchor
        ) noexcept
        {
            auto count = outlinePolygon(spot.emitterShape, spot.emitterHalfSize, u, v);
            // the emitter's center and the corners' offsets from it in the shutter's frame
            const auto frame = spot.shutterFrame();
            const auto center = frame * spot.emitterOffset();
            const auto alongU = frame * spot.tangentU;
            const auto alongV = frame * spot.tangentV;
            const auto sides = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto reciprocalHeights = One<Float4>() / zzzz(inShutter);
            const auto slopes = inShutter * reciprocalHeights * sides;
            const auto kappa = Float4(spot.lensPower) - reciprocalHeights;
            const auto centerW = One<Float4>() + kappa * zzzz(center);
            const auto emitterHalf =
                select(spot.emitterShape == SpotShape::Disc, xxxx(spot.emitterHalfSize), spot.emitterHalfSize);
            const auto shutterHalf =
                select(spot.shutterShape == SpotShape::Disc, xxxx(spot.shutterHalfSize), spot.shutterHalfSize);
            const auto emitterReach = max(emitterHalf * sides);

            // the corners' w: their least magnitude with the center's sign
            const auto signs = select(centerW < Zero<Float4>(), NegativeOne<Float4>(), One<Float4>());
            const auto kappas = Float8(x(kappa));
            const auto centerWs = Float8(x(centerW));
            auto leastW = vectorization::abs(centerWs);
            for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
            {
                const auto offsetHeights =
                    multiplyAdd(Float8(z(alongU)), Float8(u + first), Float8(z(alongV)) * Float8(v + first));
                const auto inCount = laneIndices() < Float8(static_cast<Float>(count - first));
                leastW = min(
                    leastW,
                    select(inCount, multiplyAdd(kappas, offsetHeights, centerWs) * Float8(x(signs)), Infinity<Float8>())
                );
            }
            if (!(min(leastW) * MaxImageScale * max(shutterHalf * sides) > emitterReach))
            {
                anchor = Zero<Float4>();
                return shutterSeeingEmitter(spot, inShutter, u, v);
            }

            // around the emitter's center's image where its image (about its size per w) is the smaller
            const auto centerCrossing = (center - slopes * zzzz(center)) / centerW * sides;
            const auto aroundEmitter =
                emitterReach < vectorization::abs(x(centerW))
                    * min(blend<false, false, true, true>(shutterHalf, Infinity<Float4>()));
            anchor = select(aroundEmitter, centerCrossing, Zero<Float4>());
            const auto base = select(aroundEmitter, Zero<Float4>(), centerCrossing);
            const auto perHeight = multiplyAdd(kappa, centerCrossing, slopes);
            for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
            {
                const auto cornersU = Float8(u + first);
                const auto cornersV = Float8(v + first);
                const auto offsetsU = multiplyAdd(Float8(x(alongU)), cornersU, Float8(x(alongV)) * cornersV);
                const auto offsetsV = multiplyAdd(Float8(y(alongU)), cornersU, Float8(y(alongV)) * cornersV);
                const auto offsetHeights = multiplyAdd(Float8(z(alongU)), cornersU, Float8(z(alongV)) * cornersV);
                const auto shares = One<Float8>() / multiplyAdd(kappas, offsetHeights, centerWs);
                store(multiplyAdd(negativeMultiplyAdd(Float8(x(perHeight)), offsetHeights, offsetsU), shares,
                                  Float8(x(base))),
                      u + first);
                store(multiplyAdd(negativeMultiplyAdd(Float8(y(perHeight)), offsetHeights, offsetsV), shares,
                                  Float8(y(base))),
                      v + first);
            }
            return clipByShutter(spot, u, v, count, anchor);
        }

        // The walls of a rectangle's hull (mirrored, SpotLightGeometry::mirrorImages), and the index for none
        constexpr ASizeT Walls = 4;

        // The images a patch makes room for at once: their storage stays below the size the heap serves from its
        // low-fragmentation buckets (16 KB), which threads don't contend for
        constexpr ASizeT ImagesReserved = 8;

        // How far behind the shutter's plane a mirrored corner must lie to count, per the luminaire's size: the parts in
        // front of it are out of reach of rays that passed it
        constexpr auto BehindShutter = static_cast<Float>(1e-6);

        // A convex polygon of up to 8 corners in the spot's frame (relative to the shutter's center, w 1) seen from the
        // point (inShutter, in front of the plane) on the shutter's plane: its part behind the plane (z below 0), each
        // corner where the line from the point to it crosses the plane, counterclockwise; its corners' count
        [[nodiscard]] ASizeT projectFromPoint(
            const Float4* corners, const ASizeT count, const Float4& inShutter, const Float limit,
            Float (&u)[SpotLightPatch::MaxVertices], Float (&v)[SpotLightPatch::MaxVertices]
        ) noexcept
        {
            // Sutherland-Hodgman against z <= -limit, corner by corner
            Float4 behind[2 * Lanes];
            auto kept = Zero<ASizeT>();
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                const auto& from = corners[(index + count - 1) % count];
                const auto& to = corners[index];
                const auto fromInside = z(from) <= -limit;
                const auto toInside = z(to) <= -limit;
                if (fromInside != toInside)
                {
                    const auto share = (-limit - z(from)) / (z(to) - z(from));
                    behind[kept++] = multiplyAdd(to - from, Float4(share), from);
                }
                if (toInside)
                {
                    behind[kept++] = to;
                }
            }
            if (kept < 3)
            {
                return Zero<ASizeT>();
            }
            // from the point (u, v, h) onto the plane: p + (corner - p) h / (h - z)
            const auto heights = zzzz(inShutter);
            for (auto index = Zero<ASizeT>(); index < kept; ++index)
            {
                const auto& corner = behind[index];
                const auto crossing = multiplyAdd(corner - inShutter, heights / (heights - zzzz(corner)), inShutter);
                u[index] = x(crossing);
                v[index] = y(crossing);
            }
            // counterclockwise: a positive signed area
            auto doubleArea = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < kept; ++index)
            {
                const auto next = (index + 1) % kept;
                doubleArea += u[index] * v[next] - u[next] * v[index];
            }
            if (doubleArea < Zero<Float>())
            {
                std::reverse(u, u + kept);
                std::reverse(v, v + kept);
            }
            for (auto index = kept; index < laneCount(kept); ++index)
            {
                u[index] = Zero<Float>();
                v[index] = Zero<Float>();
            }
            return kept;
        }

        // The convex polygon u, v clipped by the counterclockwise convex polygon by: on the left of each of its edges
        [[nodiscard]] ASizeT clipByPolygon(
            Float (&u)[SpotLightPatch::MaxVertices], Float (&v)[SpotLightPatch::MaxVertices], ASizeT count,
            const Float (&byU)[SpotLightPatch::MaxVertices], const Float (&byV)[SpotLightPatch::MaxVertices],
            const ASizeT byCount
        ) noexcept
        {
            for (auto edge = Zero<ASizeT>(); edge < byCount && count >= 3; ++edge)
            {
                const auto next = (edge + 1) % byCount;
                const auto alongU = byU[next] - byU[edge];
                const auto alongV = byV[next] - byV[edge];
                count = clip(u, v, count, -alongV, alongU, alongV * byU[edge] - alongU * byV[edge]);
            }
            return count < 3 ? Zero<ASizeT>() : count;
        }

        // The reflection across the plane n . x = c (n a unit normal, w 0) as rows acting on points with w 1: x - 2 (n . x
        // - c) n, each row the unit row less 2 n_i (n, -c)
        MFloat4x4 reflection(const Float4& normal, const Float offset) noexcept
        {
            const auto plane = blend<false, false, false, true>(normal, Float4(-offset));
            const auto twice = normal * Two<Float4>();
            return MFloat4x4(
                OneX<Float4>() - xxxx(twice) * plane, OneY<Float4>() - yyyy(twice) * plane,
                OneZ<Float4>() - zzzz(twice) * plane, OneW<Float4>()
            );
        }

        // The convex hull of the points (s, t), counterclockwise (Andrew's monotone chain: sorted along s, the lower then
        // the upper chain), into the polygon; its corners' count
        [[nodiscard]] ASizeT convexHull(
            const Float* s, const Float* t, const ASizeT count, Float (&u)[SpotLightPatch::MaxVertices],
            Float (&v)[SpotLightPatch::MaxVertices]
        ) noexcept
        {
            std::array<ASizeT, 2 * DiscEdges> order{};
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                order[index] = index;
            }
            std::sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count), [&](const ASizeT a, const ASizeT b)
            {
                return s[a] < s[b] || (s[a] == s[b] && t[a] < t[b]);
            });
            std::array<ASizeT, 2 * DiscEdges + 1> hull{};
            auto size = Zero<ASizeT>();
            const auto turnsLeft = [&](const ASizeT a, const ASizeT b, const ASizeT c)
            {
                return (s[b] - s[a]) * (t[c] - t[a]) - (t[b] - t[a]) * (s[c] - s[a]) > Zero<Float>();
            };
            for (auto index = Zero<ASizeT>(); index < count; ++index)
            {
                while (size >= 2 && !turnsLeft(hull[size - 2], hull[size - 1], order[index]))
                {
                    --size;
                }
                hull[size++] = order[index];
            }
            const auto lower = size + 1;
            for (auto index = count - 1; index-- > Zero<ASizeT>();)
            {
                while (size >= lower && !turnsLeft(hull[size - 2], hull[size - 1], order[index]))
                {
                    --size;
                }
                hull[size++] = order[index];
            }
            // the last point repeats the first
            const auto corners = std::min(size - 1, SpotLightPatch::MaxVertices);
            for (auto index = Zero<ASizeT>(); index < corners; ++index)
            {
                u[index] = s[hull[index]];
                v[index] = t[hull[index]];
            }
            for (auto index = corners; index < laneCount(corners); ++index)
            {
                u[index] = Zero<Float>();
                v[index] = Zero<Float>();
            }
            return corners < 3 ? Zero<ASizeT>() : corners;
        }

        // A polygon's edges 8 at a time: each corner and the way to the next one, zeros past its corners
        struct EdgeLanes
        {
            alignas(YMM_ALIGNMENT) Float startsU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float startsV[MaxVertices];
            alignas(YMM_ALIGNMENT) Float edgesU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float edgesV[MaxVertices];
            ASizeT count;

            EdgeLanes(const Float (&u)[MaxVertices], const Float (&v)[MaxVertices], const ASizeT countIn) noexcept
                : count(countIn)
            {
                aroundLanes(u, count, Zero<ASizeT>(), startsU);
                aroundLanes(v, count, Zero<ASizeT>(), startsV);
                aroundLanes(u, count, One<ASizeT>(), edgesU);
                aroundLanes(v, count, One<ASizeT>(), edgesV);
                for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
                {
                    store(Float8(edgesU + first) - Float8(startsU + first), edgesU + first);
                    store(Float8(edgesV + first) - Float8(startsV + first), edgesV + first);
                }
            }
        };
    }

    SpotLightPatch::SpotLightPatch(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept
        : u(), v(), vertexCount(), origin(), anchor(), tangentU(), tangentV(), normal(), height(), area(),
          projectedSolidAngle(), centroid(), bounces(), images(), totalArea(), tube(), tubeCenter(), form(),
          triangleStarts(), triangleAreas(), triangleCount()
    {
        if (light.isForm())
        {
            formOutline(light, point, pointNormal);
            totalArea = area;
            return;
        }
        if (light.isShape())
        {
            shapeOutline(light, point, pointNormal);
            totalArea = area;
            return;
        }
        assert(light.isSpot());
        const auto& spot = *light.spot;
        tangentU = spot.shutterTangentU();
        tangentV = spot.shutterTangentV();
        normal = spot.shutterNormal();
        const auto fromShutter = zeroW(point - light.position);
        origin = -fromShutter;
        // the point along the shutter's sides and normal: its height over the shutter's plane in z
        const auto inShutter = MFloat4x4(tangentU, tangentV, normal, Zero<Float4>()) * fromShutter;
        height = z(inShutter);
        if (!(height > Zero<Float>()) || spot.pointEmitter() || !(spot.shutterArea() > Zero<Float>()))
        {
            return;
        }
        // between the barn doors' flaps or beside them
        if (spot.hasBarnDoors() && !(height > spot.barnDoorDistance) && !spot.betweenBarnDoors(inShutter))
        {
            return;
        }

        vertexCount = spot.tilted() ? tiltedPolygon(spot, inShutter, u, v, anchor)
                                    : parallelPolygon(spot, inShutter, u, v, anchor);
        origin = multiplyAdd(tangentU, xxxx(anchor), multiplyAdd(tangentV, yyyy(anchor), -fromShutter));

        // through the barn doors' opening, seen from the point: scaled by h / (h - distance) about its foot (its
        // center and half sizes around the anchor)
        if (spot.hasBarnDoors() && height > spot.barnDoorDistance)
        {
            const auto scale = height / (height - spot.barnDoorDistance);
            const auto center = inShutter * Float4(One<Float>() - scale) - anchor;
            const auto half = spot.barnDoorHalfSize * Float4(scale);
            vertexCount = clip(u, v, vertexCount, One<Float>(), Zero<Float>(), x(half) - x(center));
            vertexCount = clip(u, v, vertexCount, NegativeOne<Float>(), Zero<Float>(), x(half) + x(center));
            vertexCount = clip(u, v, vertexCount, Zero<Float>(), One<Float>(), y(half) - y(center));
            vertexCount = clip(u, v, vertexCount, Zero<Float>(), NegativeOne<Float>(), y(half) + y(center));
        }

        measure(pointNormal);

        // a mirrored hull with flat walls: its images behind the opening (with the barn doors' opening seen from the
        // point), the mirror starting as the identity
        totalArea = area;
        if (spot.mirrorImages())
        {
            alignas(YMM_ALIGNMENT) Float windowU[MaxVertices];
            alignas(YMM_ALIGNMENT) Float windowV[MaxVertices];
            auto windowCount = rectanglePolygon(
                -x(spot.shutterHalfSize), -y(spot.shutterHalfSize), x(spot.shutterHalfSize), y(spot.shutterHalfSize),
                windowU, windowV
            );
            if (spot.hasBarnDoors() && height > spot.barnDoorDistance)
            {
                const auto scale = height / (height - spot.barnDoorDistance);
                const auto center = inShutter * Float4(One<Float>() - scale);
                const auto half = spot.barnDoorHalfSize * Float4(scale);
                windowCount = clip(windowU, windowV, windowCount, One<Float>(), Zero<Float>(), x(half) - x(center));
                windowCount = clip(windowU, windowV, windowCount, NegativeOne<Float>(), Zero<Float>(), x(half) + x(center));
                windowCount = clip(windowU, windowV, windowCount, Zero<Float>(), One<Float>(), y(half) - y(center));
                windowCount = clip(windowU, windowV, windowCount, Zero<Float>(), NegativeOne<Float>(), y(half) + y(center));
            }
            if (windowCount >= 3)
            {
                images.reserve(ImagesReserved);
                addImages(spot, inShutter, windowU, windowV, windowCount, pointNormal);
            }
            for (const auto& image : images)
            {
                totalArea += image.area;
            }
        }
    }

    SpotLightPatch::SpotLightPatch(
        const SpotLightPatch& parent, const Float (&partU)[MaxVertices], const Float (&partV)[MaxVertices],
        const ASizeT count, const ASizeT partBounces, const Float4& pointNormal
    ) noexcept
        : vertexCount(count), origin(parent.origin), anchor(parent.anchor), tangentU(parent.tangentU),
          tangentV(parent.tangentV), normal(parent.normal), height(parent.height), area(), projectedSolidAngle(),
          centroid(), bounces(partBounces), images(), totalArea(), tube(), tubeCenter(), form(), triangleCount()
    {
        // around the parent's anchor, 8 corners at a time (the corners' and triangles' lanes are written before they
        // are read: no need to clear them)
        const auto anchorU = Float8(x(anchor));
        const auto anchorV = Float8(y(anchor));
        for (auto first = Zero<ASizeT>(); first < laneCount(count); first += Lanes)
        {
            store(Float8(partU + first) - anchorU, u + first);
            store(Float8(partV + first) - anchorV, v + first);
        }
        measure(pointNormal);
        totalArea = area;
    }

    void SpotLightPatch::measure(const Float4& pointNormal) noexcept
    {
        // above the point's horizon: the heights over it along the polygon's plane, from the tangents and the origin
        const auto horizon = MFloat4x4(tangentU, tangentV, origin, Zero<Float4>()) * zeroW(pointNormal);
        vertexCount = clip(u, v, vertexCount, x(horizon), y(horizon), z(horizon));
        if (vertexCount < 3)
        {
            vertexCount = Zero<ASizeT>();
            return;
        }

        // the triangles (0, i + 1, i + 2) 8 at a time: their areas and the area-weighed sums of their corners, for
        // the centroid; then where each begins in the total area (a running sum)
        triangleCount = vertexCount - Two<ASizeT>();
        alignas(YMM_ALIGNMENT) Float secondsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float secondsV[MaxVertices];
        alignas(YMM_ALIGNMENT) Float thirdsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float thirdsV[MaxVertices];
        aroundLanes(u, vertexCount, One<ASizeT>(), secondsU);
        aroundLanes(v, vertexCount, One<ASizeT>(), secondsV);
        aroundLanes(u, vertexCount, Two<ASizeT>(), thirdsU);
        aroundLanes(v, vertexCount, Two<ASizeT>(), thirdsV);
        const auto firstU = Float8(u[0]);
        const auto firstV = Float8(v[0]);
        auto weighedU = Zero<Float8>();
        auto weighedV = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < laneCount(triangleCount); first += Lanes)
        {
            const auto secondU = Float8(secondsU + first);
            const auto secondV = Float8(secondsV + first);
            const auto thirdU = Float8(thirdsU + first);
            const auto thirdV = Float8(thirdsV + first);
            const auto triangles = laneIndices() < Float8(static_cast<Float>(triangleCount - first));
            const auto areas = select(
                triangles,
                Half<Float8>() * abs((secondU - firstU) * (thirdV - firstV) - (secondV - firstV) * (thirdU - firstU)),
                Zero<Float8>()
            );
            store(areas, triangleAreas + first);
            weighedU += areas * (firstU + secondU + thirdU);
            weighedV += areas * (firstV + secondV + thirdV);
        }
        for (auto i = Zero<ASizeT>(); i < triangleCount; ++i)
        {
            triangleStarts[i] = area;
            area += triangleAreas[i];
        }
        if (!(area > Zero<Float>()))
        {
            vertexCount = Zero<ASizeT>();
            triangleCount = Zero<ASizeT>();
            area = Zero<Float>();
            return;
        }
        const auto perThirdArea = One<Float>() / (static_cast<Float>(3) * area);
        const auto centerU = horizontalSum(weighedU) * perThirdArea;
        const auto centerV = horizontalSum(weighedV) * perThirdArea;
        centroid = at(centerU, centerV);

        // the edges' corners around the centroid, from the corner before to each corner, and how far they reach from
        // it; the lanes beyond them hold zeros
        alignas(YMM_ALIGNMENT) Float startsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float startsV[MaxVertices];
        alignas(YMM_ALIGNMENT) Float endsU[MaxVertices];
        alignas(YMM_ALIGNMENT) Float endsV[MaxVertices];
        aroundLanes(u, vertexCount, vertexCount - One<ASizeT>(), startsU);
        aroundLanes(v, vertexCount, vertexCount - One<ASizeT>(), startsV);
        aroundLanes(u, vertexCount, Zero<ASizeT>(), endsU);
        aroundLanes(v, vertexCount, Zero<ASizeT>(), endsV);
        auto reachSquared = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < laneCount(vertexCount); first += Lanes)
        {
            const auto corners = laneIndices() < Float8(static_cast<Float>(vertexCount - first));
            const auto aroundU = select(corners, Float8(endsU + first) - Float8(centerU), Zero<Float8>());
            const auto aroundV = select(corners, Float8(endsV + first) - Float8(centerV), Zero<Float8>());
            store(select(corners, Float8(startsU + first) - Float8(centerU), Zero<Float8>()), startsU + first);
            store(select(corners, Float8(startsV + first) - Float8(centerV), Zero<Float8>()), startsV + first);
            store(aroundU, endsU + first);
            store(aroundV, endsV + first);
            reachSquared = max(reachSquared, multiplyAdd(aroundU, aroundU, aroundV * aroundV));
        }

        // A part small for its distance (FarFieldReach) lights as its area at its centroid would: Lambert's formula
        // sums terms that cancel to first order around the polygon, which rounding would dominate
        const auto centerDistanceSquared = dot3(centroid, centroid);
        if (max(reachSquared) < sqr(FarFieldReach) * centerDistanceSquared)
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
        for (auto first = Zero<ASizeT>(); first < vertexCount; first += Lanes)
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

    void SpotLightPatch::addImages(
        const SpotLightGeometry& spot, const Float4& inShutter, const Float (&windowU)[MaxVertices],
        const Float (&windowV)[MaxVertices], const ASizeT windowCount, const Float4& pointNormal
    )
    {
        // the hull between the rectangles in the spot's frame (relative to the shutter's center, w 1): its walls +u, -u,
        // +v, -v, each from the emitter's edge to the shutter's, and the emitter
        const auto e = spot.emitterHalfSize;
        const auto a = spot.shutterHalfSize;
        const auto depthBack = -spot.length;
        const auto corner = [](const Float cornerU, const Float cornerV, const Float cornerZ)
        {
            return Float4(cornerU, cornerV, cornerZ, One<Float>());
        };
        const std::array<std::array<Float4, 4>, Walls> walls{{
            {corner(x(e), -y(e), depthBack), corner(x(e), y(e), depthBack), corner(x(a), y(a), Zero<Float>()),
             corner(x(a), -y(a), Zero<Float>())},
            {corner(-x(e), y(e), depthBack), corner(-x(e), -y(e), depthBack), corner(-x(a), -y(a), Zero<Float>()),
             corner(-x(a), y(a), Zero<Float>())},
            {corner(x(e), y(e), depthBack), corner(-x(e), y(e), depthBack), corner(-x(a), y(a), Zero<Float>()),
             corner(x(a), y(a), Zero<Float>())},
            {corner(-x(e), -y(e), depthBack), corner(x(e), -y(e), depthBack), corner(x(a), -y(a), Zero<Float>()),
             corner(-x(a), -y(a), Zero<Float>())},
        }};
        const std::array emitter{
            corner(-x(e), -y(e), depthBack), corner(x(e), -y(e), depthBack), corner(x(e), y(e), depthBack),
            corner(-x(e), y(e), depthBack)
        };
        const auto limit =
            BehindShutter * (spot.length + max(a * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())));
        // each wall's reflection (n . x = c, n outward)
        const auto inside = Float4(Zero<Float>(), Zero<Float>(), Half<Float>() * depthBack, One<Float>());
        std::array<MFloat4x4, Walls> reflections;
        for (auto wall = Zero<ASizeT>(); wall < Walls; ++wall)
        {
            const auto& w = walls[wall];
            const auto wallNormal = normalize3(cross3(w[1] - w[0], w[2] - w[0]));
            const auto outward = select(dot3(wallNormal, inside - w[0]) > Zero<Float>(), -wallNormal, wallNormal);
            reflections[wall] = reflection(zeroW(outward), dot3(outward, w[0]));
        }

        // the windows of one bounce count: the part of the opening that sees the hull's last wall, the mirror the walls
        // so far make
        struct Window
        {
            alignas(YMM_ALIGNMENT) Float u[MaxVertices];
            alignas(YMM_ALIGNMENT) Float v[MaxVertices];
            ASizeT count;
            MFloat4x4 mirror;
            ASizeT lastWall;
        };
        std::vector<Window> windows(1);
        windows.reserve(Walls);
        std::copy_n(windowU, MaxVertices, windows[0].u);
        std::copy_n(windowV, MaxVertices, windows[0].v);
        windows[0].count = windowCount;
        windows[0].mirror = Identity<MFloat4x4>();
        windows[0].lastWall = Walls;
        std::vector<Window> next;
        next.reserve(Walls * (Walls - One<ASizeT>()));
        for (auto depth = Zero<ASizeT>(); depth < SpotLightGeometry::MaxImageBounces && !windows.empty(); ++depth)
        {
            next.clear();
            for (const auto& window : windows)
            {
                for (auto wall = Zero<ASizeT>(); wall < Walls; ++wall)
                {
                    if (wall == window.lastWall)
                    {
                        continue;
                    }
                    // the wall where the mirror puts it, seen from the point: the window's part that meets it
                    std::array<Float4, 4> mirrored;
                    for (auto index = Zero<ASizeT>(); index < 4; ++index)
                    {
                        mirrored[index] = window.mirror * walls[wall][index];
                    }
                    alignas(YMM_ALIGNMENT) Float wallU[MaxVertices];
                    alignas(YMM_ALIGNMENT) Float wallV[MaxVertices];
                    const auto wallCount = projectFromPoint(mirrored.data(), 4, inShutter, limit, wallU, wallV);
                    if (wallCount < 3)
                    {
                        continue;
                    }
                    Window through;
                    std::copy_n(window.u, MaxVertices, through.u);
                    std::copy_n(window.v, MaxVertices, through.v);
                    through.count = clipByPolygon(through.u, through.v, window.count, wallU, wallV, wallCount);
                    if (through.count < 3)
                    {
                        continue;
                    }
                    through.mirror = window.mirror * reflections[wall];
                    through.lastWall = wall;

                    // the emitter mirrored across the walls so far, seen through the wall
                    std::array<Float4, 4> image;
                    for (auto index = Zero<ASizeT>(); index < 4; ++index)
                    {
                        image[index] = through.mirror * emitter[index];
                    }
                    alignas(YMM_ALIGNMENT) Float imageU[MaxVertices];
                    alignas(YMM_ALIGNMENT) Float imageV[MaxVertices];
                    const auto imageCount = projectFromPoint(image.data(), 4, inShutter, limit, imageU, imageV);
                    if (imageCount >= 3)
                    {
                        alignas(YMM_ALIGNMENT) Float partU[MaxVertices];
                        alignas(YMM_ALIGNMENT) Float partV[MaxVertices];
                        std::copy_n(through.u, MaxVertices, partU);
                        std::copy_n(through.v, MaxVertices, partV);
                        const auto partCount = clipByPolygon(partU, partV, through.count, imageU, imageV, imageCount);
                        if (partCount >= 3)
                        {
                            SpotLightPatch part(*this, partU, partV, partCount, depth + One<ASizeT>(), pointNormal);
                            if (part.area > Zero<Float>())
                            {
                                images.push_back(std::move(part));
                            }
                        }
                    }
                    // the windows for more bounces, while there are more
                    if (depth + One<ASizeT>() < SpotLightGeometry::MaxImageBounces)
                    {
                        next.push_back(through);
                    }
                }
            }
            std::swap(windows, next);
        }
    }

    Float3x8 SpotLightPatch::samplePoints(const Float8& xiX, const Float8& xiY) const noexcept
    {
        Float8 sampleBounces;
        return samplePoints(xiX, xiY, sampleBounces);
    }

    Float3x8 SpotLightPatch::samplePoints(const Float8& xiX, const Float8& xiY, Float8& sampleBounces) const noexcept
    {
        sampleBounces = Float8(static_cast<Float>(bounces));
        if (images.empty())
        {
            return sampleOwn(xiX, xiY);
        }
        // each lane's part by its share of the total area (the last part that begins at or before it), its share
        // within that part
        constexpr auto BelowOne = static_cast<Float>(0.99999994);
        const auto shares = xiX * Float8(totalArea);
        auto points = area > Zero<Float>()
                          ? sampleOwn(clamp(shares / Float8(area), Zero<Float8>(), Float8(BelowOne)), xiY)
                          : Float3x8{};
        auto start = area;
        for (const auto& image : images)
        {
            const auto inImage = shares >= Float8(start);
            const auto within = clamp((shares - Float8(start)) / Float8(image.area), Zero<Float8>(), Float8(BelowOne));
            const auto imagePoints = image.sampleOwn(within, xiY);
            points = select(inImage, imagePoints, points);
            sampleBounces = select(inImage, Float8(static_cast<Float>(image.bounces)), sampleBounces);
            start += image.area;
        }
        return points;
    }

    int SpotLightPatch::containingBounces(const Float pointU, const Float pointV) const noexcept
    {
        if (containsAround(pointU - x(anchor), pointV - y(anchor)))
        {
            return static_cast<int>(bounces);
        }
        for (const auto& image : images)
        {
            if (image.containsAround(pointU - x(anchor), pointV - y(anchor)))
            {
                return static_cast<int>(image.bounces);
            }
        }
        return -1;
    }

    Float4 SpotLightPatch::at(const Float pointU, const Float pointV) const noexcept
    {
        return origin + tangentU * pointU + tangentV * pointV;
    }

    Float3x8 SpotLightPatch::sampleOwn(const Float8& xiX, const Float8& xiY) const noexcept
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
        const auto toPlane = Float8(height) / max(-dot(directions, convert<Float3>(normal)), Float8(Tiny));
        // a tube: where the rays enter it, beside it (on the plane through its axis) where they graze its outline
        if (tube)
        {
            return min(tube->tubeEntries(-tubeCenter, directions), toPlane);
        }
        // a form, parts of which may lie beyond the plane through its center
        if (form)
        {
            const auto entries = form->distances(-origin, directions);
            return select(entries < Infinity<Float8>(), entries, toPlane);
        }
        return toPlane;
    }

    Float SpotLightPatch::shutterDistance(const Float4& direction) const noexcept
    {
        Float3 lanes[Float3x8::SIZE_SOA];
        for (auto& lane : lanes)
        {
            lane = convert<Float3>(direction);
        }
        alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
        store(shutterDistances(Float3x8(lanes)), distances);
        return distances[0];
    }

    void SpotLightPatch::shapeOutline(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept
    {
        const auto& shape = *light.shape;
        const auto fromCenter = zeroW(point - light.position);
        const auto along = dot3v(fromCenter, shape.axis);
        // a disc, or the cap of a tube that a point beyond it sees (within the tube's radius from its axis): its polygon
        // in its plane, the side facing the point
        const auto acrossLength = length3(fromCenter - shape.axis * along);
        const auto disc = shape.kind == ShapeLightKind::Disc;
        const auto beyondCap = !disc && acrossLength <= shape.radius * static_cast<Float>(1.0001);
        if (disc || beyondCap)
        {
            const auto front = x(along) > Zero<Float>();
            const auto capOffset = select(disc, Zero<Float4>(), Float4(shape.halfLength));
            height = vectorization::abs(x(along)) - x(capOffset);
            if (!(height > Zero<Float>()) || (disc && !front && !shape.twoSided))
            {
                return;
            }
            const auto facing = select(front, One<Float4>(), NegativeOne<Float4>());
            normal = shape.axis * facing;
            tangentU = shape.tangentU;
            tangentV = shape.tangentV * facing;
            origin = multiplyAdd(normal, capOffset, -fromCenter);
            vertexCount = discPolygon(Zero<Float>(), Zero<Float>(), shape.radius, u, v);
            measure(pointNormal);
            return;
        }

        // The tube from its side: the plane through its axis facing the point (its normal e from the axis towards the
        // point, the point the distance from the axis in front of it), the caps' polygons seen from the point on it,
        // 8 corners at a time, and their convex hull there (along the axis and across it)
        const auto toward = (fromCenter - shape.axis * along) / Float4(acrossLength);
        tangentU = shape.axis;
        tangentV = cross3(toward, shape.axis);
        normal = toward;
        origin = -fromCenter;
        height = acrossLength;
        tube = &shape;
        tubeCenter = origin;
        const auto& corners = discCorners();
        alignas(YMM_ALIGNMENT) Float alongs[2 * DiscEdges];
        alignas(YMM_ALIGNMENT) Float acrosses[2 * DiscEdges];
        const auto e = convert<Float3>(toward);
        const auto axis3 = convert<Float3>(shape.axis);
        const auto side3 = convert<Float3>(tangentV);
        const auto radii = Float8(shape.radius);
        const auto heights = Float8(-acrossLength);
        for (auto cap = Zero<ASizeT>(); cap < 2; ++cap)
        {
            const auto capOffset = select(cap == Zero<ASizeT>(), Float4(-shape.halfLength), Float4(shape.halfLength));
            const auto capCenter = Float3x8(convert<Float3>(multiplyAdd(shape.axis, capOffset, origin)));
            for (auto first = Zero<ASizeT>(); first < DiscEdges; first += Lanes)
            {
                const auto corner = multiplyAdd(
                    Float3x8(convert<Float3>(shape.tangentU)), radii * Float8(corners.u + first),
                    multiplyAdd(Float3x8(convert<Float3>(shape.tangentV)), radii * Float8(corners.v + first), capCenter)
                );
                // where the line from the point to the corner meets the plane, relative to the tube's center
                const auto onPlane = corner * (heights / dot(corner, e)) - Float3x8(convert<Float3>(origin));
                store(dot(onPlane, axis3), alongs + cap * DiscEdges + first);
                store(dot(onPlane, side3), acrosses + cap * DiscEdges + first);
            }
        }
        vertexCount = convexHull(alongs, acrosses, 2 * DiscEdges, u, v);
        measure(pointNormal);
    }

    void SpotLightPatch::formOutline(const LightInfo& light, const Float4& point, const Float4& pointNormal) noexcept
    {
        const auto& geometry = *light.form;
        const auto& convex = *geometry.convex();
        const auto fromCenter = zeroW(point - light.position);
        const auto inForm = zeroW(geometry.inverseModel * fromCenter);
        // The plane through the form's center whose normal is that of a plane between the point and the form: all of
        // the form lies in front of the point along it. A disc's plane is its own, seen from its front.
        const auto toNearest = convex.oneSided ? Float4(Zero<Float>(), -y(inForm), Zero<Float>(), y(inForm))
                                               : convex.toNearestCenter(inForm);
        if (!(w(toNearest) > Zero<Float>()))
        {
            return;
        }
        const auto towards = normalize3(zeroW(geometry.transposedInverseModel * zeroW(toNearest)));
        const auto frame = tangentFrame(towards);
        tangentU = row<0>(frame);
        tangentV = row<1>(frame);
        normal = -towards;
        origin = -fromCenter;
        height = dot3(origin, towards);
        form = convex.oneSided ? nullptr : &geometry;
        if (!(height > Zero<Float>()))
        {
            return;
        }

        // Directions along the plane even around the ellipse that the form's extents span there, so that a thin form
        // gets corners all around its outline: the factor L of the ellipse's matrix L L^T takes a circle's directions
        // there by its inverse transposed.
        const auto extents = convex.halfExtents();
        const auto& axes = geometry.transposedModel;
        const auto scaledAxes = MFloat4x4(
            row<0>(axes) * xxxx(extents), row<1>(axes) * yyyy(extents), row<2>(axes) * zzzz(extents), Zero<Float4>()
        );
        const auto alongU = scaledAxes * tangentU;
        const auto alongV = scaledAxes * tangentV;
        const auto l11 = vectorization::sqrt(max(dot3(alongU, alongU), Tiny));
        const auto l21 = dot3(alongU, alongV) / l11;
        const auto l22 = vectorization::sqrt(max(dot3(alongV, alongV) - sqr(l21), static_cast<Float>(1e-8) * sqr(l11)));

        const auto towards3 = convert<Float3>(towards);
        const auto tangentU3 = Float3x8(convert<Float3>(tangentU));
        const auto tangentV3 = Float3x8(convert<Float3>(tangentV));
        const auto perHeight = One<Float>() / height;
        const auto centerU = Float8(dot3(origin, tangentU) * perHeight);
        const auto centerV = Float8(dot3(origin, tangentV) * perHeight);
        const auto& corners = discCorners();
        for (auto first = Zero<ASizeT>(); first < ConvexEmitter::OutlineCorners; first += Lanes)
        {
            const auto circleU = Float8(corners.u + first);
            const auto circleV = Float8(corners.v + first);
            const auto rawV = circleV / Float8(l22);
            const auto rawU = (circleU - Float8(l21) * rawV) / Float8(l11);
            const auto perLength = One<Float8>() / sqrt(multiplyAdd(rawU, rawU, rawV * rawV));
            const auto directionU = rawU * perLength;
            const auto directionV = rawV * perLength;
            const auto directions = multiplyAdd(tangentU3, directionU, tangentV3 * directionV);
            const auto centers = multiplyAdd(centerU, directionU, centerV * directionV);

            // The form's point whose image on the plane lies farthest along the direction: the image of y (from the
            // center, its depth d = y . towards) lies (y . m - c d / h) / (1 + d / h) along m, c the center's place
            // along it and h its depth. That is the farthest point along m - (c + t) / h towards with t its own image's
            // place (Dinkelbach's iteration for a ratio, from t = 0 on).
            auto reached = Zero<Float8>();
            for (auto step = Zero<ASizeT>(); step < MaxOutlineSteps; ++step)
            {
                const auto searched =
                    multiplyAdd(Float3x8(towards3), -(centers + reached * Float8(perHeight)), directions);
                const auto points = convex.supportPoints(searched * geometry.model) * geometry.transposedModel;
                const auto depths = dot(points, towards3) * Float8(perHeight);
                const auto scales = One<Float8>() / max(One<Float8>() + depths, Float8(NearestDepth));
                const auto next = (dot(points, directions) - centers * depths * Float8(height)) * scales;
                store((dot(points, tangentU3) - centerU * depths * Float8(height)) * scales, u + first);
                store((dot(points, tangentV3) - centerV * depths * Float8(height)) * scales, v + first);
                const auto settled = abs(next - reached) <= Float8(OutlineTolerance) * abs(next);
                reached = next;
                if (allTrue(settled))
                {
                    break;
                }
            }
        }
        vertexCount = ConvexEmitter::OutlineCorners;
        measure(pointNormal);
    }

    bool SpotLightPatch::containsAround(const Float pointU, const Float pointV) const noexcept
    {
        // inside: on the same side of every edge (whichever way the polygon runs), 8 edges at a time
        const EdgeLanes edges(u, v, vertexCount);
        auto highest = Zero<Float8>();
        auto lowest = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < laneCount(vertexCount); first += Lanes)
        {
            const auto sides = Float8(edges.edgesU + first) * (Float8(pointV) - Float8(edges.startsV + first))
                - Float8(edges.edgesV + first) * (Float8(pointU) - Float8(edges.startsU + first));
            highest = max(highest, sides);
            lowest = min(lowest, sides);
        }
        return vertexCount >= 3 && !(max(highest) > Zero<Float>() && min(lowest) < Zero<Float>());
    }

    bool SpotLightPatch::contains(const Float pointU, const Float pointV) const noexcept
    {
        return containsAround(pointU - x(anchor), pointV - y(anchor));
    }

    Float4 SpotLightPatch::representativePoint(const Float4& reflectedDirection) const noexcept
    {
        assert(vertexCount >= 3);
        // where the ray meets the emitter's plane (below the point along the normal, at origin's height); a ray that
        // runs away from it gets the plane's point far along it
        const auto planeHeights = dot3v(origin, normal);
        const auto directionHeights = dot3v(reflectedDirection, normal);
        const auto distant = Float4(static_cast<Float>(1e3) * (length3(origin) + vectorization::sqrt(area)));
        const auto onPlane = select(
            x(directionHeights) < static_cast<Float>(-1e-6), reflectedDirection * (planeHeights / directionHeights),
            multiplyAdd(normal, planeHeights, (reflectedDirection - normal * directionHeights) * distant)
        );
        const auto inPlane = MFloat4x4(tangentU, tangentV, Zero<Float4>(), Zero<Float4>()) * zeroW(onPlane - origin);
        if (containsAround(x(inPlane), y(inPlane)))
        {
            return at(x(inPlane), y(inPlane));
        }

        // else the nearest point of its edges, 8 at a time
        const EdgeLanes edges(u, v, vertexCount);
        const auto pointU = Float8(x(inPlane));
        const auto pointV = Float8(y(inPlane));
        auto nearestDistances = Infinity<Float8>();
        auto nearestU = Zero<Float8>();
        auto nearestV = Zero<Float8>();
        for (auto first = Zero<ASizeT>(); first < laneCount(vertexCount); first += Lanes)
        {
            const auto startU = Float8(edges.startsU + first);
            const auto startV = Float8(edges.startsV + first);
            const auto edgeU = Float8(edges.edgesU + first);
            const auto edgeV = Float8(edges.edgesV + first);
            const auto toU = pointU - startU;
            const auto toV = pointV - startV;
            const auto lengthsSquared = multiplyAdd(edgeU, edgeU, edgeV * edgeV);
            const auto t = clamp(
                multiplyAdd(toU, edgeU, toV * edgeV) / max(lengthsSquared, Float8(Tiny)), Zero<Float8>(), One<Float8>()
            );
            const auto candidateU = multiplyAdd(edgeU, t, startU);
            const auto candidateV = multiplyAdd(edgeV, t, startV);
            const auto offsetU = candidateU - pointU;
            const auto offsetV = candidateV - pointV;
            const auto corners = laneIndices() < Float8(static_cast<Float>(vertexCount - first));
            const auto distancesSquared =
                select(corners, multiplyAdd(offsetU, offsetU, offsetV * offsetV), Infinity<Float8>());
            const auto nearer = distancesSquared < nearestDistances;
            nearestDistances = select(nearer, distancesSquared, nearestDistances);
            nearestU = select(nearer, candidateU, nearestU);
            nearestV = select(nearer, candidateV, nearestV);
        }
        const auto lane = argmin(nearestDistances);
        alignas(YMM_ALIGNMENT) Float lanesU[Lanes];
        alignas(YMM_ALIGNMENT) Float lanesV[Lanes];
        store(nearestU, lanesU);
        store(nearestV, lanesV);
        return at(lanesU[lane], lanesV[lane]);
    }
}
