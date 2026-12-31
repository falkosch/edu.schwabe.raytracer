#include "raytracing/shading/fog/LightFluence.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Form.h"
#include "raytracing/shading/BoxLightFaces.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/LightSurface.h"
#include "raytracing/shading/SphereLightCap.h"
#include "raytracing/shading/SpotHullWays.h"
#include "raytracing/shading/SpotLightPatch.h"
#include "raytracing/shading/SurfaceLightView.h"

#include <shading/tangent_frame.h>

#include <limits>

namespace raytracer
{
    namespace
    {
        // 8 points of a light seen from the point in the air: the unit directions to them, where their shadow rays end,
        // what they bring (the light's fluence is their mean), their colours and bounces
        struct Candidates
        {
            Float3x8 directions;
            Float8 distances;
            Float8 weights;
            Float3x8 colors;
            Float8 bounces;
            bool colored{};
        };

        // The normal of a plane between a point and a box around the light that faces the light: all of the light lies
        // above the horizon of a surface at the point with that normal. axes: the way into the box's space (its rows),
        // in which its middle is `middle` and its half sizes are `halfSizes`; back: the same transposed, which takes
        // the normal out again. From inside the box: towards its middle.
        [[nodiscard]] Float4 towardsBox(
            const Float4& fromCenter, const MFloat4x4& axes, const MFloat4x4& back, const Float4& middle,
            const Float4& halfSizes
        ) noexcept
        {
            const auto inBox = zeroW(axes * zeroW(fromCenter)) - zeroW(middle);
            const auto nearest = clamp(inBox, -halfSizes, halfSizes);
            const auto apart = zeroW(nearest - inBox);
            const auto outside = dot3v(apart, apart) > Zero<Float4>();
            const auto across = select(outside, apart, -inBox);
            const auto normal = zeroW(back * across);
            const auto squared = dot3(normal, normal);
            return squared > Zero<Float>() ? normal / Float4(vectorization::sqrt(squared)) : OneY<Float4>();
        }

        // The box around a form light, in the form's own space
        [[nodiscard]] Float4 towardsForm(const FormLightGeometry& form, const Float4& fromCenter) noexcept
        {
            const auto bounding = form.form->getBounding();
            return towardsBox(
                fromCenter, form.inverseModel, form.transposedInverseModel, center(bounding),
                zeroW(halfLengths(bounding))
            );
        }

        // The light of a disc's, tube's or convex form's outline or of a spot's opening
        void patchCandidates(
            const LightInfo& light, const Float4& point, const Float8& xiX, const Float8& xiY, Candidates& result
        ) noexcept
        {
            const auto fromCenter = zeroW(point - light.position);
            const auto* const spot = light.isSpot() ? &*light.spot : nullptr;
            auto normal = OneY<Float4>();
            if (spot)
            {
                normal = -spot->shutterNormal();
            }
            else if (light.isForm())
            {
                normal = towardsForm(*light.form, fromCenter);
            }
            else
            {
                // the shape's sides and its axis: a tube's halfLength lies along the axis, a flat one's across it
                const auto& shape = *light.shape;
                const auto axes = MFloat4x4(shape.tangentU, shape.tangentV, shape.axis, OneW<Float4>());
                const auto tube = shape.kind == ShapeLightKind::Tube;
                const auto acrossV = shape.kind == ShapeLightKind::Disc || tube ? shape.radius : shape.halfLength;
                normal = towardsBox(
                    fromCenter, axes, transpose(axes), Zero<Float4>(),
                    Float4(shape.radius, acrossV, tube ? shape.halfLength : Zero<Float>(), Zero<Float>())
                );
            }
            const SpotLightPatch patch(light, point, normal);
            if (!(patch.totalArea > Zero<Float>()))
            {
                return;
            }
            const auto toPoints = patch.samplePoints(xiX, xiY, result.bounces);
            const auto distancesSquared = dot(toPoints, toPoints);
            result.directions = toPoints / vectorization::sqrt(distancesSquared);
            result.distances = patch.shutterDistances(result.directions);
            const auto cosines = -dot(result.directions, convert<Float3>(patch.normal));
            result.weights = max(cosines, Zero<Float8>()) / distancesSquared * Float8(patch.totalArea);
            if (spot)
            {
                const auto [peaks, colors] =
                    spot->goboAlong(toPoints + Float3x8(convert<Float3>(fromCenter)), result.directions);
                result.weights *= spot->transmission(-result.directions) * peaks;
                result.colors = colors;
                result.colored = spot->hasColoredGobo();
            }
            else if (light.isPhotometric())
            {
                result.weights *= light.photometric->radianceFactors(-result.directions);
            }
        }

