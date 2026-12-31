#include "raytracing/geometry/forms/WavyForm.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/CappedCone.h"

namespace raytracer
{
    namespace
    {
        // The number of the waves' surface among a body's own (SpanBound::surface)
        constexpr auto WavesSurface = ~UInt_32{};

        // A ray may go through the waves this often: more crossings are left out
        constexpr auto MaxCrossings = 16;

        // A normal that is less upright than this is a wall's or the ground's
        constexpr auto Upright = static_cast<Float>(1e-3);

        // The least cosine between a ray and the waves that it meets
        constexpr auto LeastFacing = static_cast<Float>(1e-3);
    }

    WavyForm::WavyForm(
        std::unique_ptr<const Form> bodyIn, const LevelTop& topIn, std::shared_ptr<const WaterWaves> wavesIn,
        const MFloat4x4& modelMatrix
    ) noexcept
        : body(std::move(bodyIn)), top(topIn), waves(std::move(wavesIn)), toScene(transpose(modelMatrix))
    {
        const auto axis = zeroW(modelMatrix * top.up);
        level = y(modelMatrix * oneW(top.up * Float4(top.height)));
        reach = waves->highest() / length3(axis);
        stretch = One<Float>();
        shift = Zero<Float>();
        if (top.kind == LevelTop::Kind::Prism)
        {
            outline = body.get();
            stretch = (top.height - top.bottom) / (top.height + reach - top.bottom);
            shift = top.bottom * (One<Float>() - stretch);
        }
        else if (top.kind == LevelTop::Kind::Sheet)
        {
            cylinder = std::make_unique<CappedCone>(One<Float>(), One<Float>());
            outline = cylinder.get();
            stretch = One<Float>() / max(reach, std::numeric_limits<Float>::min());
            shift = -top.height * stretch;
        }
    }

    WavyForm::~WavyForm() = default;

    std::optional<LevelTop> WavyForm::topOf(const Form& form, const MFloat4x4& modelMatrix) noexcept
    {
        constexpr auto Sheared = static_cast<Float>(0.99995);
        const auto normal = zeroW(OneY<Float4>() * modelMatrix);
        const auto top = LevelTop::of(form, normal / Float4(length3(normal)));
        if (!top)
        {
            return {};
        }
        // (its axis is upright in the scene too, unless its matrix shears it)
        const auto axis = zeroW(modelMatrix * top->up);
        return y(axis) > Sheared * length3(axis) ? top : std::nullopt;
    }

    const Form& WavyForm::getBody() const noexcept
    {
        return *body;
    }

    const std::shared_ptr<const WaterWaves>& WavyForm::getWaves() const noexcept
    {
        return waves;
    }

    Float WavyForm::getLevel() const noexcept
    {
        return level;
    }

    bool WavyForm::isInfinite() const noexcept
    {
        return !outline;
    }

    std::optional<Form::PlaneReach> WavyForm::planeReach() const noexcept
    {
        return outline ? std::nullopt
                       : std::optional(PlaneReach{top.up - OneW<Float4>() * Float4(top.height), reach});
    }

    AxisAlignedBoundingBox WavyForm::getBounding() const noexcept
    {
        const auto bounds = body->getBounding();
        const auto upwards = top.up * Float4(reach);
        return AxisAlignedBoundingBox(
            min(bounds.minimum, bounds.minimum + upwards)
                - (top.kind == LevelTop::Kind::Sheet ? abs(upwards) : Zero<Float4>()),
            max(bounds.maximum, bounds.maximum + upwards)
                + (top.kind == LevelTop::Kind::Sheet ? abs(upwards) : Zero<Float4>())
        );
    }

    ASizeT WavyForm::getFaceCount() const noexcept
    {
        return body->getFaceCount();
    }

    bool WavyForm::isSolid() const noexcept
    {
        return body->isSolid();
    }

    Float WavyForm::getIndividualIntersectionCosts() const noexcept
    {
        // (most rays meet a wall's box or miss; one over the waves takes some hundred)
        return static_cast<Float>(150);
    }

    Float4 WavyForm::onTop(const Float4& point) const noexcept
    {
        return point + top.up * Float4(top.height - dot3(point, top.up));
    }

