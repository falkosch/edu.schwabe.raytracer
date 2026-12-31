#include "raytracing/geometry/SceneIntersection.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // How far above the smooth surface a mirrored ray goes at least (the sine of its angle), and at most the share
        // of the arriving ray's: one that grazes the surface goes on grazing it
        constexpr auto LeastRise = static_cast<Float>(0.01);
        constexpr auto LeastRiseShare = static_cast<Float>(0.9);

        // The cosine to the ray that a normal turned towards it gets
        constexpr auto LeastFacing = static_cast<Float>(1e-3);
    }

    SceneIntersection::SceneIntersection() noexcept
        : object()
    {
    }

    Float4 SceneIntersection::facingAs(const Float4& normal, const Float4& direction) const noexcept
    {
        const auto cosine = dot3v(normal, direction);
        const auto surfaceCosine = dot3v(surfaceNormal, direction);
        // a branch: only the outlines of coarse meshes take it
        if (!anyTrue(cosine * surfaceCosine < Zero<Float4>()))
        {
            return normal;
        }
        const auto least = select(surfaceCosine < Zero<Float4>(), Float4(-LeastFacing), Float4(LeastFacing));
        return normalize3(zeroW(normal - direction * (cosine - least)));
    }

    void SceneIntersection::reflectAlong(const Float4& direction) noexcept
    {
        smoothedNormal = facingAs(smoothedNormal, direction);
        const Float4 NdotI = dotv(smoothedNormal, direction);
        smoothedNdotI = NdotI;
        reflectedDirection = reflect(direction, smoothedNormal, NdotI);
    }

    void SceneIntersection::bend(const Float4& bent, const Float4& direction) noexcept
    {
        const auto normal = smoothedNormal;
        // a branch: bumps smaller than the ray leave the surface as it is
        if (allTrue(zeroW(bent) == zeroW(normal)))
        {
            return;
        }
        // on the side that the ray comes from
        const auto facing = dot3v(normal, direction) < Zero<Float4>();
        const auto smooth = zeroW(select(facing, normal, -normal));
        const auto bump = zeroW(select(facing, bent, -bent));
        const auto mirrored = direction - bump * (Two<Float4>() * dot3v(bump, direction));
        const auto least = min(-dot3v(smooth, direction) * Float4(LeastRiseShare), Float4(LeastRise));
        const auto missing = max(least - dot3v(mirrored, smooth), Zero<Float4>());
        // the normal between the way back and the mirrored ray, raised by what it misses (a select: the ways of the
        // hits at grazing angles, which take it, and the others mix at random)
        const auto raised = normalize3(zeroW(normalize3(mirrored + smooth * missing) - direction));
        const auto shown = select(missing > Zero<Float4>(), raised, bump);
        // (a normal that is no number leaves the surface smooth)
        const auto valid = dot3v(shown, direction) < Zero<Float4>();
        smoothedNormal = select(valid, zeroW(select(facing, shown, -shown)), normal);
        reflectAlong(direction);
    }
}
