#include "raytracing/shading/TubeEmitter.h"
#include "../../stdafx.h"

#include "raytracing/geometry/forms/CappedTorus.h"
#include "raytracing/geometry/forms/Link.h"
#include "raytracing/geometry/forms/Torus.h"
#include "raytracing/shading/tangent_frame.h"

#include <cmath>

namespace raytracer
{
    namespace
    {
        // the smallest length divided by
        constexpr Float Tiny = 1e-12f;

        // The least distance of a tube's surface that its points spread by, per the tube's radius
        constexpr Float LeastSurfaceDistance = 1e-3f;

        // what lies across the y axis
        Float4 across(const Float4& v) noexcept
        {
            return blend<false, true, false, true>(v, Zero<Float4>());
        }

        // The vector in the plane y = 0 turned by a right angle about the y axis
        Float4 turned(const Float4& v) noexcept
        {
            return swizzle<2, 1, 0, 3>(v) * Float4(NegativeOne<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        }

        // Places along a part by the squared distance N + growth * v (v the versine of the angle from where it is
        // nearest, or the squared length from there). The sample variable whose steps they take in proportion to it is
        // an angle: the tangent of its half is sqrt(N / (N + 2 growth)) times smaller than that of half the angle
        // around the circle, its own the length per sqrt(N) along a line.
        struct Spread
        {
            Float8 nearest;
            Float8 ratio;
            Float8 scale;
            Float8 first;
            Float8 span;
        };

        Spread spreadBy(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float8& nearest
        ) noexcept
        {
            if (part.kind == TubeEmitter::PartKind::Line)
            {
                const auto distances = sqrt(nearest);
                const auto first = atan2(distances, Float8(x(seen.endSines)));
                return {nearest, One<Float8>(), distances, first, atan2(distances, Float8(y(seen.endSines))) - first};
            }
            const auto farthest = nearest + Float8(Two<Float>() * seen.growth);
            const auto ratio = sqrt(nearest / farthest);
            const auto scale = sqrt(nearest * farthest);
            if (seen.closed)
            {
                return {nearest, ratio, scale, Float8(-Pi<Float>()), Float8(Two<Float>() * Pi<Float>())};
            }
            const auto angleAt = [&ratio](const Float cosine, const Float sine)
            {
                return Two<Float8>() * atan2(ratio * Float8(cosine), Float8(sine));
            };
            const auto first = angleAt(x(seen.endCosines), x(seen.endSines));
            return {nearest, ratio, scale, first, angleAt(y(seen.endCosines), y(seen.endSines)) - first};
        }

        // The spread by the center line's distance, the same in all lanes
        Spread centerSpread(const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen) noexcept
        {
            const auto line = part.kind == TubeEmitter::PartKind::Line;
            const auto farthest = seen.nearest + Two<Float>() * seen.growth;
            return {
                Float8(seen.nearest), Float8(line ? One<Float>() : std::sqrt(seen.nearest / farthest)),
                Float8(std::sqrt(line ? seen.nearest : seen.nearest * farthest)), Float8(seen.first), Float8(seen.span)
            };
        }

        // The density of its places per angle or length, from the versines or squared lengths there
        Float8 densityOf(const Spread& spread, const TubeEmitter::SeenPart& seen, const Float8& offsets) noexcept
        {
            return spread.scale
                / (max(spread.span, Float8(Tiny)) * multiplyAdd(offsets, Float8(seen.growth), spread.nearest));
        }

        // The distance to where the point sees the tube's surface under an angle from its center line, in a section in
        // which the center line is so far away (squared)
        Float8 surfaceDistances(
            const Float8& centersSquared, const Float8& sines, const Float8& cosines, const Float tubeRadius
        ) noexcept
        {
            const auto centers = sqrt(centersSquared);
            const auto offsets = centers * sines;
            const auto roots = sqrt(max(Float8(sqr(tubeRadius)) - offsets * offsets, Zero<Float8>()));
            return (centersSquared - Float8(sqr(tubeRadius))) / multiplyAdd(centers, cosines, roots);
        }

        // Half the angle a point sees the tube under in its sections, from its squared distance to the tube's center
        // there; zero for a point in the tube's circle, which sees nothing of it in that section
        Float8 halfWidths(const Float8& centersSquared, const Float tubeRadius) noexcept
        {
            const auto tangentsSquared = centersSquared - Float8(sqr(tubeRadius));
            return select(
                tangentsSquared > Zero<Float8>(),
                atan2(sqrt(max(tangentsSquared, Zero<Float8>())), Float8(tubeRadius)), Zero<Float8>()
            );
        }

        // The spread by the distance of the surface, at a share of half the angle the tube is seen under to either
        // side, where the center line is nearest
        Spread surfaceSpread(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float tubeRadius,
            const Float8& shares
        ) noexcept
        {
            Float8 sines, cosines;
            sincos(shares * Float8(seen.halfWidth), sines, cosines);
            const auto distances = surfaceDistances(Float8(seen.nearest), sines, cosines, tubeRadius);
            const auto nearest = seen.halfWidth > Zero<Float>()
                ? max(distances, Float8(LeastSurfaceDistance * tubeRadius))
                : Float8(std::sqrt(seen.nearest));
            return spreadBy(part, seen, nearest * nearest);
        }

        // The cross sections of a part at 8 places along it: the directions away from the part's center and along the
        // tube there, the seeing point's place relative to the tube's center along them, the length per unit of the
        // sample variable, and the part's curvature
        struct Sections
        {
            Float3x8 outwards;
            Float3x8 tangents;
            Float8 pointOutwards;
            Float8 pointAlong;
            Float8 lengths;
            Float8 curvature;
        };

        // A circle's sections, by the angles between them and the point's direction
        Sections arcSections(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float8& cosines,
            const Float8& sines, const Float8& versines, const Float8& densities
        ) noexcept
        {
            const auto ahead = Float3x8(convert<Float3>(seen.outwards));
            const auto beside = Float3x8(convert<Float3>(turned(seen.outwards)));
            return {
                multiplyAdd(ahead, cosines, beside * sines), multiplyAdd(beside, cosines, ahead * -sines),
                Float8(seen.across - part.radius) - Float8(seen.across) * versines, -Float8(seen.across) * sines,
                Float8(part.radius) / densities, Float8(One<Float>() / part.radius)
            };
        }

        // A line's sections, by how far along it they lie from the point's foot
        Sections lineSections(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float8& offsets,
            const Float8& densities
        ) noexcept
        {
            return {
                Float3x8(convert<Float3>(part.direction)), Float3x8(convert<Float3>(turned(part.direction))),
                Float8(seen.across), -offsets, One<Float8>() / densities, Zero<Float8>()
            };
        }

        // The solid angle per unit of the sample variables at points of the tube, from their distances to the seeing
        // point in their sections and at all, how far out they lie in these, and the angles the point sees the tube
        // under there (widths). In a section the points are even in that angle: a step of it covers the tube's circle
        // by the distance there per the surface's cosine in the section, and the solid angle takes that cosine away
        // again.
        Float8 tubeSolidAngles(
            const Sections& sections, const Float8& sectionSquared, const Float8& distancesSquared,
            const Float8& outwards, const Float8& widths, const Float share
        ) noexcept
        {
            return multiplyAdd(sections.curvature, outwards, One<Float8>()) * sections.lengths * widths * sectionSquared
                / (distancesSquared * sqrt(distancesSquared) * Float8(share));
        }

        // The points of the sections at shares of half the angle the tube is seen under there
        TubeEmitter::Samples sampleSections(
            const TubeEmitter::SeenPart& seen, const Sections& sections, const Float tubeRadius, const Float8& shares
        ) noexcept
        {
            const auto heights = Float8(seen.height);
            const auto centersSquared =
                max(multiplyAdd(sections.pointOutwards, sections.pointOutwards, heights * heights), Float8(Tiny));
            const auto perCenter = One<Float8>() / sqrt(centersSquared);
            const auto halfWidth = halfWidths(centersSquared, tubeRadius);
            Float8 sines, cosines;
            sincos(shares * halfWidth, sines, cosines);
            const auto distances = surfaceDistances(centersSquared, sines, cosines, tubeRadius);
            const auto towardsOutwards = -sections.pointOutwards * perCenter;
            const auto towardsUp = -heights * perCenter;
            const auto outwards = (cosines * towardsOutwards - sines * towardsUp) * distances;
            const auto up = (cosines * towardsUp + sines * towardsOutwards) * distances;

            const auto toPoints =
                multiplyAdd(sections.outwards, outwards, sections.tangents * -sections.pointAlong)
                + Float3x8(Zero<Float8>(), up, Zero<Float8>());
            const auto sectionSquared = distances * distances;
            const auto distancesSquared =
                multiplyAdd(sections.pointAlong, sections.pointAlong, sectionSquared);
            const auto solidAngles = tubeSolidAngles(
                sections, sectionSquared, distancesSquared, sections.pointOutwards + outwards,
                Two<Float8>() * halfWidth, seen.share
            );
            return {toPoints, select(halfWidth > Zero<Float8>(), solidAngles, Zero<Float8>())};
        }

        // The density of a part's places per angle or length, from the versines or squared lengths there: the center
        // line's alone, or half the surface's
        Float8 placeDensities(
            const TubeEmitter::SeenPart& seen, const Spread& byCenter, const Spread& bySurface, const Float8& offsets
        ) noexcept
        {
            const auto center = densityOf(byCenter, seen, offsets);
            return seen.isNear ? Half<Float8>() * (center + densityOf(bySurface, seen, offsets)) : center;
        }

        // A circle's or a line's points: by the center line's distance, of a near one the second half of the sample
        // variable along it by the surface's, each with the density of both
        TubeEmitter::Samples sampleTube(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float tubeRadius,
            const Float8& along, const Float8& xiY
        ) noexcept
        {
            const auto shares = Two<Float8>() * xiY - One<Float8>();
            const auto byCenter = centerSpread(part, seen);
            const auto bySurface = seen.isNear ? surfaceSpread(part, seen, tubeRadius, shares) : byCenter;
            const auto scaled = seen.isNear ? Two<Float8>() * along : along;
            const auto atCenter = scaled < One<Float8>();
            const auto within = select(atCenter, scaled, scaled - One<Float8>());
            const auto chosen = [&atCenter](const Float8& center, const Float8& surface)
            {
                return select(atCenter, center, surface);
            };
            const auto angles = multiplyAdd(
                within, chosen(byCenter.span, bySurface.span), chosen(byCenter.first, bySurface.first)
            );
            Float8 sines, cosines;
            if (part.kind == TubeEmitter::PartKind::Line)
            {
                sincos(angles, sines, cosines);
                const auto offsets =
                    chosen(byCenter.scale, bySurface.scale) * sines / max(cosines, Float8(Tiny));
                const auto densities = placeDensities(seen, byCenter, bySurface, offsets * offsets);
                return sampleSections(seen, lineSections(part, seen, offsets, densities), tubeRadius, shares);
            }
            sincos(Half<Float8>() * angles, sines, cosines);
            const auto scaledSines = chosen(byCenter.ratio, bySurface.ratio) * sines;
            const auto perSum = One<Float8>() / multiplyAdd(cosines, cosines, scaledSines * scaledSines);
            const auto versines = Two<Float8>() * scaledSines * scaledSines * perSum;
            return sampleSections(
                seen,
                arcSections(
                    part, seen, One<Float8>() - versines, Two<Float8>() * scaledSines * cosines * perSum, versines,
                    placeDensities(seen, byCenter, bySurface, versines)
                ),
                tubeRadius, shares
            );
        }

        // An end: directions spread evenly over the cone of the whole ball, those that meet its other half light
        // nothing
        TubeEmitter::Samples sampleEnd(
            const TubeEmitter::Part& part, const TubeEmitter::SeenPart& seen, const Float tubeRadius, const Float8& xiX,
            const Float8& xiY, const Float edgeWidth
        ) noexcept
        {
            const auto sineSquared = min(sqr(tubeRadius / seen.across), One<Float>());
            const auto versine = sineSquared / (One<Float>() + std::sqrt(One<Float>() - sineSquared));
            const auto versines = xiX * Float8(versine);
            const auto cosines = One<Float8>() - versines;
            const auto sinesSquared = versines * (Two<Float8>() - versines);
            const auto sines = sqrt(sinesSquared);
            Float8 turnSines, turnCosines;
            sincos(xiY * Float8(Two<Float>() * Pi<Float>()), turnSines, turnCosines);
            // around the direction to the center
            const auto towards = Float3x8(convert<Float3>(seen.outwards));
            const auto frame = tangentFrame(seen.outwards);
            const auto directions = multiplyAdd(
                towards, cosines,
                multiplyAdd(
                    Float3x8(convert<Float3>(row<0>(frame))), sines * turnCosines,
                    Float3x8(convert<Float3>(row<1>(frame))) * (sines * turnSines)
                )
            );
            const auto distance = seen.across;
            const auto root = sqrt(max(Float8(sqr(tubeRadius)) - Float8(sqr(distance)) * sinesSquared, Zero<Float8>()));
            const auto distances =
                Float8(sqr(distance) - sqr(tubeRadius)) / multiplyAdd(Float8(distance), cosines, root);
            const auto toPoints = directions * distances;
            const auto beyond = dot(toPoints, convert<Float3>(part.direction))
                - Float8(distance * dot3(seen.outwards, part.direction));
            const auto counted = clamp(
                multiplyAdd(beyond, Float8(One<Float>() / (edgeWidth * tubeRadius)), Half<Float8>()), Zero<Float8>(),
                One<Float8>()
            );
            return {toPoints, counted * Float8(Two<Float>() * Pi<Float>() * versine / seen.share)};
        }

        TubeEmitter::Part arc(const Float4& center, const Float4& direction, const Float radius, const Float halfAngle)
        {
            return {TubeEmitter::PartKind::Arc, center, direction, radius, halfAngle};
        }
    }

