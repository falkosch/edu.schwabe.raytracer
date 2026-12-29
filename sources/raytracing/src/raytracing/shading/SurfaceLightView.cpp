#include "raytracing/shading/SurfaceLightView.h"
#include "../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/FormLightGeometry.h"
#include "raytracing/shading/LightInfo.h"

#include <span>

namespace raytracer
{
    namespace
    {
        // the smallest length divided by
        constexpr auto Tiny = static_cast<Float>(1e-12);

        // The points a tube's irradiance is the mean of, per part: so many places along it (a whole circle: twice as
        // many), and across it the two that integrate cubic functions exactly (Gauss and Legendre), four across a near
        // one. An end's are the points of a sequence.
        constexpr ASizeT PlacesAlong = 16;
        constexpr auto PlacesAcross = floatArray({0.2113248654051871, 0.7886751345948129});
        constexpr auto NearPlacesAcross = floatArray({0.125, 0.375, 0.625, 0.875});
        constexpr ASizeT EndPoints = 32;
        const auto EndEdgeWidth = Half<Float>();

        // The edges of the shadow rays' points
        constexpr auto SharpEdgeWidth = static_cast<Float>(1e-4);
    }

    SurfaceLightView::SurfaceLightView(
        const LightInfo& light, const Float4& point, const Float4& pointNormal
    ) noexcept
        : projectedSolidAngle(), weightedSolidAngle(), estimated(false), geometry(&*light.form),
          fromCenter(zeroW(point - light.position))
    {
        if (const auto* const tree = std::get_if<FacetTreeEmitter>(&geometry->emitter))
        {
            const auto& seen = view.emplace<FacetTreeEmitter::View>(tree->viewFrom(fromCenter, pointNormal));
            // (weighted facets: a weight is at least half of the mean, WeighFacets, so twice the estimate bounds)
            projectedSolidAngle =
                tree->placeWeights.empty() ? tree->irradianceEstimate(seen) : Two<Float>() * tree->irradianceEstimate(seen);
            weightedSolidAngle = projectedSolidAngle;
            estimated = true;
            return;
        }
        if (const auto* const facets = std::get_if<FacetEmitter>(&geometry->emitter))
        {
            const auto& seen = view.emplace<FacetEmitter::View>(facets->viewFrom(fromCenter, pointNormal));
            projectedSolidAngle = seen.projectedSolidAngle;
            weightedSolidAngle = seen.weightedSolidAngle;
            return;
        }
        const auto& tube = std::get<TubeEmitter>(geometry->emitter);
        fromCenter = zeroW(geometry->inverseModel * fromCenter);
        view = tube.viewFrom(fromCenter);

        alignas(YMM_ALIGNMENT) static constexpr auto Indices = floatArray({0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5});
        const auto normal = convert<Float3>(pointNormal);
        const auto& seen = std::get<TubeEmitter::View>(view);
        for (auto index = Zero<ASizeT>(); index < tube.partCount; ++index)
        {
            const auto start = Float8(seen.parts[index].start);
            const auto share = Float8(seen.parts[index].share);
            auto light8 = Zero<Float8>();
            const auto add = [&](const Float8& along, const Float8& across)
            {
                const auto samples = sampleTube(multiplyAdd(along, share, start), across, EndEdgeWidth);
                light8 += max(dot(samples.directions, normal), Zero<Float8>()) * samples.solidAngles;
            };
            auto count = EndPoints;
            if (tube.parts[index].kind == TubeEmitter::PartKind::End)
            {
                const auto offset = sequenceOffset2D(Zero<UInt_32>());
                for (auto first = Zero<ASizeT>(); first < EndPoints; first += Float8::SIZE)
                {
                    Float8 along, around;
                    sequencePoints2D(offset, first, along, around);
                    add(along, around);
                }
            }
            else
            {
                const auto places = tube.partCount == One<ASizeT>() ? Two<ASizeT>() * PlacesAlong : PlacesAlong;
                const auto across = seen.parts[index].isNear ? std::span<const Float>(NearPlacesAcross)
                                                           : std::span<const Float>(PlacesAcross);
                count = places * across.size();
                for (auto first = Zero<ASizeT>(); first < places; first += Float8::SIZE)
                {
                    const auto along = (Float8(Indices.data()) + Float8(static_cast<Float>(first)))
                        * Float8(One<Float>() / static_cast<Float>(places));
                    for (const auto place : across)
                    {
                        add(along, Float8(place));
                    }
                }
            }
            projectedSolidAngle += seen.parts[index].share * horizontalSum(light8) / static_cast<Float>(count);
        }
        // a ring shows a point its near and its far side at most; a sharp end beside the point may count for too much
        projectedSolidAngle = min(projectedSolidAngle, Two<Float>() * Pi<Float>());
        weightedSolidAngle = projectedSolidAngle;
    }