    RayCast WavyForm::inBody(const RayCast& rayCast) const noexcept
    {
        const auto& ray = rayCast.ray;
        const auto more = stretch - One<Float>();
        // (its direction keeps the distances: it has any length then)
        auto stretched = rayCast;
        stretched.ray = Ray(
            ray.origin + top.up * Float4(dot3(ray.origin, top.up) * more + shift),
            ray.direction + top.up * Float4(dot3(ray.direction, top.up) * more)
        );
        stretched.originIds = Zero<Size2>();
        return stretched;
    }

    WaveWalk WavyForm::walkOf(const RayCast& rayCast, const Float seenBy, Float& perLengthOut) const noexcept
    {
        const auto inScene = toObjectSpace(rayCast, toScene);
        perLengthOut = length3(zeroW(zeroW(rayCast.ray.direction) * toScene));
        return {
            *waves, Ray(inScene.ray.origin - OneY<Float4>() * Float4(level), inScene.ray.direction), inScene.width,
            inScene.spread, seenBy
        };
    }

    template <typename Visit>
    void WavyForm::overBounds(
        const RayCast& rayCast, const FacetIntersection* const origin, Visit&& visit
    ) const noexcept
    {
        const auto own = origin && selfOcclusion(rayCast, reinterpret_cast<ASizeT>(this));
        const auto facing = own ? dot3(origin->msSurfaceNormal, rayCast.ray.direction) : Zero<Float>();
        const auto onWaves = own && dot3(origin->msSurfaceNormal, top.up) > Upright;
        // out through a wall, which is upright, or the ground: the ray doesn't come back
        if (own && !onWaves && facing > Zero<Float>())
        {
            return;
        }
        auto from = Zero<Float>();
        auto to = rayCast.maxDistance;
        auto leaves = false;
        auto entrySurface = Zero<UInt_32>();
        auto exitSurface = Zero<UInt_32>();
        if (outline)
        {
            SpanList spans;
            outline->findSpans(inBody(rayCast), spans);
            if (spans.empty())
            {
                return;
            }
            const auto& span = *spans.begin();
            from = max(span.entry.distance, Zero<Float>());
            entrySurface = span.entry.surface;
            exitSurface = span.exit.surface;
            leaves = span.exit.distance < rayCast.maxDistance;
            to = min(span.exit.distance, rayCast.maxDistance);
        }
        Float perLength;
        auto walk = walkOf(rayCast, own ? origin->width : Zero<Float>(), perLength);
        const auto hasWalls = top.kind == LevelTop::Kind::Prism;
        auto isAbove = own ? facing > Zero<Float>() : walk.isAbove(from * perLength);
        if (!own && !isAbove && from > Zero<Float>() && hasWalls
            && !visit(Bound{from, entrySurface, true, Zero<Float4>()}))
        {
            return;
        }
        auto fromSurface = onWaves;
        for (auto crossings = 0; crossings < MaxCrossings; ++crossings)
        {
            const auto crossing = walk.next(from * perLength, to * perLength, isAbove, fromSurface);
            if (!crossing)
            {
                break;
            }
            from = crossing->distance / perLength;
            if (!visit(Bound{from, WavesSurface, isAbove, crossing->slopes}))
            {
                return;
            }
            isAbove = !isAbove;
            fromSurface = true;
        }
        if (!isAbove && leaves && hasWalls)
        {
            visit(Bound{to, exitSurface, false, Zero<Float4>()});
        }
    }

    Float4 WavyForm::normalOf(const Float4& slopes) const noexcept
    {
        // (a normal goes into the form's space by the transposed matrix)
        return normalize3(zeroW(toScene * (OneY<Float4>() - slopes)));
    }

