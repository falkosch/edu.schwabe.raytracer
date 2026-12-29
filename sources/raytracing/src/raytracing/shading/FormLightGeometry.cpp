#include "raytracing/shading/FormLightGeometry.h"
#include "../../stdafx.h"

#include "raytracing/common/spread_direction.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SpotLightPatch.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

namespace raytracer
{
    namespace
    {
        // The directions a convex form's area is the mean outline of (a quarter of it: Cauchy), seen from a distance of
        // so many times its size, and the points and directions that tell how much of a form's light meets itself
        constexpr ASizeT OutlineDirections = 256;
        constexpr auto OutlineDistance = static_cast<Float>(200);
        constexpr ASizeT EscapeRays = 4096;

        // The lines that tell how much a form shows of itself
        constexpr ASizeT ShownLines = 4096;

        // How far from its surface a ray starts that leaves the form, per its scale in the form's space
        constexpr auto EscapeOffset = static_cast<Float>(1e-4);

        // A ray that no side of the form's surface is culled for, unless by the orientation
        RayCast
        formRay(const Float4& origin, const Float4& direction, const Int cullingOrientation = Zero<Int>()) noexcept
        {
            return RayCast(
                Ray(oneW(origin), zeroW(direction)), cullingOrientationToMask(cullingOrientation), Zero<Size2>(),
                Infinity<Float>()
            );
        }

        // The mean of the form's outlines over all directions, times 4
        [[nodiscard]] Float convexArea(const FormLightGeometry& geometry, const ConvexEmitter& convex) noexcept
        {
            if (convex.oneSided)
            {
                const auto normal = cross3(geometry.model * OneZ<Float4>(), geometry.model * OneX<Float4>());
                return Pi<Float>() * length3(normal);
            }
            LightInfo light;
            light.form = geometry;
            const auto extents = convex.halfExtents();
            const auto size = length3(geometry.model * (OneX<Float4>() * extents))
                + length3(geometry.model * (OneY<Float4>() * extents))
                + length3(geometry.model * (OneZ<Float4>() * extents));
            const auto distance = OutlineDistance * size;
            auto outlines = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < OutlineDirections; ++index)
            {
                const auto direction = spreadDirection(index, OutlineDirections);
                const auto patch =
                    SpotLightPatch(light, light.position + direction * Float4(distance), -direction);
                outlines += patch.projectedSolidAngle * sqr(distance);
            }
            return static_cast<Float>(4) * outlines / static_cast<Float>(OutlineDirections);
        }

        // The area of a convex solid that shows as much of itself from all around as the closed form does (Cauchy):
        // that of a sphere around it times the share of the lines through the sphere that meet the form
        [[nodiscard]] Float shownArea(const FormLightGeometry& geometry) noexcept
        {
            const auto offset = sequenceOffset2D(Zero<UInt_32>());
            auto meeting = Zero<Float>();
            for (auto line = Zero<ASizeT>(); line < ShownLines; ++line)
            {
                const auto direction = spreadDirection(line, ShownLines);
                const auto place = sequencePoint2D(offset, line);
                const auto across = geometry.boundingRadius * std::sqrt(x(place));
                const auto turn = y(place) * Two<Float>() * Pi<Float>();
                const auto origin =
                    Float4(across * std::cos(turn), across * std::sin(turn), -geometry.boundingRadius, Zero<Float>())
                    * tangentFrame(direction);
                meeting += geometry.distance(origin, direction) < Infinity<Float>() ? One<Float>() : Zero<Float>();
            }
            return static_cast<Float>(4) * Pi<Float>() * sqr(geometry.boundingRadius) * meeting
                   / static_cast<Float>(ShownLines);
        }