        // The light of a mirrored hull's bounces, traced back through the opening
        void hullCandidates(
            const LightInfo& light, const Float4& point, const Float8& xiX, const Float8& xiY, Candidates& result
        ) noexcept
        {
            const auto& spot = *light.spot;
            const auto fromShutter = zeroW(point - light.position);
            const auto normal = spot.shutterNormal();
            const auto height = dot3v(fromShutter, normal);
            if (!anyTrue(height > Zero<Float4>()))
            {
                return;
            }
            const auto ways = SpotHullWays::trace(
                spot, fromShutter, -normal, xiX, xiY, spot.untracedBounces() + One<ASizeT>()
            );
            if (ways.hits == Zero<UInt_32>())
            {
                return;
            }
            result.directions = ways.directions;
            result.distances = vectorization::sqrt(ways.distancesSquared);
            const auto weights =
                ways.openingCosines / ways.distancesSquared * ways.transmissions * Float8(spot.shutterArea());
            // (the ways are traced and tested lane by lane: their hits are bits)
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                result.weights[lane] =
                    ((ways.hits >> lane) & One<UInt_32>()) != Zero<UInt_32>() ? weights[lane] : Zero<Float>();
            }
            result.bounces = ways.bounces;
            result.colors = ways.goboColors;
            result.colored = spot.hasColoredGobo();
        }

        // One of a box light's faces, a tube's and a flat-sided form's facets, a sphere's cap: by points of the surface
        void surfaceCandidates(
            const LightInfo& light, const Float4& point, const Float8& xiX, const Float8& xiY, const Float8& xiPick,
            Candidates& result
        ) noexcept
        {
            const auto fromCenter = zeroW(point - light.position);
            if (light.isForm())
            {
                const SurfaceLightView view(light, point, towardsForm(*light.form, fromCenter));
                const auto samples = view.sample(xiX, xiY, xiPick);
                result.directions = samples.directions;
                result.distances = samples.distances;
                result.weights = samples.solidAngles;
                return;
            }
            if (light.isBox())
            {
                const auto axes = transpose(light.orientation);
                const BoxLightFaces faces(
                    light, point,
                    towardsBox(fromCenter, axes, light.orientation, Zero<Float4>(), zeroW(light.halfExtents))
                );
                if (faces.faceCount == Zero<ASizeT>())
                {
                    return;
                }
                Float3x8 normals;
                const auto toPoints = faces.samplePoints(xiX, xiY, normals);
                const auto distancesSquared = dot(toPoints, toPoints);
                result.distances = vectorization::sqrt(distancesSquared);
                result.directions = toPoints / result.distances;
                result.weights = max(-dot(normals, result.directions), Zero<Float8>()) / distancesSquared
                    * Float8(faces.area);
                return;
            }
            // from inside a sphere light, there is no cap to see
            if (dot3(fromCenter, fromCenter) <= sqr(light.radius))
            {
                return;
            }
            const SphereLightCap cap(light, point);
            const auto toPoints = cap.samplePoints(xiX, xiY);
            const auto densities = cap.solidAnglePdf(toPoints);
            result.distances = vectorization::sqrt(dot(toPoints, toPoints));
            result.directions = toPoints / result.distances;
            const auto seen = densities > Zero<Float8>();
            // (the radiance per the light's intensity: over the sphere's cross section)
            result.weights = select(
                seen,
                Float8(ReciprocalPi<Float>() / sqr(light.radius)) / select(seen, densities, One<Float8>()),
                Zero<Float8>()
            );
        }

        // The image on a light's surface: its factor at the points
        void addImage(const LightInfo& light, const Float4& point, Candidates& result) noexcept
        {
            if (!light.surface)
            {
                return;
            }
            const auto factors = light.surface->factorsAt(
                light,
                multiplyAdd(result.directions, result.distances, Float3x8(convert<Float3>(point - light.position))),
                -result.directions, static_cast<UInt_32>(isNegative(result.weights > Zero<Float8>()))
            );
            result.weights *= factors.peaks;
            result.colors = factors.colors;
            result.colored = light.surface->isColored();
        }