    std::optional<TubeEmitter> TubeEmitter::of(const Form& form)
    {
        TubeEmitter tube{};
        if (const auto* const torus = dynamic_cast<const Torus*>(&form))
        {
            tube.tubeRadius = torus->tubeRadius;
            tube.parts[0] = arc(Zero<Float4>(), -OneZ<Float4>(), torus->majorRadius(), Pi<Float>());
            tube.partCount = 1;
            return tube;
        }
        if (const auto* const torus = dynamic_cast<const CappedTorus*>(&form))
        {
            tube.tubeRadius = torus->tubeRadius;
            tube.parts[0] = arc(Zero<Float4>(), -OneZ<Float4>(), torus->majorRadius(), torus->halfAngle);
            tube.partCount = 1;
            if (torus->halfAngle < Pi<Float>())
            {
                // the ends at both sides of -z, each facing on around the circle
                for (const auto side : {NegativeOne<Float>(), One<Float>()})
                {
                    const auto outwards =
                        Float4(side * torus->endSine, Zero<Float>(), -torus->endCosine, Zero<Float>());
                    tube.parts[tube.partCount++] = {
                        PartKind::End, outwards * Float4(torus->majorRadius()), turned(outwards) * Float4(side),
                        Zero<Float>(), Zero<Float>()
                    };
                }
            }
            return tube;
        }
        if (const auto* const link = dynamic_cast<const Link*>(&form))
        {
            tube.tubeRadius = link->tubeRadius;
            for (const auto side : {NegativeOne<Float>(), One<Float>()})
            {
                const auto towards = OneX<Float4>() * Float4(side);
                tube.parts[tube.partCount++] =
                    arc(
                        towards * Float4(link->halfLength()), towards, link->majorRadius(), Half<Float>() * Pi<Float>()
                    );
                if (link->halfLength() > Zero<Float>())
                {
                    tube.parts[tube.partCount++] = {
                        PartKind::Line, Zero<Float4>(), OneZ<Float4>() * Float4(side), link->majorRadius(),
                        link->halfLength()
                    };
                }
            }
            return tube;
        }
        return std::nullopt;
    }

