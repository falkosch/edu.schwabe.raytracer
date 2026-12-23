#include "raytracing/shading/LightSurface.h"
#include "../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = Float8::SIZE;

        // no image: the surface glows plainly
        constexpr auto Plain = LightSurface::MaxImages;

        // the share of a tube's half length and radius within which a point of it lies on a cap
        constexpr auto CapMargin = static_cast<Float>(1e-4);

        const Float4& luminanceWeights() noexcept
        {
            // linear sRGB's luminance
            static const auto weights =
                Float4(static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>());
            return weights;
        }

        // an image's value as it counts: no number as 0, up to most
        [[nodiscard]] Float4 valueOf(const Float4& texel, const Float most) noexcept
        {
            return min(max(zeroW(texel), Zero<Float4>()), Float4(most));
        }
    }

    LightSurface::LightSurface(const Float most, const Float honeycombSlope) noexcept
        : most(most), honeycombSlope(honeycombSlope), images(), scales(), bound(One<Float>()), colored(false)
    {
    }

    void LightSurface::setImage(const ASizeT index, const HDRImage* const image, const Float scale) noexcept
    {
        images[index] = image;
        scales[index] = scale;
        bound = One<Float>();
        colored = false;
        for (auto each = Zero<ASizeT>(); each < MaxImages; ++each)
        {
            if (!images[each])
            {
                continue;
            }
            const auto& texels = *images[each];
            const auto resolution = texels.getResolution();
            auto largest = Zero<Float4>();
            auto differing = Zero<Float4>();
            for (auto texel = Zero<ASizeT>(); texel < x(resolution) * y(resolution); ++texel)
            {
                const auto value = valueOf(texels[texel], most);
                largest = max(largest, value);
                differing = max(differing, abs(value - yzxw(value)));
            }
            bound = max(bound, max3(largest) * scales[each]);
            colored = colored || max3(differing) > Zero<Float>();
        }
    }

    const HDRImage* LightSurface::getImage(const ASizeT index) const noexcept
    {
        return images[index];
    }

    Float LightSurface::getScale(const ASizeT index) const noexcept
    {
        return scales[index];
    }

    bool LightSurface::isColored() const noexcept
    {
        return colored;
    }

    Float LightSurface::radianceBound() const noexcept
    {
        return bound;
    }

    LightSurface::Factors LightSurface::factorsAt(
        const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards
    ) const noexcept
    {
        const auto half = Half<Float8>();
        Float8 u, v;
        // what the honeycomb lets pass
        auto passed = One<Float8>();
        const auto grid = honeycombSlope > Zero<Float>();
        const auto throughGrid = [this](const Float8& along, const Float8& acrossU, const Float8& acrossV)
        {
            const auto cosines = abs(along);
            const auto divisors = max(cosines, Float8(std::numeric_limits<Float>::min()));
            const auto slope = Float8(honeycombSlope);
            const auto through = max(negativeMultiplyAdd(slope, abs(acrossU) / divisors, One<Float8>()), Zero<Float8>())
                * max(negativeMultiplyAdd(slope, abs(acrossV) / divisors, One<Float8>()), Zero<Float8>());
            return select(cosines > Zero<Float8>(), through, Zero<Float8>());
        };
        // the lanes' images: of a box's faces by the bits of the masks, else the first, or none
        auto onX = Zero<UInt_32>();
        auto onY = Zero<UInt_32>();
        auto positive = Zero<UInt_32>();
        auto plain = Zero<UInt_32>();
        auto wrap = TextureWrap::Clamp;
        const auto box = light.isBox();
        if (box)
        {
            // the box's axes are the columns of the orientation; the face is the one whose plane the point lies in
            const auto axes = transpose(light.orientation);
            const auto localX = dot(fromCenter, convert<Float3>(axes.row0));
            const auto localY = dot(fromCenter, convert<Float3>(axes.row1));
            const auto localZ = dot(fromCenter, convert<Float3>(axes.row2));
            const auto halfX = Float8(x(light.halfExtents));
            const auto halfY = Float8(y(light.halfExtents));
            const auto halfZ = Float8(z(light.halfExtents));
            const auto offX = abs(abs(localX) - halfX);
            const auto offY = abs(abs(localY) - halfY);
            const auto offZ = abs(abs(localZ) - halfZ);
            const auto faceX = (offX <= offY) & (offX <= offZ);
            const auto faceY = (offY < offX) & (offY <= offZ);
            const auto tiny = Float8(std::numeric_limits<Float>::min());
            const auto alongX = localX / max(halfX, tiny);
            const auto alongY = localY / max(halfY, tiny);
            const auto alongZ = localZ / max(halfZ, tiny);
            // the face on the point's side; of a rectangle (no extent along the face's axis) the positive one where it
            // emits, else the negative: one image, seen mirrored from the other side as a slide's is
            const auto none = Zero<Float8>();
            const auto side = [&](const Float8& local, const Float halfExtent, const ASizeT axis)
            {
                if (halfExtent > Zero<Float>())
                {
                    return local >= none;
                }
                return (light.emittingFaces & LightInfo::faceBit(axis, true)) != Zero<UInt_32>() ? none == none
                                                                                              : none != none;
            };
            const auto positiveX = side(localX, x(light.halfExtents), 0);
            const auto positiveY = side(localY, y(light.halfExtents), 1);
            const auto positiveZ = side(localZ, z(light.halfExtents), 2);
            // to the right as seen from outside: -z on the face at +x, +x on the one at +z; the top as seen from above
            // with the box's -z up, the bottom from below with its +z up
            u = select(
                faceX, select(positiveX, -alongZ, alongZ), select(faceY, alongX, select(positiveZ, alongX, -alongX))
            );
            v = select(faceY, select(positiveY, -alongZ, alongZ), alongY);
            if (grid)
            {
                // the direction along the face's normal and its two sides
                const auto towardsX = dot(towards, convert<Float3>(axes.row0));
                const auto towardsY = dot(towards, convert<Float3>(axes.row1));
                const auto towardsZ = dot(towards, convert<Float3>(axes.row2));
                passed = throughGrid(
                    select(faceX, towardsX, select(faceY, towardsY, towardsZ)), select(faceX, towardsY, towardsX),
                    select(faceX | faceY, towardsZ, towardsY)
                );
            }
            u = multiplyAdd(u, half, half);
            v = multiplyAdd(v, half, half);
            onX = static_cast<UInt_32>(isNegative(faceX));
            onY = static_cast<UInt_32>(isNegative(faceY));
            positive = static_cast<UInt_32>(
                isNegative((faceX & positiveX) | (faceY & positiveY) | (positiveZ & !(faceX | faceY)))
            );
        }
        else if (light.isShape())
        {
            const auto& shape = *light.shape;
            const auto alongU = dot(fromCenter, convert<Float3>(shape.tangentU));
            const auto alongV = dot(fromCenter, convert<Float3>(shape.tangentV));
            if (shape.kind == ShapeLightKind::Tube)
            {
                const auto axial = dot(fromCenter, convert<Float3>(shape.axis));
                const auto reach = shape.halfLength - CapMargin * (shape.halfLength + shape.radius);
                plain = static_cast<UInt_32>(isNegative(!(abs(axial) < Float8(reach))));
                u = multiplyAdd(atan2(alongU, alongV), Float8(Half<Float>() * ReciprocalPi<Float>()), half);
                v = multiplyAdd(
                    axial, Float8(Half<Float>() / max(shape.halfLength, std::numeric_limits<Float>::min())), half
                );
                wrap = TextureWrap::Repeat;
            }
            else
            {
                const auto perSize = Float8(Half<Float>() / max(shape.radius, std::numeric_limits<Float>::min()));
                u = multiplyAdd(alongU, perSize, half);
                v = multiplyAdd(alongV, perSize, half);
                if (grid)
                {
                    passed = throughGrid(
                        dot(towards, convert<Float3>(shape.axis)), dot(towards, convert<Float3>(shape.tangentU)),
                        dot(towards, convert<Float3>(shape.tangentV))
                    );
                }
            }
        }
        else
        {
            return {One<Float8>(), Float3x8(One<Float3>())};
        }
        // within the image, also for a point that is no number (the maximum takes its second argument then)
        const auto lanesU = min(max(u, Zero<Float8>()), One<Float8>());
        const auto lanesV = min(max(v, Zero<Float8>()), One<Float8>());
        // the image's texels one lane after the other (a gather)
        Float3 texels[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto bit = One<UInt_32>() << lane;
            const auto index = (plain & bit) != Zero<UInt_32>()
                ? Plain
                : box ? (((onX & bit) != Zero<UInt_32>() ? Zero<ASizeT>() : (onY & bit) != Zero<UInt_32>() ? 2 : 4)
                         + ((positive & bit) != Zero<UInt_32>() ? One<ASizeT>() : Zero<ASizeT>()))
                      : Zero<ASizeT>();
            const auto* const image = index < MaxImages ? images[index] : nullptr;
            texels[lane] = image
                ? convert<Float3>(
                    valueOf(
                        image->sampleBilinear(Float4(lanesU[lane], lanesV[lane], Zero<Float>(), Zero<Float>()), wrap),
                        most
                    )
                    * Float4(scales[index])
                )
                : One<Float3>();
        }
        const Float3x8 channels(texels);
        const auto peaks = max(channels.soaX, max(channels.soaY, channels.soaZ));
        if (!colored)
        {
            return {peaks * passed, Float3x8(One<Float3>())};
        }
        return {peaks * passed, channels / max(peaks, Float8(std::numeric_limits<Float>::min()))};
    }

    Float4 LightSurface::factorAt(const LightInfo& light, const Float4& fromCenter, const Float4& toward) const noexcept
    {
        const auto factors = factorsAt(light, Float3x8(convert<Float3>(fromCenter)), Float3x8(convert<Float3>(toward)));
        return replaceComponent<VectorIndices::W>(
            zeroW(convert<Float4>(aos(factors.colors, Zero<ASizeT>()))), x1(factors.peaks)
        );
    }

    Float LightSurface::meanOf(const HDRImage& image, const bool disc, const Float most) noexcept
    {
        const auto resolution = image.getResolution();
        const auto width = static_cast<Float>(x(resolution));
        const auto height = static_cast<Float>(y(resolution));
        auto sum = Zero<Float4>();
        auto count = Zero<ASizeT>();
        for (auto row = Zero<ASizeT>(); row < y(resolution); ++row)
        {
            const auto across = Two<Float>() * (static_cast<Float>(row) + Half<Float>()) / height - One<Float>();
            for (auto column = Zero<ASizeT>(); column < x(resolution); ++column)
            {
                const auto along = Two<Float>() * (static_cast<Float>(column) + Half<Float>()) / width - One<Float>();
                if (disc && along * along + across * across > One<Float>())
                {
                    continue;
                }
                sum += valueOf(image[row * x(resolution) + column], most);
                ++count;
            }
        }
        return count > Zero<ASizeT>() ? dot3(sum, luminanceWeights()) / static_cast<Float>(count) : Zero<Float>();
    }
}