    void WavyForm::surfaceAt(
        const RayCast& rayCast, const Bound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto msVertex = oneW(point(rayCast.ray, bound.distance));
        if (bound.surface == WavesSurface)
        {
            // the still water's as seen from above
            const auto above = RayCast(
                Ray(onTop(msVertex) + top.up, -top.up), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(),
                Two<Float>()
            );
            if (outOfReach(above, body->findNearestIntersection(above, nullptr, intersectionOut)))
            {
                intersectionOut.texCoords = OneW<Float4>();
            }
            const auto normal = normalOf(bound.slopes);
            // A ray that grazes a crest enters it where that faces it: the crossing is as exact as the ray is wide, and
            // a slope a little beside it may be the crest's other side
            const auto direction = normalize3(zeroW(rayCast.ray.direction));
            const auto side = bound.enters ? NegativeOne<Float4>() : One<Float4>();
            const auto missing = max(Float4(LeastFacing) - side * dot3v(normal, direction), Zero<Float4>());
            intersectionOut.msSurfaceNormal = normalize3(normal + side * direction * missing);
            intersectionOut.smoothedNormal = top.up;
        }
        else
        {
            body->spanIntersection(
                inBody(rayCast), SpanBound{bound.distance, bound.surface, Zero<UInt_32>(), false, false},
                intersectionOut
            );
            intersectionOut.msSurfaceNormal = intersectionOut.surfaceNormal;
        }
        intersectionOut.surfaceNormal = intersectionOut.msSurfaceNormal;
        intersectionOut.msVertex = msVertex;
        intersectionOut.vertex = msVertex;
        intersectionOut.node = this;
    }

    Float WavyForm::firstSeen(
        const RayCast& rayCast, const FacetIntersection* const origin, FacetIntersection& intersectionOut
    ) const noexcept
    {
        const auto seesEntries = !frontfaceCulled(rayCast);
        const auto seesExits = !backfaceCulled(rayCast);
        auto distance = rayCast.maxDistance;
        overBounds(rayCast, origin, [&](const Bound& bound)
        {
            if (!(bound.enters ? seesEntries : seesExits))
            {
                return true;
            }
            if (!outOfReach(rayCast, bound.distance))
            {
                surfaceAt(rayCast, bound, intersectionOut);
                distance = bound.distance;
            }
            return false;
        });
        return distance;
    }

    Float WavyForm::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return firstSeen(rayCast, originIntersection, intersectionOut);
    }

    Float WavyForm::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const originIntersection, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return firstSeen(rayCast, originIntersection, intersectionOut);
    }

    void WavyForm::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        if (!isSolid())
        {
            return;
        }
        // (one that begins inside)
        auto entry = SpanBound{NegativeInfinity<Float>(), WavesSurface, Zero<UInt_32>(), false, false};
        auto within = false;
        auto any = false;
        overBounds(rayCast, nullptr, [&](const Bound& bound)
        {
            const auto here = SpanBound{bound.distance, bound.surface, Zero<UInt_32>(), false, false};
            any = true;
            within = bound.enters;
            if (bound.enters)
            {
                entry = here;
            }
            else
            {
                spansOut.add(entry, here);
            }
            return true;
        });
        // the rest of a ray that ends inside, and all of one that never leaves
        if (within || (!any && isInside(rayCast)))
        {
            spansOut.add(entry, SpanBound{Infinity<Float>(), WavesSurface, Zero<UInt_32>(), false, false});
        }
    }

    bool WavyForm::isInside(const RayCast& rayCast) const noexcept
    {
        if (outline)
        {
            SpanList spans;
            outline->findSpans(inBody(rayCast), spans);
            if (spans.empty() || spans.begin()->entry.distance > Zero<Float>())
            {
                return false;
            }
        }
        Float perLength;
        return !walkOf(rayCast, Zero<Float>(), perLength).isAbove(Zero<Float>());
    }

    void WavyForm::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        auto through = Bound{bound.distance, bound.surface, true, Zero<Float4>()};
        if (bound.surface == WavesSurface)
        {
            Float perLength;
            through.slopes = walkOf(rayCast, Zero<Float>(), perLength).slopesAt(bound.distance * perLength);
            through.enters = dot3(normalOf(through.slopes), rayCast.ray.direction) < Zero<Float>();
        }
        surfaceAt(rayCast, through, intersectionOut);
    }

    SurfaceDifferentials
    WavyForm::differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept
    {
        auto still = hit;
        if (dot3(hit.msSurfaceNormal, top.up) > Upright)
        {
            still.msVertex = onTop(hit.msVertex);
            still.msSurfaceNormal = top.up;
        }
        return body->differentialsAt(rayCast, still);
    }
}