    TubeEmitter::View TubeEmitter::viewFrom(const Float4& point) const noexcept
    {
        View view{};
        auto whole = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            const auto& part = parts[index];
            auto& seen = view.parts[index];
            const auto fromCenter = zeroW(point - part.center);
            seen.height = y(fromCenter);
            if (part.kind == PartKind::End)
            {
                seen.across = max(length3(fromCenter), tubeRadius * Float{1.0001f});
                seen.outwards = -fromCenter / Float4(seen.across);
                seen.share = Pi<Float>() * sqr(tubeRadius / seen.across);
            }
            else if (part.kind == PartKind::Arc)
            {
                const auto acrossAxis = across(fromCenter);
                seen.across = length3(acrossAxis);
                const auto onAxis = !(seen.across > Float{1e-6f} * part.radius);
                seen.outwards = select(onAxis, part.direction, acrossAxis / Float4(max(seen.across, Tiny)));
                seen.nearest = max(sqr(seen.across - part.radius) + sqr(seen.height), Tiny);
                seen.growth = Two<Float>() * seen.across * part.radius;
                // half the angles of its ends from the point's direction (a whole circle from the far side on)
                seen.closed = part.halfExtent >= Pi<Float>();
                const auto towards = vectorization::atan2(
                    dot3(seen.outwards, part.direction), dot3(seen.outwards, turned(part.direction))
                );
                sincos(
                    Half<Float4>()
                        * Float4(-part.halfExtent - towards, part.halfExtent - towards, Zero<Float>(), Zero<Float>()),
                    seen.endSines, seen.endCosines
                );
            }
            else
            {
                seen.across = dot3(fromCenter, part.direction) - part.radius;
                seen.along = dot3(fromCenter, turned(part.direction));
                seen.nearest = max(sqr(seen.across) + sqr(seen.height), Tiny);
                seen.growth = One<Float>();
                seen.endSines =
                    Float4(-part.halfExtent - seen.along, part.halfExtent - seen.along, Zero<Float>(), Zero<Float>());
            }
            if (part.kind != PartKind::End)
            {
                const auto spread = spreadBy(part, seen, Float8(seen.nearest));
                seen.first = min(spread.first);
                seen.span = min(spread.span);
                seen.halfWidth = min(halfWidths(Float8(seen.nearest), tubeRadius));
                seen.isNear = seen.nearest < sqr(NearReach * tubeRadius);
                seen.share = Two<Float>() * tubeRadius * seen.span / min(spread.scale);
                if (part.kind == PartKind::Arc)
                {
                    seen.share *= part.radius;
                }
            }
            whole += seen.share;
        }
        auto start = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            auto& seen = view.parts[index];
            seen.start = start;
            seen.share /= whole;
            start += seen.share;
        }
        return view;
    }

    TubeEmitter::Samples TubeEmitter::sample(
        const View& view, const Float8& xiX, const Float8& xiY, const Float edgeWidth
    ) const noexcept
    {
        Samples samples{Zero<Float3x8>(), Zero<Float8>()};
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            // the last part that begins at or before the lane's value
            const auto& part = parts[index];
            const auto& seen = view.parts[index];
            const auto begun = xiX >= Float8(seen.start);
            const auto last = index + One<ASizeT>() == partCount;
            const auto ended = last ? Float8(Two<Float>()) : Float8(view.parts[index + One<ASizeT>()].start);
            const auto inPart = begun & (xiX < ended);
            if (allFalse(inPart) || !(seen.share > Zero<Float>()))
            {
                continue;
            }
            const auto within = clamp((xiX - Float8(seen.start)) / Float8(seen.share), Zero<Float8>(), One<Float8>());
            auto partSamples = Samples{};
            if (part.kind == PartKind::End)
            {
                partSamples = sampleEnd(part, seen, tubeRadius, within, xiY, edgeWidth);
            }
            else
            {
                partSamples = sampleTube(part, seen, tubeRadius, within, xiY);
            }
            samples.solidAngles = select(inPart, partSamples.solidAngles, samples.solidAngles);
            samples.toPoints = Float3x8(
                select(inPart, partSamples.toPoints.soaX, samples.toPoints.soaX),
                select(inPart, partSamples.toPoints.soaY, samples.toPoints.soaY),
                select(inPart, partSamples.toPoints.soaZ, samples.toPoints.soaZ)
            );
        }
        return samples;
    }

    Float TubeEmitter::density(const View& view, const Float4& point, const Float4& toPoint) const noexcept
    {
        const auto onSurface = zeroW(point + toPoint);
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            const auto& part = parts[index];
            const auto& seen = view.parts[index];
            const auto fromCenter = onSurface - part.center;
            if (part.kind == PartKind::End)
            {
                // the ends come after the circle, which isn't theirs: the one the point lies on
                if (length3(fromCenter) > Float{1.01f} * tubeRadius
                    || dot3(fromCenter, part.direction) < Zero<Float>())
                {
                    continue;
                }
                const auto sineSquared = min(sqr(tubeRadius / seen.across), One<Float>());
                const auto versine = sineSquared / (One<Float>() + std::sqrt(One<Float>() - sineSquared));
                return seen.share / (Two<Float>() * Pi<Float>() * versine);
            }

            const auto arc = part.kind == PartKind::Arc;
            const auto along = dot3(fromCenter, turned(part.direction));
            const auto acrossAxis = across(fromCenter);
            const auto outwards = arc ? acrossAxis / Float4(max(length3(acrossAxis), Tiny)) : part.direction;
            const auto inPart = arc
                ? seen.closed || dot3(outwards, part.direction) >= std::cos(part.halfExtent) - Float{1e-5f}
                : vectorization::abs(along) <= part.halfExtent && dot3(fromCenter, part.direction) > Zero<Float>();
            if (!inPart)
            {
                continue;
            }

            // its section, and the angle it is seen under there from the tube's center
            const auto apart = outwards - seen.outwards;
            const auto versine = Half<Float>() * dot3(apart, apart);
            const auto offset = arc ? versine : sqr(along - seen.along);
            const auto pointOutwards = arc ? seen.across - part.radius - seen.across * versine : seen.across;
            const auto centerSquared = sqr(pointOutwards) + sqr(seen.height);
            const auto toOutwards = dot3(toPoint, outwards);
            const auto angle = vectorization::atan2(
                -(toOutwards * pointOutwards + y(toPoint) * seen.height),
                y(toPoint) * -pointOutwards + toOutwards * seen.height
            );
            const auto halfWidth = min(halfWidths(Float8(centerSquared), tubeRadius));
            if (!(halfWidth > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto share = Float8(clamp(angle / halfWidth, NegativeOne<Float>(), One<Float>()));
            const auto density = placeDensities(
                seen, centerSpread(part, seen), surfaceSpread(part, seen, tubeRadius, share), Float8(offset)
            );
            const auto sections = arc
                ? arcSections(part, seen, One<Float8>(), Zero<Float8>(), Float8(versine), density)
                : lineSections(part, seen, Zero<Float8>(), density);
            const auto solidAngle = min(tubeSolidAngles(
                sections, Float8(sqr(toOutwards) + sqr(y(toPoint))), Float8(dot3(toPoint, toPoint)),
                Float8(pointOutwards + toOutwards), Float8(Two<Float>() * halfWidth), seen.share
            ));
            return solidAngle > Zero<Float>() ? One<Float>() / solidAngle : Zero<Float>();
        }
        return Zero<Float>();
    }

    TubeEmitter::SurfacePoints TubeEmitter::surfacePoints(const Float8& xiX, const Float8& xiY) const noexcept
    {
        // the parts by their area; around the tube evenly
        const auto areaOf = [this](const Part& part)
        {
            const auto around = Two<Float>() * Pi<Float>() * tubeRadius;
            switch (part.kind)
            {
            case PartKind::End: return around * tubeRadius;
            case PartKind::Arc: return around * Two<Float>() * part.halfExtent * part.radius;
            default: return around * Two<Float>() * part.halfExtent;
            }
        };
        auto whole = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            whole += areaOf(parts[index]);
        }
        Float8 sines, cosines;
        sincos(xiY * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
        SurfacePoints surface{Zero<Float3x8>(), Zero<Float3x8>(), Zero<Float8>()};
        auto start = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < partCount; ++index)
        {
            const auto& part = parts[index];
            const auto share = areaOf(part) / whole;
            const auto within =
                clamp((xiX - Float8(start)) / Float8(share), Zero<Float8>(), One<Float8>());
            const auto center = Float3x8(convert<Float3>(part.center));
            const auto direction = Float3x8(convert<Float3>(part.direction));
            const auto beside = Float3x8(convert<Float3>(turned(part.direction)));
            auto centers = center;
            auto normals = direction;
            auto areas = Float8(whole);
            if (part.kind == PartKind::End)
            {
                // even in the height over the half ball's base
                const auto heights = within;
                const auto radii = sqrt(max(One<Float8>() - heights * heights, Zero<Float8>()));
                normals = multiplyAdd(direction, heights, beside * (radii * cosines))
                    + Float3x8(Zero<Float8>(), radii * sines, Zero<Float8>());
            }
            else
            {
                const auto offsets =
                    (Two<Float8>() * within - One<Float8>()) * Float8(part.halfExtent);
                auto outwards = direction;
                if (part.kind == PartKind::Arc)
                {
                    Float8 offsetSines, offsetCosines;
                    sincos(offsets, offsetSines, offsetCosines);
                    outwards = multiplyAdd(direction, offsetCosines, beside * offsetSines);
                    areas = areas * multiplyAdd(Float8(tubeRadius / part.radius), cosines, One<Float8>());
                }
                else
                {
                    centers = multiplyAdd(beside, offsets, center);
                }
                centers = multiplyAdd(outwards, Float8(part.radius), centers);
                normals = outwards * cosines + Float3x8(Zero<Float8>(), sines, Zero<Float8>());
            }
            const auto points = multiplyAdd(normals, Float8(tubeRadius), centers);
            const auto inPart = xiX >= Float8(start);
            const auto chosen = [&inPart](const Float3x8& here, const Float3x8& before)
            {
                return Float3x8(
                    select(inPart, here.soaX, before.soaX), select(inPart, here.soaY, before.soaY),
                    select(inPart, here.soaZ, before.soaZ)
                );
            };
            surface.points = chosen(points, surface.points);
            surface.normals = chosen(normals, surface.normals);
            surface.areas = select(inPart, areas, surface.areas);
            start += share;
        }
        return surface;
    }
}
