#include "raytracing/shading/fog/FogLight.h"
#include "../../../stdafx.h"

#include "raytracing/shading/EnvironmentPortals.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/spectral/spectrum.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace raytracer
{
    namespace
    {
        // The area of a convex solid seen from a direction per its surface, on average over the directions (Cauchy)
        constexpr auto SeenShare = static_cast<Float>(0.25);

        // The least share of a shutter's size that a lens leaves of it in the emitter's plane, seen from far away: for
        // a parallel beam the light comes from a thousand lengths behind the shutter
        constexpr auto LeastImage = static_cast<Float>(1e-3);

        // How far a disc's light may reach beyond it: the lights' polygons have its area, their corners lie outside it
        constexpr auto PolygonReach = static_cast<Float>(1.004);

        // The outer slope taken for a lens in a tilted shutter, whose cone isn't worked out: nearly all in front of it
        constexpr auto WideSlope = static_cast<Float>(50);

        // The radius of a circle around an outline of the half sizes (x, y)
        [[nodiscard]] Float outerRadius(const SpotShape shape, const Float4& halfSize) noexcept
        {
            return shape == SpotShape::Disc
                ? x(halfSize) * PolygonReach
                : vectorization::sqrt(sqr(x(halfSize)) + sqr(y(halfSize)));
        }

        // The spot's direct light: the cone from its shutter
        void addSpot(const LightInfo& light, FogLight fogLight, std::vector<FogLight>& lights)
        {
            const auto& spot = *light.spot;
            const auto shutter = outerRadius(spot.shutterShape, spot.shutterHalfSize);
            const auto emitter = spot.pointEmitter() ? Zero<Float>()
                                                     : outerRadius(spot.emitterShape, spot.emitterHalfSize);
            if (!(shutter > Zero<Float>()) || !(spot.length > Zero<Float>()))
            {
                return;
            }
            // The rays from the emitter's edge through the shutter's: their slopes, those through a lens bent by it. A
            // tilted shutter's points lie nearer to the emitter by up to its radius times the tilt's sine
            const auto tiltCosine = dot3(spot.shutterNormal(), spot.axis);
            const auto reach = spot.tilted()
                ? shutter * vectorization::sqrt(max(One<Float>() - sqr(tiltCosine), Zero<Float>()))
                : Zero<Float>();
            const auto depth = std::max(spot.length - reach, spot.length * static_cast<Float>(1e-3));
            const auto slope = shutter * vectorization::abs(One<Float>() / depth - spot.lensPower);
            const auto softness = emitter / depth;

            fogLight.frontOnly = true;
            fogLight.opening = light.position;
            fogLight.axis = spot.axis;
            fogLight.start = -reach;
            fogLight.cone = !spot.mirrorImages() || !spot.hasReflector();
            fogLight.coneRadius = shutter;
            const auto wide = spot.tilted() && spot.hasLens();
            fogLight.coneSlope = wide ? WideSlope : slope + softness;
            fogLight.coreSlope = wide ? WideSlope : slope - softness;
            if (spot.honeycombSlope > Zero<Float>() && !spot.tilted())
            {
                // A honeycomb's square cells let nothing pass beyond their cut-off slope along either side, and ever
                // less up to it: the light falls off from the axis on
                const auto cutOff = std::numbers::sqrt2_v<Float> / spot.honeycombSlope;
                if (cutOff < fogLight.coneSlope)
                {
                    fogLight.coneSlope = cutOff;
                    fogLight.coreSlope = std::min(fogLight.coreSlope, Zero<Float>());
                }
            }

            // Along the axis, near the shutter, the light is the emitter's solid angle from there. Far away it is that
            // of the emitter's image in the shutter (through a lens its size per the share that the lens leaves of the
            // shutter's in the emitter's plane), or the shutter's own where the image fills it
            const auto image = std::max(vectorization::abs(One<Float>() - spot.length * spot.lensPower), LeastImage);
            const auto shutterArea = spot.shutterArea();
            const auto emitterArea = spot.pointEmitter() ? One<Float>() : spot.emitterArea();
            const auto glow = spot.hasReflector() ? max3(spot.hullReflectance) : Zero<Float>();
            if (glow > Zero<Float>() && spot.mirrorImages())
            {
                // the emitter and its images in the walls: at most they fill the opening
                fogLight.center = light.position;
                fogLight.sizeSquared = sqr(shutter);
                fogLight.power = Half<Float>() * std::min(emitterArea * (One<Float>() + glow), shutterArea);
            }
            else if (!spot.pointEmitter() && emitterArea > shutterArea * sqr(image))
            {
                fogLight.center = light.position;
                fogLight.sizeSquared = shutterArea * sqr(spot.length) / emitterArea;
                fogLight.power = shutterArea;
            }
            else
            {
                fogLight.center = light.position - spot.axis * Float4(spot.length / image);
                fogLight.power = emitterArea / sqr(image);
            }
            if (fogLight.power > Zero<Float>())
            {
                lights.push_back(fogLight);
            }

            if (!(glow > Zero<Float>()))
            {
                return;
            }
            // What the hull's mirror sends out after its bounces: in front of the shutter, at most as if it glowed
            // whole. After those that come as mirror images only what these leave of the emitter's light
            fogLight.traced = true;
            fogLight.cone = false;
            fogLight.center = light.position;
            fogLight.sizeSquared = sqr(shutter);
            fogLight.power = Half<Float>() * (spot.mirrorImages()
                ? std::min(emitterArea * sqr(sqr(glow)), shutterArea)
                : shutterArea * glow);
            if (fogLight.power > Zero<Float>())
            {
                lights.push_back(fogLight);
            }
        }

        // The light, the scene's index-th, as if it emitted 1: none, one or two of them
        void addUnit(const LightInfo& light, const ASizeT index, std::vector<FogLight>& lights)
        {
            FogLight fogLight;
            fogLight.index = index;
            fogLight.photometric = light.isPhotometric();
            fogLight.center = light.position;
            if (light.isSpot())
            {
                addSpot(light, fogLight, lights);
                return;
            }
            if (light.isDirectional())
            {
                fogLight.distant = true;
                fogLight.axis = light.direction;
                fogLight.spread = light.angularRadius() > Zero<Float>()
                    ? vectorization::sqrt(One<Float>() / sqr(light.angularRadiusCosine()) - One<Float>())
                    : Zero<Float>();
                fogLight.power = One<Float>();
            }
            else if (light.isForm())
            {
                fogLight.sizeSquared = sqr(Half<Float>() * light.form->boundingRadius);
                fogLight.power = SeenShare * light.form->emittingArea;
                fogLight.parts = light.form->parts;
            }
            else if (light.isShape())
            {
                const auto& shape = *light.shape;
                const auto tube = shape.kind == ShapeLightKind::Tube;
                fogLight.sizeSquared = sqr(Half<Float>() * shape.boundingRadius());
                fogLight.power = (tube || shape.twoSided ? SeenShare : Half<Float>()) * shape.emittingArea();
                fogLight.frontOnly = !tube && !shape.twoSided;
                const auto isDisc = shape.kind == ShapeLightKind::Disc;
                fogLight.parts = LightParts::along(
                    shape.tangentU * Float4(shape.radius),
                    shape.tangentV * Float4(tube || isDisc ? shape.radius : shape.halfLength),
                    shape.axis * Float4(tube ? shape.halfLength : Zero<Float>())
                );
                fogLight.opening = light.position;
                fogLight.axis = shape.axis;
            }
            else if (light.isBox())
            {
                // the glowing faces' areas: 4 times the product of the two half sizes across each axis
                const auto& half = light.halfExtents;
                const auto areas = yzxw(half) * zxyw(half) * Float4(static_cast<Float>(4));
                auto area = Zero<Float>();
                auto faces = Zero<ASizeT>();
                for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
                {
                    for (const auto positive : {false, true})
                    {
                        if ((light.emittingFaces & LightInfo::faceBit(axis, positive)) != 0u
                            && areas[axis] > Zero<Float>())
                        {
                            area += areas[axis];
                            ++faces;
                            // one glowing face lights only what lies before it
                            const auto axes = transpose(light.orientation);
                            const Float4 directions[3] = {axes.row0, axes.row1, axes.row2};
                            fogLight.axis = positive ? directions[axis] : -directions[axis];
                            fogLight.opening = light.position + fogLight.axis * Float4(half[axis]);
                        }
                    }
                }
                fogLight.frontOnly = faces == One<ASizeT>();
                const auto sides = transpose(light.orientation);
                fogLight.parts = LightParts::along(
                    sides.row0 * xxxx(half), sides.row1 * yyyy(half), sides.row2 * zzzz(half)
                );
                fogLight.sizeSquared = Half<Float>() * Half<Float>() * dot3(half, half);
                fogLight.power = (fogLight.frontOnly ? Half<Float>() : SeenShare) * area;
            }
            else
            {
                // a point light, or a sphere of its intensity
                fogLight.sizeSquared = Half<Float>() * sqr(light.radius);
                fogLight.power = One<Float>();
            }
            if (fogLight.power > Zero<Float>())
            {
                lights.push_back(fogLight);
            }
        }
    }

    bool FogLight::isEstimated() const noexcept
    {
        return isGuessed() && !frontOnly && !photometric && parts.count <= One<ASizeT>();
    }

    bool FogLight::isGuessed() const noexcept
    {
        return !distant && !environment && !cone && !traced;
    }

    void FogLight::addUnits(const LightInfo& light, const ASizeT index, std::vector<FogLight>& lights)
    {
        addUnit(light, index, lights);
    }

    void FogLight::add(
        const LightInfo& light, const ASizeT index, const spectral::Spectrum& emittance,
        const spectral::Spectrum& reference, std::vector<FogLight>& lights
    )
    {
        const auto emitted = horizontalSum(emittance.data);
        const auto referenceEmitted = horizontalSum(reference.data);
        if (!(std::max(emitted, referenceEmitted) > Zero<Float>()) || !(light.intensity > Zero<Float>()))
        {
            return;
        }
        const auto before = lights.size();
        addUnit(light, index, lights);
        for (auto added = before; added < lights.size(); ++added)
        {
            lights[added].brightness = lights[added].power * referenceEmitted;
            lights[added].power *= emitted;
        }
    }

    bool FogLight::clip(const Ray& ray, Float& from, Float& to) const noexcept
    {
        if (!frontOnly)
        {
            return to > from;
        }
        // the height over the opening along the ray, at least start
        const auto fromOpening = zeroW(ray.origin - opening);
        const auto height = dot3(fromOpening, axis);
        const auto rise = dot3(ray.direction, axis);
        const auto toStart = start - height;
        if (rise > Zero<Float>())
        {
            from = std::max(from, toStart / rise);
        }
        else if (rise < Zero<Float>())
        {
            to = std::min(to, toStart / rise);
        }
        else if (toStart > Zero<Float>())
        {
            return false;
        }
        if (!(to > from) || !cone)
        {
            return to > from;
        }

        // Where the squared distance from the axis is at most the squared radius there: a quadratic in the distance
        // from the point of the ray that is nearest to the opening. In front of the start the radius is positive, so of
        // the two cones that the quadratic knows only this one is left
        const auto shift = -dot3(fromOpening, ray.direction);
        const auto closest = fromOpening + ray.direction * Float4(shift);
        const auto closestHeight = height + rise * shift;
        const auto radius = coneRadius + coneSlope * (closestHeight - start);
        const auto widens = coneSlope * rise;
        const auto a = One<Float>() - sqr(rise) - sqr(widens);
        const auto b = -closestHeight * rise - radius * widens;
        const auto c = dot3(closest, closest) - sqr(closestHeight) - sqr(radius);
        const auto discriminant = sqr(b) - a * c;
        // the ray runs steeper than the cone's side: in it from one crossing on (or up to one)
        const auto steep = a <= Zero<Float>();
        if (discriminant < Zero<Float>())
        {
            return steep;
        }
        // the roots without cancellation: q / a and c / q
        const auto root = vectorization::sqrt(discriminant);
        const auto q = -(b + std::copysign(root, b));
        const auto beyond = std::numeric_limits<Float>::max();
        auto first = a != Zero<Float>() ? q / a : std::copysign(beyond, -q);
        auto second = q != Zero<Float>() ? c / q : Zero<Float>();
        if (first > second)
        {
            std::swap(first, second);
        }
        if (!steep)
        {
            from = std::max(from, first + shift);
            to = std::min(to, second + shift);
        }
        else if (rise > Zero<Float>())
        {
            from = std::max(from, second + shift);
        }
        else
        {
            to = std::min(to, first + shift);
        }
        return to > from;
    }

    Float8 FogLight::sharesAt(const Ray& ray, const Float8& distances) const noexcept
    {
        // (branches: the same for all lanes)
        if (environment && portals)
        {
            return portals->seenShares(multiplyAdd(
                Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin))
            ));
        }
        if (!frontOnly)
        {
            return One<Float8>();
        }
        const auto fromOpening = multiplyAdd(
            Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin - opening))
        );
        const auto heights = dot(fromOpening, Float3x8(convert<Float3>(axis)));
        const auto squared = dot(fromOpening, fromOpening);
        const auto least = Float8(std::numeric_limits<Float>::min());
        if (!cone)
        {
            return Two<Float8>() * max(heights, Zero<Float8>()) / sqrt(max(squared, least));
        }
        // from 0 at the cone's side to 1 where the core begins (far out, where the emitter's image is larger than the
        // shutter's, the shutter shows whole), level at both
        const auto along = heights - Float8(start);
        const auto outer = multiplyAdd(along, Float8(coneSlope), Float8(coneRadius));
        const auto inner = abs(multiplyAdd(along, Float8(coreSlope), Float8(coneRadius)));
        const auto radii = sqrt(max(squared - heights * heights, Zero<Float8>()));
        const auto depth = clamp((outer - radii) / max(outer - inner, least), Zero<Float8>(), One<Float8>());
        return depth * depth * negativeMultiplyAdd(Two<Float8>(), depth, Float8(static_cast<Float>(3)));
    }
}