    bool SurfaceLightView::picks() const noexcept
    {
        return estimated;
    }

    SurfaceLightView::Samples
    SurfaceLightView::sample(
        const Float8& xiX, const Float8& xiY, const Float8& xiPick, const ASizeT count
    ) const noexcept
    {
        if (const auto* const seen = std::get_if<FacetTreeEmitter::View>(&view))
        {
            const auto& tree = std::get<FacetTreeEmitter>(geometry->emitter);
            const auto [toPoints, solidAngles] = tree.sample(*seen, xiPick, xiX, xiY, count);
            const auto distances = length(toPoints);
            const auto directions = toPoints / max(distances, Float8(Tiny));
            return {
                directions, tree.depth > Zero<Float>() ? onSurface(directions, distances, count) : distances,
                solidAngles, One<Float8>()
            };
        }
        if (const auto* const seen = std::get_if<FacetEmitter::View>(&view))
        {
            const auto& facets = std::get<FacetEmitter>(geometry->emitter);
            const auto [toPoints, solidAngles, facetWeights] = facets.sample(*seen, fromCenter, xiX, xiY);
            const auto distances = length(toPoints);
            const auto directions = toPoints / max(distances, Float8(Tiny));
            return {
                directions, facets.depth > Zero<Float>() ? onSurface(directions, distances, count) : distances,
                solidAngles, facetWeights
            };
        }
        return sampleTube(xiX, xiY, SharpEdgeWidth);
    }

    Float8 SurfaceLightView::onSurface(
        const Float3x8& directions, const Float8& distances, const ASizeT count
    ) const noexcept
    {
        // a facet is inside of the part it stands for, or just before it: a part before it ends before the facet
        const auto entries = geometry->distances(fromCenter, directions, count);
        const auto exits = geometry->exitDistances(fromCenter, directions, count);
        return select((entries < Infinity<Float8>()) & (distances <= exits), entries, distances);
    }

    SurfaceLightView::Samples
    SurfaceLightView::sampleTube(const Float8& xiX, const Float8& xiY, const Float edgeWidth) const noexcept
    {
        // A solid angle around a direction scales with the volume and with the cube of the distance the direction's
        // length takes off (the cone's height over its base)
        const auto samples =
            std::get<TubeEmitter>(geometry->emitter).sample(std::get<TubeEmitter::View>(view), xiX, xiY, edgeWidth);
        const auto toPoints = samples.toPoints * geometry->transposedModel;
        const auto distances = max(length(toPoints), Float8(Tiny));
        const auto ratios = length(samples.toPoints) / distances;
        return {
            toPoints / distances, distances,
            samples.solidAngles * Float8(geometry->volumeScale) * ratios * ratios * ratios, One<Float8>()
        };
    }

    Float SurfaceLightView::density(const Float4& toPoint) const noexcept
    {
        const auto distance = length3(toPoint);
        if (const auto* const seen = std::get_if<FacetTreeEmitter::View>(&view))
        {
            return std::get<FacetTreeEmitter>(geometry->emitter)
                .density(*seen, toPoint, static_cast<Float>(1e-3) * max(distance, One<Float>()));
        }
        if (const auto* const seen = std::get_if<FacetEmitter::View>(&view))
        {
            return std::get<FacetEmitter>(geometry->emitter)
                .density(*seen, fromCenter, toPoint, static_cast<Float>(1e-3) * max(distance, One<Float>()));
        }
        const auto inForm = zeroW(geometry->inverseModel * toPoint);
        const auto ratio = length3(inForm) / distance;
        return std::get<TubeEmitter>(geometry->emitter)
                   .density(std::get<TubeEmitter::View>(view), fromCenter, inForm)
            / (geometry->volumeScale * ratio * ratio * ratio);
    }
}