        // The form's area times the share of its light that doesn't meet the form again
        [[nodiscard]] Float escapingArea(const FormLightGeometry& geometry) noexcept
        {
            auto areas = Zero<Float>();
            auto escaping = Zero<Float>();
            const auto offset = sequenceOffset2D(Zero<UInt_32>());
            const auto* const facets = std::get_if<FacetEmitter>(&geometry.emitter);
            const auto* const tree = std::get_if<FacetTreeEmitter>(&geometry.emitter);
            for (auto first = Zero<ASizeT>(); first < EscapeRays; first += Float8::SIZE)
            {
                Float8 xiX, xiY;
                sequencePoints2D(offset, first, xiX, xiY);
                // points even over the form's surface, their normals and their areas, in the form's space
                Float3 points[Float8::SIZE];
                Float3 normals[Float8::SIZE];
                Float8 pointAreas;
                if (facets || tree)
                {
                    // the facets by xiX and the points' weights of their edges in lanes, the facets one by one (a
                    // tree's places without a facet have no area)
                    const auto count = static_cast<Float>(facets ? facets->facets.size() : tree->facetPlaces());
                    const auto places = xiX * Float8(count);
                    const auto indices = min(floor(places), Float8(count - One<Float>()));
                    const auto roots = sqrt(clamp(places - indices, Zero<Float8>(), One<Float8>()));
                    const auto alongFirst = roots * (One<Float8>() - xiY);
                    const auto alongSecond = roots * xiY;
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        const auto place = static_cast<ASizeT>(indices[lane]);
                        const auto [corner, firstEdge, secondEdge, normal, area] =
                            facets ? facets->facets[place] : tree->facetAt(place);
                        const auto point = corner
                            + firstEdge * Float4(alongFirst[lane])
                            + secondEdge * Float4(alongSecond[lane]);
                        points[lane] = convert<Float3>(geometry.inverseModel * point);
                        // a place without a facet: any normal, no area
                        normals[lane] =
                            convert<Float3>(area > Zero<Float>() ? geometry.transposedModel * normal : OneY<Float4>());
                        pointAreas[lane] = area * count;
                    }
                }
                else
                {
                    const auto surface = std::get<TubeEmitter>(geometry.emitter).surfacePoints(xiX, xiY);
                    store(surface.points, points);
                    store(surface.normals, normals);
                    // the area as the model scales it
                    const auto scales = length(surface.normals * geometry.inverseModel);
                    pointAreas = surface.areas * scales * Float8(geometry.volumeScale);
                }
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    // a direction by its cosine to the surface in the world
                    const auto formNormal = normalize3(convert<Float4>(normals[lane]));
                    const auto normal = normalize3(zeroW(geometry.transposedInverseModel * formNormal));
                    const auto xi = sequencePoint2D(deriveSeed(One<UInt_32>(), static_cast<UInt_32>(first + lane)), 0);
                    const auto radius = std::sqrt(x(xi));
                    const auto turn = y(xi) * Two<Float>() * Pi<Float>();
                    const auto direction = Float4(
                        radius * std::cos(turn), radius * std::sin(turn), std::sqrt(One<Float>() - x(xi)), Zero<Float>()
                    ) * tangentFrame(normal);
                    const auto origin =
                        multiplyAdd(formNormal, Float4(EscapeOffset), convert<Float4>(points[lane]));
                    FacetIntersection hit{};
                    const auto ray =
                        formRay(origin, normalize3(zeroW(geometry.inverseModel * zeroW(direction))));
                    const auto meets = geometry.form->findAnyIntersection(ray, nullptr, hit) < Infinity<Float>();
                    areas += pointAreas[lane];
                    escaping += meets ? Zero<Float>() : pointAreas[lane];
                }
            }
            if (tree)
            {
                return tree->area() * escaping / areas;
            }
            return facets ? facets->area() * escaping / areas : escaping / static_cast<Float>(EscapeRays);
        }
    }

    namespace
    {
        // The points that stand for a ring's surface
        constexpr ASizeT RingPoints = 512;

        // sides: half the form's extents along its axes, in the world
        [[nodiscard]] LightParts partsOf(const FormLightGeometry& geometry, const std::span<const Float4, 3> sides)
        {
            std::vector<Float4> points;
            std::vector<Float> areas;
            const auto add = [&](const FacetEmitter::Facet& facet)
            {
                if (facet.area > Zero<Float>())
                {
                    points.push_back(
                        facet.corner + (facet.firstEdge + facet.secondEdge) * Float4(static_cast<Float>(1.0 / 3.0))
                    );
                    areas.push_back(facet.area);
                }
            };
            if (geometry.convex())
            {
                return LightParts::along(sides[0], sides[1], sides[2]);
            }
            if (const auto* const facets = std::get_if<FacetEmitter>(&geometry.emitter))
            {
                std::ranges::for_each(facets->facets, add);
            }
            else if (const auto* const tree = std::get_if<FacetTreeEmitter>(&geometry.emitter))
            {
                for (auto place = Zero<ASizeT>(); place < tree->facetPlaces(); ++place)
                {
                    add(tree->facetAt(place));
                }
            }
            else
            {
                const auto offset = sequenceOffset2D(Zero<UInt_32>());
                for (auto first = Zero<ASizeT>(); first < RingPoints; first += Float8::SIZE)
                {
                    Float8 xiX, xiY;
                    sequencePoints2D(offset, first, xiX, xiY);
                    const auto surface = std::get<TubeEmitter>(geometry.emitter).surfacePoints(xiX, xiY);
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        points.push_back(zeroW(geometry.model * convert<Float4>(aos(surface.points, lane))));
                        areas.push_back(surface.areas[lane]);
                    }
                }
            }
            return LightParts::of(points, areas);
        }
    }

    std::optional<FormLightGeometry>
    FormLightGeometry::of(std::shared_ptr<const Form> form, const MFloat4x4& model)
    {
        if (!form)
        {
            return std::nullopt;
        }
        FormLightGeometry geometry;
        geometry.model = model;
        geometry.transposedModel = transpose(model);
        geometry.inverseModel = inverse(model);
        geometry.transposedInverseModel = transpose(geometry.inverseModel);
        geometry.volumeScale = vectorization::abs(
            dot3(model * OneX<Float4>(), cross3(model * OneY<Float4>(), model * OneZ<Float4>()))
        );
        const auto bounding = form->getBounding();
        const auto halfExtents = zeroW(max(abs(bounding.minimum), abs(bounding.maximum)));
        const Float4 sides[] = {
            model * (halfExtents * OneX<Float4>()), model * (halfExtents * OneY<Float4>()),
            model * (halfExtents * OneZ<Float4>())
        };
        geometry.longestHalfExtent = Zero<Float4>();
        auto squaredRadius = Zero<Float4>();
        for (const auto& side : sides)
        {
            const auto squaredLength = dot3v(side, side);
            squaredRadius += squaredLength;
            geometry.longestHalfExtent = select(
                squaredLength > dot3v(geometry.longestHalfExtent, geometry.longestHalfExtent), side,
                geometry.longestHalfExtent
            );
        }
        geometry.boundingRadius = x(sqrt(squaredRadius));
        geometry.emittingArea = Zero<Float>();
        if (const auto convexEmitter = ConvexEmitter::of(*form))
        {
            geometry.emitter = *convexEmitter;
        }
        else if (const auto tube = TubeEmitter::of(*form))
        {
            geometry.emitter = *tube;
        }
        else if (auto facets = FacetEmitter::of(*form, model))
        {
            geometry.emitter = std::move(*facets);
        }
        else if (auto tree = FacetTreeEmitter::of(*form, model))
        {
            geometry.emitter = std::move(*tree);
        }
        else
        {
            return std::nullopt;
        }
        geometry.form = std::move(form);
        const auto* const convexEmitter = geometry.convex();
        const auto* const facets = std::get_if<FacetEmitter>(&geometry.emitter);
        const auto* const tree = std::get_if<FacetTreeEmitter>(&geometry.emitter);
        const auto facetDepth = facets ? facets->depth : tree ? tree->depth : Zero<Float>();
        // rays from the facets that stand for a surface would start beside it
        geometry.emittingArea = convexEmitter     ? convexArea(geometry, *convexEmitter)
            : facetDepth > Zero<Float>() ? shownArea(geometry)
                                         : escapingArea(geometry);
        geometry.parts = partsOf(geometry, sides);
        return geometry;
    }

    const ConvexEmitter* FormLightGeometry::convex() const noexcept
    {
        return std::get_if<ConvexEmitter>(&emitter);
    }

    Float8 FormLightGeometry::distances(
        const Float4& fromCenter, const Float3x8& directions, const ASizeT count
    ) const noexcept
    {
        return seenDistances(fromCenter, directions, Zero<Int>(), count);
    }

    Float8 FormLightGeometry::exitDistances(
        const Float4& fromCenter, const Float3x8& directions, const ASizeT count
    ) const noexcept
    {
        return seenDistances(fromCenter, directions, One<Int>(), count);
    }

    Float8 FormLightGeometry::seenDistances(
        const Float4& fromCenter, const Float3x8& directions, const Int cullingOrientation, const ASizeT count
    ) const noexcept
    {
        // in the form's space, where the rays are as many times as long as the directions are there
        const auto origin = inverseModel * zeroW(fromCenter);
        const auto inForm = directions * transposedInverseModel;
        const auto lengths = length(inForm);
        const auto formDirections = inForm / lengths;
        // the distances come one by one, from a virtual call per ray (once per light, when it is built)
        auto found = Infinity<Float8>();
        const auto lanes = std::min(count, Float8::SIZE);
        for (auto lane = Zero<ASizeT>(); lane < lanes; ++lane)
        {
            FacetIntersection hit{};
            found[lane] = form->findNearestIntersection(
                formRay(origin, convert<Float4>(aos(formDirections, lane)), cullingOrientation), nullptr, hit
            );
        }
        return found / lengths;
    }

    Float FormLightGeometry::distance(const Float4& fromCenter, const Float4& direction) const noexcept
    {
        FacetIntersection hit{};
        const auto inForm = zeroW(inverseModel * zeroW(direction));
        const auto length = length3(inForm);
        return form->findNearestIntersection(
                   formRay(inverseModel * zeroW(fromCenter), inForm / Float4(length)), nullptr, hit
               )
            / length;
    }

    FormLightGeometry::SurfacePoint
    FormLightGeometry::surfaceAt(const Float4& fromCenter, const Float4& direction) const noexcept
    {
        // a lane without a sample has no direction: such a ray, no number once it is normalized, would meet every box of a
        // mesh's tree and test all of its facets
        const auto along = zeroW(inverseModel * zeroW(direction));
        if (!(dot3(along, along) > Zero<Float>()))
        {
            return {Zero<Float4>(), Zero<Float4>(), false};
        }
        const auto inForm = normalize3(along);
        FacetIntersection hit{};
        if (!(form->findNearestIntersection(formRay(inverseModel * zeroW(fromCenter), inForm), nullptr, hit)
              < Infinity<Float>()))
        {
            return {Zero<Float4>(), Zero<Float4>(), false};
        }
        // an open mesh glows from both sides: the normal of the one the ray meets
        const auto normal = normalize3(zeroW(transposedInverseModel * zeroW(hit.smoothedNormal)));
        const auto fromBehind = dot3v(hit.msSurfaceNormal, inForm) > Zero<Float4>();
        return {hit.texCoords, select(fromBehind, -normal, normal), true};
    }

    bool FormLightGeometry::glowsAt(
        const Float4& fromCenter, const Float4& direction, const Float distanceThere, const Float tolerance
    ) const noexcept
    {
        if (const auto* const convexEmitter = convex();
            convexEmitter && convexEmitter->oneSided && !(y(inverseModel * zeroW(fromCenter)) > Zero<Float>()))
        {
            return false;
        }
        return vectorization::abs(distance(fromCenter, direction) - distanceThere) <= tolerance;
    }
}