        // A light from one point (or one direction): no candidates to pick from
        [[nodiscard]] LightFluence pointFluence(const LightInfo& light, const Float4& point) noexcept
        {
            LightFluence fluence;
            if (light.isSpot())
            {
                const auto [direction, distance, shadowDistance, factor, goboColor] =
                    light.spot->pointEmitterIncidence(zeroW(point - light.position));
                fluence.direction = direction;
                fluence.distance = shadowDistance;
                fluence.factor = factor;
                fluence.color = goboColor;
                fluence.colored = light.spot->hasColoredGobo();
                return fluence;
            }
            const auto toLight = zeroW(light.position - point);
            const auto distanceSquared = dot3(toLight, toLight);
            if (!(distanceSquared > Zero<Float>()))
            {
                return fluence;
            }
            fluence.distance = vectorization::sqrt(distanceSquared);
            fluence.direction = toLight / Float4(fluence.distance);
            fluence.factor = One<Float>() / distanceSquared;
            if (light.isPhotometric())
            {
                fluence.factor *= light.photometric->factor(-fluence.direction);
            }
            return fluence;
        }

        // A direction to a directional light's disc, evenly in its cone: its emittance is the irradiance across it
        [[nodiscard]] LightFluence
        distantFluence(const LightInfo& light, const Float4& point, const Float4& xi) noexcept
        {
            LightFluence fluence;
            fluence.direction = light.direction;
            fluence.distance = std::numeric_limits<Float>::max();
            fluence.factor = light.shade ? light.shade->at(point) : One<Float>();
            if (light.angularRadius() > Zero<Float>())
            {
                const auto cosine = One<Float>() - x(xi) * (One<Float>() - light.angularRadiusCosine());
                const auto sine = vectorization::sqrt(max(One<Float>() - sqr(cosine), Zero<Float>()));
                Float4 sines, cosines;
                sincos(yyyy(xi) * Float4(Two<Float>() * Pi<Float>()), sines, cosines);
                const auto around = Float4(sine) * blend<false, true, false, false>(cosines, sines);
                fluence.direction =
                    blend<false, false, true, true>(around, zeroW(Float4(cosine))) * tangentFrame(light.direction);
            }
            return fluence;
        }
    }

    LightFluence LightFluence::sample(
        const LightInfo& light, const bool traced, const Float4& point, const Float8& xiX, const Float8& xiY,
        const Float8& xiPick, const Float pick
    ) noexcept
    {
        if (light.isDirectional())
        {
            return distantFluence(light, point, Float4(x1(xiX), x1(xiY), Zero<Float>(), Zero<Float>()));
        }
        const auto areaSpot = light.isSpot() && !light.spot->pointEmitter();
        if (!areaSpot && !light.isShape() && !light.isForm() && !light.isBox() && !(light.radius > Zero<Float>()))
        {
            return pointFluence(light, point);
        }

        Candidates candidates;
        if (traced)
        {
            hullCandidates(light, point, xiX, xiY, candidates);
        }
        else
        {
            if (areaSpot || light.isShape() || (light.isForm() && light.form->convex()))
            {
                patchCandidates(light, point, xiX, xiY, candidates);
            }
            else
            {
                surfaceCandidates(light, point, xiX, xiY, xiPick, candidates);
            }
            addImage(light, point, candidates);
        }

        // one of them by what they bring; a weight that is no number counts as none
        const auto weights = select(candidates.weights > Zero<Float8>(), candidates.weights, Zero<Float8>());
        const auto sum = horizontalSum(weights);
        LightFluence fluence;
        if (!(sum > Zero<Float>()) || !(sum < std::numeric_limits<Float>::infinity()))
        {
            return fluence;
        }
        auto left = pick * sum;
        auto picked = argmax(weights);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
        {
            if (weights[lane] > Zero<Float>() && left < weights[lane])
            {
                picked = lane;
                break;
            }
            left -= weights[lane];
        }
        fluence.direction = convert<Float4>(aos(candidates.directions, picked));
        fluence.distance = candidates.distances[picked];
        fluence.factor = sum / static_cast<Float>(Float8::SIZE);
        fluence.color = convert<Float4>(aos(candidates.colors, picked));
        fluence.colored = candidates.colored;
        fluence.bounces = static_cast<ASizeT>(candidates.bounces[picked]);
        return fluence;
    }
}
