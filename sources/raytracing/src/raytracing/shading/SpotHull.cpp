#include "raytracing/shading/SpotHull.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpotLightGeometry.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;
        static_assert(SpotHull::DiscCorners % Lanes == 0);

        // How far a bounce's next way must reach to count, per the luminaire's size: the wall it leaves doesn't
        constexpr auto StepOff = static_cast<Float>(1e-5);

        // An outline in the spot's frame: a rectangle's 4 corners or a disc's DiscCorners on its circle, counterclockwise
        // about the axis, at center + u * alongU + v * alongV (8 corners at a time)
        [[nodiscard]] std::vector<Float4, AlignedAllocator<Float4>> outline(
            const SpotShape shape, const Float4& halfSize, const Float4& center, const Float4& alongU,
            const Float4& alongV
        )
        {
            std::vector<Float4, AlignedAllocator<Float4>> corners;
            if (shape == SpotShape::Rectangle)
            {
                for (const auto& signs :
                     {Float4(NegativeOne<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()),
                      Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()),
                      Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()),
                      Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())})
                {
                    const auto at = halfSize * signs;
                    corners.push_back(multiplyAdd(alongU, xxxx(at), multiplyAdd(alongV, yyyy(at), center)));
                }
                return corners;
            }
            alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
            const auto step = Float8(Two<Float>() * Pi<Float>() / static_cast<Float>(SpotHull::DiscCorners));
            const auto radius = Float8(x(halfSize));
            for (auto first = Zero<ASizeT>(); first < SpotHull::DiscCorners; first += Lanes)
            {
                Float8 sines, cosines;
                sincos((Float8(Indices) + Float8(static_cast<Float>(first))) * step, sines, cosines);
                const auto points = multiplyAdd(
                    Float3x8(convert<Float3>(alongU)), cosines * radius,
                    multiplyAdd(Float3x8(convert<Float3>(alongV)), sines * radius, Float3x8(convert<Float3>(center)))
                );
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    corners.push_back(convert<Float4>(aos(points, lane)));
                }
            }
            return corners;
        }
    }

    SpotHull::SpotHull(const SpotLightGeometry& spot)
        : shutterNormal(spot.frameCoordinates(spot.shutterNormal())), emitterHalfSize(spot.emitterHalfSize),
          length(spot.length), emitterShape(spot.emitterShape), cone(), emitterRadius(), slope(), scale()
    {
        assert(!spot.pointEmitter());
        const auto sides = Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
        const auto shutterHalf =
            select(spot.shutterShape == SpotShape::Disc, xxxx(spot.shutterHalfSize), spot.shutterHalfSize) * sides;
        const auto emitterHalf =
            select(spot.emitterShape == SpotShape::Disc, xxxx(spot.emitterHalfSize), spot.emitterHalfSize) * sides;
        scale = spot.length + max(max(shutterHalf, emitterHalf));
        cone = spot.emitterShape == SpotShape::Disc && spot.shutterShape == SpotShape::Disc && !spot.tilted();
        if (cone)
        {
            emitterRadius = x(spot.emitterHalfSize);
            slope = spot.length > Zero<Float>() ? (x(spot.shutterHalfSize) - emitterRadius) / spot.length : Zero<Float>();
            return;
        }

        // The outlines in the spot's frame: the emitter's across the axis length behind the shutter's center, the
        // shutter's along its own sides
        const auto emitter = outline(
            spot.emitterShape, spot.emitterHalfSize, Float4(Zero<Float>(), Zero<Float>(), -spot.length, Zero<Float>()),
            OneX<Float4>(), OneY<Float4>()
        );
        const auto shutter = outline(
            spot.shutterShape, spot.shutterHalfSize, Zero<Float4>(), spot.frameCoordinates(spot.shutterTangentU()),
            spot.frameCoordinates(spot.shutterTangentV())
        );
        const auto inside = Float4(Zero<Float>(), Zero<Float>(), -Half<Float>() * spot.length, Zero<Float>());
        // each edge of one outline with the other's point farthest out across it (along the edge's outward normal in
        // the plane across the axis), the planes facing out of the hull
        const auto addPlanes = [&](const auto& edges, const auto& others)
        {
            for (auto index = Zero<ASizeT>(); index < edges.size(); ++index)
            {
                const auto& from = edges[index];
                const auto& to = edges[(index + 1) % edges.size()];
                const auto across = swizzle<1, 0, 2, 3>(to - from) * Float4(One<Float>(), NegativeOne<Float>(),
                                                                             Zero<Float>(), Zero<Float>());
                auto farthest = others.front();
                auto reach = dot3(across, farthest);
                for (const auto& other : others)
                {
                    const auto otherReach = dot3(across, other);
                    farthest = select(otherReach > reach, other, farthest);
                    reach = std::max(reach, otherReach);
                }
                auto normal = cross3(to - from, farthest - from);
                const auto normalLength = length3(normal);
                if (!(normalLength > static_cast<Float>(1e-12) * scale * scale))
                {
                    continue;
                }
                normal = normal / normalLength;
                normal = select(dot3(normal, inside - from) > Zero<Float>(), -normal, normal);
                planes.push_back(blend<false, false, false, true>(normal, dot3v(normal, from)));
            }
        };
        addPlanes(emitter, shutter);
        addPlanes(shutter, emitter);
    }

    SpotHull::Paths SpotHull::trace(Float3x8 origins, Float3x8 directions, const ASizeT maxBounces) const noexcept
    {
        auto paths = Paths{Zero<UInt_32>(), Zero<Float8>(), Zero<Float8>(), Zero<Float8>()};
        const auto shutterNormal3 = convert<Float3>(shutterNormal);
        const auto step = Float8(StepOff * scale);
        const auto emitterDepth = Float8(-length);
        const auto emitterDisc = emitterShape == SpotShape::Disc;
        const auto emitterU = Float8(x(emitterHalfSize));
        const auto emitterV = Float8(emitterDisc ? x(emitterHalfSize) : y(emitterHalfSize));
        auto active = Zero<Float8>() <= Zero<Float8>();
        for (auto bounce = Zero<ASizeT>();; ++bounce)
        {
            // the emitter's plane for rays going down, the shutter's for rays going out through it
            const auto toEmitter = select(
                directions.soaZ < Zero<Float8>(), (emitterDepth - origins.soaZ) / directions.soaZ, Infinity<Float8>()
            );
            const auto outward = dot(directions, shutterNormal3);
            const auto toShutter =
                select(outward > Zero<Float8>(), -dot(origins, shutterNormal3) / outward, Infinity<Float8>());

            // the nearest wall ahead and its outward normal there
            auto toWall = Infinity<Float8>();
            Float3x8 wallNormals{};
            if (cone)
            {
                // |xy + t d_xy| = a + slope d_z t, a = the walls' radius at the origin's depth: the quadratic's stable
                // roots on the cone's own nappe (a positive radius there)
                const auto slopes = Float8(slope);
                const auto radii = multiplyAdd(slopes, origins.soaZ + Float8(length), Float8(emitterRadius));
                const auto a = multiplyAdd(directions.soaX, directions.soaX, directions.soaY * directions.soaY)
                    - sqr(slopes * directions.soaZ);
                const auto b = Two<Float8>()
                    * (multiplyAdd(origins.soaX, directions.soaX, origins.soaY * directions.soaY)
                       - radii * slopes * directions.soaZ);
                const auto c = multiplyAdd(origins.soaX, origins.soaX, origins.soaY * origins.soaY) - radii * radii;
                const auto discriminants = b * b - Float8(static_cast<Float>(4)) * a * c;
                const auto roots = vectorization::sqrt(max(discriminants, Zero<Float8>()));
                const auto q = Float8(-Half<Float>()) * select(b < Zero<Float8>(), b - roots, b + roots);
                const auto first = q / a;
                const auto second = c / q;
                const auto onNappe = [&](const Float8& t)
                {
                    return (t > step) & (multiplyAdd(slopes * directions.soaZ, t, radii) > Zero<Float8>())
                        & (discriminants >= Zero<Float8>());
                };
                toWall = min(
                    select(onNappe(first), first, Infinity<Float8>()), select(onNappe(second), second, Infinity<Float8>())
                );
                const auto hits = multiplyAdd(directions, toWall, origins);
                const auto hitRadii = multiplyAdd(slopes, hits.soaZ + Float8(length), Float8(emitterRadius));
                wallNormals = normalize(Float3x8(hits.soaX, hits.soaY, -slopes * hitRadii));
            }
            else
            {
                // the planes ahead that the rays leave through (Haines): the nearest. The distances stay fractions (gap
                // per approach, compared crosswise), divided once at the end, the plane's components broadcast from
                // memory: a loft has a plane per corner of its discs.
                const auto* const components = reinterpret_cast<const Float*>(planes.data());
                auto nearestGaps = One<Float8>();
                auto nearestApproaches = Zero<Float8>();
                auto nearestPlanes = Zero<Float8>();
                for (auto plane = Zero<ASizeT>(); plane < planes.size(); ++plane)
                {
                    const auto* const at = components + plane * Float4::SIZE;
                    const auto normalX = Float8(at[0]);
                    const auto normalY = Float8(at[1]);
                    const auto normalZ = Float8(at[2]);
                    const auto approaches = multiplyAdd(
                        directions.soaX, normalX, multiplyAdd(directions.soaY, normalY, directions.soaZ * normalZ)
                    );
                    const auto gaps = negativeMultiplyAdd(
                        origins.soaX, normalX,
                        negativeMultiplyAdd(
                            origins.soaY, normalY, negativeMultiplyAdd(origins.soaZ, normalZ, Float8(at[3]))
                        )
                    );
                    const auto nearer = (approaches > Zero<Float8>()) & (gaps > step * approaches)
                        & (gaps * nearestApproaches < nearestGaps * approaches);
                    nearestGaps = select(nearer, gaps, nearestGaps);
                    nearestApproaches = select(nearer, approaches, nearestApproaches);
                    nearestPlanes = select(nearer, Float8(static_cast<Float>(plane)), nearestPlanes);
                }
                toWall = select(
                    nearestApproaches > Zero<Float8>(), nearestGaps / nearestApproaches, Infinity<Float8>()
                );
                // the nearest planes' normals, gathered by their indices. As selects in the loop above (three per
                // plane) the Spot Reflectors scene took 10.0 s of CPU on one core instead of 9.6
                const auto normalsAt = convert<Int8>(nearestPlanes) << static_cast<Int8::ValueType>(2);
                wallNormals = Float3x8(
                    gather(components, normalsAt), gather(components + 1, normalsAt), gather(components + 2, normalsAt)
                );
            }

            // a ray meeting the emitter's plane first: within the emitter it hits
            const auto atWall = (toWall < toEmitter) & (toWall < toShutter);
            const auto atEmitter = ~atWall & (toEmitter <= toShutter) & (toEmitter < Infinity<Float8>());
            const auto onU = multiplyAdd(directions.soaX, toEmitter, origins.soaX);
            const auto onV = multiplyAdd(directions.soaY, toEmitter, origins.soaY);
            const auto within = emitterDisc
                                    ? multiplyAdd(onU, onU, onV * onV) <= emitterU * emitterU
                                    : (vectorization::abs(onU) <= emitterU) & (vectorization::abs(onV) <= emitterV);
            const auto hits = active & atEmitter & within;
            paths.hits |= static_cast<UInt_32>(isNegative(hits));
            paths.bounces = select(hits, Float8(static_cast<Float>(bounce)), paths.bounces);
            paths.emitterU = select(hits, onU, paths.emitterU);
            paths.emitterV = select(hits, onV, paths.emitterV);

            // the rays meeting a wall bounce on, mirrored there, while bounces remain
            active = active & atWall & (toWall < Infinity<Float8>());
            if (bounce == maxBounces || isNegative(active) == 0)
            {
                return paths;
            }
            origins = multiplyAdd(directions, select(active, toWall, Zero<Float8>()), origins);
            directions = reflect(directions, wallNormals);
        }
    }
}
