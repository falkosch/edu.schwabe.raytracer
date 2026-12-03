#include "raytracing/shading/SurfaceLightView.h"
#include "../../stdafx.h"

#include "raytracing/shading/FormLightGeometry.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/sampling.h"

#include <span>

namespace raytracer
{
    namespace
    {
        // the smallest length divided by
        constexpr Float Tiny = 1e-12f;

        // The points a tube's irradiance is the mean of, per part: so many places along it (a whole circle: twice as
        // many), and across it the two that integrate cubic functions exactly (Gauss and Legendre), four across a near
        // one. An end's are the points of a sequence.
        constexpr ASizeT PlacesAlong = 16;
        constexpr Float PlacesAcross[] = {0.21132487f, 0.78867513f};
        constexpr Float NearPlacesAcross[] = {0.125f, 0.375f, 0.625f, 0.875f};
        constexpr ASizeT EndPoints = 32;
        constexpr Float EndEdgeWidth = 0.5f;

        // The edges of the shadow rays' points
        constexpr Float SharpEdgeWidth = 1e-4f;
    }

    SurfaceLightView::SurfaceLightView(
        const LightInfo& light, const Float4& point, const Float4& pointNormal
    ) noexcept
        : projectedSolidAngle(), geometry(&*light.form), fromCenter(zeroW(point - light.position)), view()
    {
        if (const auto* const facets = std::get_if<FacetEmitter>(&geometry->emitter))
        {
            const auto& seen = view.emplace<FacetEmitter::View>(facets->viewFrom(fromCenter, pointNormal));
            projectedSolidAngle = seen.projectedSolidAngle;
            return;
        }
        const auto& tube = std::get<TubeEmitter>(geometry->emitter);
        fromCenter = zeroW(geometry->inverseModel * fromCenter);
        view = tube.viewFrom(fromCenter);

        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Float8::SIZE] = {
            0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f
        };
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
                    const auto along = (Float8(Indices) + Float8(static_cast<Float>(first)))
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
    }

    SurfaceLightView::Samples SurfaceLightView::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        if (const auto* const seen = std::get_if<FacetEmitter::View>(&view))
        {
            const auto& facets = std::get<FacetEmitter>(geometry->emitter);
            const auto samples = facets.sample(*seen, fromCenter, xiX, xiY);
            const auto distances = length(samples.toPoints);
            const auto directions = samples.toPoints / max(distances, Float8(Tiny));
            return {
                directions, facets.depth > Zero<Float>() ? onSurface(directions, distances) : distances,
                samples.solidAngles
            };
        }
        return sampleTube(xiX, xiY, SharpEdgeWidth);
    }

    Float8 SurfaceLightView::onSurface(const Float3x8& directions, const Float8& distances) const noexcept
    {
        // a facet is inside of the part it stands for, or just before it: a part before it ends before the facet
        const auto entries = geometry->distances(fromCenter, directions);
        const auto exits = geometry->exitDistances(fromCenter, directions);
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
            samples.solidAngles * Float8(geometry->volumeScale) * ratios * ratios * ratios
        };
    }

    Float SurfaceLightView::density(const Float4& toPoint) const noexcept
    {
        const auto distance = length3(toPoint);
        if (const auto* const seen = std::get_if<FacetEmitter::View>(&view))
        {
            return std::get<FacetEmitter>(geometry->emitter)
                .density(*seen, fromCenter, toPoint, Float{1e-3f} * max(distance, One<Float>()));
        }
        const auto inForm = zeroW(geometry->inverseModel * toPoint);
        const auto ratio = length3(inForm) / distance;
        return std::get<TubeEmitter>(geometry->emitter)
                   .density(std::get<TubeEmitter::View>(view), fromCenter, inForm)
            / (geometry->volumeScale * ratio * ratio * ratio);
    }
}
