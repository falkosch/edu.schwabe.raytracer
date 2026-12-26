#include "raytracing/shading/LightSurface.h"
#include "../../stdafx.h"

#include "raytracing/common/interval_of.h"
#include "raytracing/shading/LightInfo.h"

#include <algorithm>
#include <cmath>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = Float8::SIZE;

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

        constexpr auto BelowOne = static_cast<Float>(0.99999994);

        // How far before a point of a form light's surface the ray to its texture coordinates starts, per the form's
        // bounding radius
        constexpr auto FormPointOffset = static_cast<Float>(1e-3);

        // A flat part of a light's glowing surface: the points center + (2 u - 1) tangentU + (2 v - 1) tangentV
        // relative to the light's position, its outward normal; a disc's is the circle in that square
        struct FlatPart
        {
            Float4 center;
            Float4 tangentU;
            Float4 tangentV;
            Float4 normal;
            bool round;
            // whether it glows and has an area
            bool glows;
        };

        // The sign of a rectangle's (a box without an extent along the axis) one image: the positive face's where
        // that emits
        [[nodiscard]] bool flatSidePositive(const LightInfo& light, const ASizeT axis) noexcept
        {
            return (light.emittingFaces & LightInfo::faceBit(axis, true)) != Zero<UInt_32>();
        }

        // A box light's face (LightInfo::faceIndex), as LightSurface maps its image: seen from outside
        [[nodiscard]] FlatPart boxFace(const LightInfo& light, const ASizeT face) noexcept
        {
            const auto axis = face / 2;
            const auto positive = face % 2 != Zero<ASizeT>();
            const auto axes = transpose(light.orientation);
            const auto alongX = axes.row0 * xxxx(light.halfExtents);
            const auto alongY = axes.row1 * yyyy(light.halfExtents);
            const auto alongZ = axes.row2 * zzzz(light.halfExtents);
            const auto signedBy = [positive](const Float4& vector) { return positive ? vector : -vector; };
            FlatPart part{};
            part.round = false;
            const auto extent = light.halfExtents[axis];
            // a rectangle's one image is its positive face's where that emits
            part.glows = (light.emittingFaces & LightInfo::faceBit(axis, positive)) != Zero<UInt_32>()
                && (extent > Zero<Float>() || positive == flatSidePositive(light, axis));
            switch (axis)
            {
            case 0:
                part.center = signedBy(alongX);
                part.normal = signedBy(axes.row0);
                part.tangentU = -signedBy(alongZ);
                part.tangentV = alongY;
                break;
            case 1:
                part.center = signedBy(alongY);
                part.normal = signedBy(axes.row1);
                part.tangentU = alongX;
                part.tangentV = -signedBy(alongZ);
                break;
            default:
                part.center = signedBy(alongZ);
                part.normal = signedBy(axes.row2);
                part.tangentU = signedBy(alongX);
                part.tangentV = alongY;
                break;
            }
            part.center = zeroW(part.center);
            part.normal = zeroW(part.normal);
            part.tangentU = zeroW(part.tangentU);
            part.tangentV = zeroW(part.tangentV);
            part.glows = part.glows && dot3(part.tangentU, part.tangentU) > Zero<Float>()
                && dot3(part.tangentV, part.tangentV) > Zero<Float>();
            return part;
        }

        // A disc's face, or a tube's cap (the part 1 at its axis's start, 2 at its end)
        [[nodiscard]] FlatPart roundPart(const ShapeLightGeometry& shape, const ASizeT part) noexcept
        {
            const auto tube = shape.kind == ShapeLightKind::Tube;
            const auto side = part == One<ASizeT>() ? NegativeOne<Float>() : One<Float>();
            FlatPart flat{};
            flat.round = true;
            flat.glows = shape.radius > Zero<Float>() && (tube ? part == 1 || part == 2 : part == Zero<ASizeT>());
            flat.center = tube ? zeroW(shape.axis * Float4(side * shape.halfLength)) : Zero<Float4>();
            flat.normal = tube ? zeroW(shape.axis * Float4(side)) : zeroW(shape.axis);
            flat.tangentU = zeroW(shape.tangentU * Float4(shape.radius));
            flat.tangentV = zeroW(shape.tangentV * Float4(shape.radius));
            return flat;
        }

        // The area of a flat part's square or rectangle
        [[nodiscard]] Float rectangleArea(const FlatPart& part) noexcept
        {
            return static_cast<Float>(4) * length3(part.tangentU) * length3(part.tangentV);
        }
    }

    LightSurface::LightSurface(const Float most, const Float honeycombSlope, const Float falloff) noexcept
        : most(most), honeycombSlope(honeycombSlope), falloff(falloff), images(), scales(), bound(One<Float>()), colored(false),
          rotation(Zero<Float>()), rotationCosine(One<Float>()), rotationSine(Zero<Float>()),
          rotationTurns(Zero<Float>()),
          partStarts(), partRows(), partColumns(), rowOffsets(), cellOffsets(), densityOffsets(),
          mostRows(Zero<ASizeT>()), mostColumns(Zero<ASizeT>()), bothSides(false)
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

    void LightSurface::setRotation(const Float radians) noexcept
    {
        rotation = radians;
        rotationCosine = std::cos(radians);
        rotationSine = std::sin(radians);
        rotationTurns = radians * Half<Float>() * ReciprocalPi<Float>();
    }

    Float LightSurface::getRotation() const noexcept
    {
        return rotation;
    }

    Float4 LightSurface::valueAt(
        const HDRImage& image, const Float u, const Float v, const TextureWrap wrap
    ) const noexcept
    {
        if (rotation == Zero<Float>())
        {
            return valueOf(image.sampleBilinear(Float4(u, v, Zero<Float>(), Zero<Float>()), wrap), most);
        }
        if (wrap == TextureWrap::Repeat)
        {
            // a tube's image, turned about the axis
            return valueOf(
                image.sampleBilinear(Float4(u - rotationTurns, v, Zero<Float>(), Zero<Float>()), wrap), most
            );
        }
        // the point turned back about the face's middle; beyond the image there is none
        const auto fromMiddle = Float4(u, v, u, v) - Half<Float4>();
        const auto turned = fromMiddle * Float4(rotationCosine, rotationCosine, -rotationSine, rotationSine);
        // (u cos + v sin, v cos - u sin)
        const auto at = turned + yxwz(zwxy(turned)) + Half<Float4>();
        if (anyTrue((at < Zero<Float4>()) | (at > One<Float4>())))
        {
            return Zero<Float4>();
        }
        return valueOf(image.sampleBilinear(blend<false, false, true, true>(at, Zero<Float4>()), wrap), most);
    }

    Float LightSurface::meanOnFace(const HDRImage& image) const noexcept
    {
        if (rotation == Zero<Float>())
        {
            return meanOf(image, false, most);
        }
        // at its texels' centers, or finer for a small image, whose corners the turn cuts off
        constexpr ASizeT LeastSteps = 64;
        const auto resolution = image.getResolution();
        const auto width = std::max(x(resolution), LeastSteps);
        const auto height = std::max(y(resolution), LeastSteps);
        auto sum = Zero<Float4>();
        for (auto row = Zero<ASizeT>(); row < height; ++row)
        {
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                sum += valueAt(
                    image, (static_cast<Float>(column) + Half<Float>()) / static_cast<Float>(width),
                    (static_cast<Float>(row) + Half<Float>()) / static_cast<Float>(height), TextureWrap::Clamp
                );
            }
        }
        const auto count = width * height;
        return count > Zero<ASizeT>() ? dot3(sum, luminanceWeights()) / static_cast<Float>(count) : Zero<Float>();
    }

    Float LightSurface::getScale(const ASizeT index) const noexcept
    {
        return scales[index];
    }

    bool LightSurface::isColored() const noexcept
    {
        return colored;
    }

    bool LightSurface::onlyFallsOff() const noexcept
    {
        return !(honeycombSlope > Zero<Float>())
            && std::ranges::none_of(images, [](const HDRImage* const image) { return image != nullptr; });
    }

    Float LightSurface::radianceBound() const noexcept
    {
        return bound * multiplyAdd(falloff, Half<Float>(), One<Float>());
    }

    Float8 LightSurface::falloffAt(const Float8& cosines) const noexcept
    {
        return pow(max(cosines, Zero<Float8>()), falloff) * Float8(multiplyAdd(falloff, Half<Float>(), One<Float>()));
    }

    LightSurface::Places LightSurface::placesOf(
        const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards, const bool grid
    ) const noexcept
    {
        const auto half = Half<Float8>();
        Places places;
        Float8 u, v;
        // what the honeycomb lets pass
        auto passed = One<Float8>();
        const auto throughGrid = [this](const Float8& along, const Float8& acrossU, const Float8& acrossV)
        {
            const auto cosines = abs(along);
            const auto divisors = max(cosines, Float8(std::numeric_limits<Float>::min()));
            const auto slope = Float8(honeycombSlope);
            const auto through = max(negativeMultiplyAdd(slope, abs(acrossU) / divisors, One<Float8>()), Zero<Float8>())
                * max(negativeMultiplyAdd(slope, abs(acrossV) / divisors, One<Float8>()), Zero<Float8>());
            return vectorization::select(cosines > Zero<Float8>(), through, Zero<Float8>());
        };
        using vectorization::select;
        // the lanes' parts, which are their images: a box's faces, else the first; a tube's caps glow plainly
        places.parts = Zero<Float8>();
        places.plain = Zero<UInt_32>();
        places.wrap = TextureWrap::Clamp;
        places.known = true;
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
                return flatSidePositive(light, axis) ? none == none : none != none;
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
            const auto positiveFace = (faceX & positiveX) | (faceY & positiveY) | (positiveZ & !(faceX | faceY));
            places.parts = select(faceX, Zero<Float8>(), select(faceY, Two<Float8>(), Float8(static_cast<Float>(4))))
                + select(positiveFace, One<Float8>(), Zero<Float8>());
            // the face's axis, outwards
            const auto sign = select(positiveFace, One<Float8>(), NegativeOne<Float8>());
            const auto zero = Zero<Float8>();
            const auto faceZ = !(faceX | faceY);
            places.normals = Float3x8(convert<Float3>(axes.row0)) * select(faceX, sign, zero)
                + Float3x8(convert<Float3>(axes.row1)) * select(faceY, sign, zero)
                + Float3x8(convert<Float3>(axes.row2)) * select(faceZ, sign, zero);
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
                const auto onCap = !(abs(axial) < Float8(reach));
                places.plain = static_cast<UInt_32>(isNegative(onCap));
                places.parts = select(
                    onCap, select(axial > Zero<Float8>(), Two<Float8>(), One<Float8>()), Zero<Float8>()
                );
                u = multiplyAdd(atan2(alongU, alongV), Float8(Half<Float>() * ReciprocalPi<Float>()), half);
                v = multiplyAdd(
                    axial, Float8(Half<Float>() / max(shape.halfLength, std::numeric_limits<Float>::min())), half
                );
                places.wrap = TextureWrap::Repeat;
                // outwards: along the axis on a cap, from the axis on the side
                const auto perRadius = One<Float8>()
                    / max(vectorization::sqrt(alongU * alongU + alongV * alongV),
                          Float8(std::numeric_limits<Float>::min()));
                const auto zero = Zero<Float8>();
                if (grid)
                {
                    // a cap's as a disc's; the side's along its normal, the axis and around the axis
                    const auto towardsU = dot(towards, convert<Float3>(shape.tangentU));
                    const auto towardsV = dot(towards, convert<Float3>(shape.tangentV));
                    const auto towardsAxis = dot(towards, convert<Float3>(shape.axis));
                    passed = select(
                        onCap, throughGrid(towardsAxis, towardsU, towardsV),
                        throughGrid(
                            (towardsU * alongU + towardsV * alongV) * perRadius, towardsAxis,
                            (towardsV * alongU - towardsU * alongV) * perRadius
                        )
                    );
                }
                places.normals = Float3x8(convert<Float3>(shape.axis))
                        * select(onCap, select(axial > zero, One<Float8>(), NegativeOne<Float8>()), zero)
                    + Float3x8(convert<Float3>(shape.tangentU)) * select(onCap, zero, alongU * perRadius)
                    + Float3x8(convert<Float3>(shape.tangentV)) * select(onCap, zero, alongV * perRadius);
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
                places.normals = Float3x8(convert<Float3>(shape.axis));
            }
        }
        else
        {
            places.known = false;
            return places;
        }
        // within the image, also for a point that is no number (the maximum takes its second argument then)
        places.u = min(max(u, Zero<Float8>()), One<Float8>());
        places.v = min(max(v, Zero<Float8>()), One<Float8>());
        places.passed = passed;
        return places;
    }

    LightSurface::Factors LightSurface::factorsAt(
        const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards, const UInt_32 lanes
    ) const noexcept
    {
        if (light.isForm())
        {
            // a form light's image by the form's own texture coordinates, and its falloff by the form's normal, where a
            // ray from just before the point meets it (the points one by one: a ray test each); where it misses the
            // form (rounding at its outline, seen edge-on) the image is plain and the falloff lets nothing through
            const auto* const image = images[0];
            const auto fallsOff = falloff > Zero<Float>();
            if (!image && !fallsOff)
            {
                return {One<Float8>(), Float3x8(One<Float3>())};
            }
            const auto before = Float4(light.form->boundingRadius * FormPointOffset);
            Float3 texels[Lanes];
            Float3 normals[Lanes];
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                if ((lanes & (One<UInt_32>() << lane)) == Zero<UInt_32>())
                {
                    texels[lane] = One<Float3>();
                    normals[lane] = Zero<Float3>();
                    continue;
                }
                const auto toward = convert<Float4>(aos(towards, lane));
                const auto [coordinates, normal, found] =
                    light.form->surfaceAt(convert<Float4>(aos(fromCenter, lane)) + toward * before, -toward);
                texels[lane] = image && found
                    ? convert<Float3>(
                        valueAt(*image, x(coordinates), y(coordinates), TextureWrap::Repeat) * Float4(scales[0])
                    )
                    : One<Float3>();
                normals[lane] = convert<Float3>(normal);
            }
            const auto passed = fallsOff ? falloffAt(dot(Float3x8(normals), towards)) : One<Float8>();
            const Float3x8 channels(texels);
            const auto peaks = max(channels.soaX, max(channels.soaY, channels.soaZ));
            if (!colored)
            {
                return {peaks * passed, Float3x8(One<Float3>())};
            }
            return {peaks * passed, channels / max(peaks, Float8(std::numeric_limits<Float>::min()))};
        }
        auto places = placesOf(light, fromCenter, towards, honeycombSlope > Zero<Float>());
        if (!places.known)
        {
            return {One<Float8>(), Float3x8(One<Float3>())};
        }
        if (falloff > Zero<Float>())
        {
            // (a flat surface that glows from both sides has one normal for the two)
            places.passed *= falloffAt(abs(dot(places.normals, towards)));
        }
        // the image's texels one lane after the other (a gather)
        Float3 texels[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto index = static_cast<ASizeT>(places.parts[lane]);
            const auto* const image =
                (places.plain & (One<UInt_32>() << lane)) != Zero<UInt_32>() ? nullptr : images[index];
            texels[lane] = image
                ? convert<Float3>(valueAt(*image, places.u[lane], places.v[lane], places.wrap) * Float4(scales[index]))
                : One<Float3>();
        }
        const Float3x8 channels(texels);
        const auto peaks = max(channels.soaX, max(channels.soaY, channels.soaZ));
        if (!colored)
        {
            return {peaks * places.passed, Float3x8(One<Float3>())};
        }
        return {peaks * places.passed, channels / max(peaks, Float8(std::numeric_limits<Float>::min()))};
    }

    void LightSurface::spreadByImages(const LightInfo& light, const Float minContrast)
    {
        rowStarts.clear();
        cellStarts.clear();
        cellDensities.clear();
        mostRows = Zero<ASizeT>();
        mostColumns = Zero<ASizeT>();
        bothSides = false;
        const auto box = light.isBox();
        const auto* const shape = !box && light.isShape() ? &*light.shape : nullptr;
        if (!box && !shape)
        {
            return;
        }
        const auto tube = shape && shape->kind == ShapeLightKind::Tube;
        if (box)
        {
            for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
            {
                bothSides = bothSides
                    || (!(light.halfExtents[axis] > Zero<Float>())
                        && (light.emittingFaces >> (2 * axis) & 3u) == 3u);
            }
        }
        else
        {
            bothSides = !tube && shape->twoSided;
        }

        // each part's cells' weights: an image's texels pooled, their largest channels' means; a plain part one cell
        std::vector<Float> weights;
        auto total = 0.0;
        // the glowing area (a round part's by its square) and the weights' squares over it, for the contrast
        auto glowing = 0.0;
        auto squares = 0.0;
        auto imaged = false;
        double partWeights[TableParts] = {};
        ASizeT firstWeights[TableParts] = {};
        for (auto part = Zero<ASizeT>(); part < TableParts; ++part)
        {
            firstWeights[part] = weights.size();
            partRows[part] = One<Float>();
            partColumns[part] = One<Float>();
            auto area = Zero<Float>();
            auto round = false;
            const HDRImage* image = nullptr;
            if (box && part < MaxImages)
            {
                const auto face = boxFace(light, part);
                area = face.glows ? rectangleArea(face) : Zero<Float>();
                image = images[part];
            }
            else if (tube && part == Zero<ASizeT>())
            {
                area = static_cast<Float>(4) * Pi<Float>() * shape->radius * shape->halfLength;
                image = images[0];
            }
            else if (shape && part < 3)
            {
                const auto flat = roundPart(*shape, part);
                area = flat.glows ? rectangleArea(flat) : Zero<Float>();
                round = true;
                image = tube ? nullptr : images[0];
            }
            if (!(area > Zero<Float>()))
            {
                weights.push_back(Zero<Float>());
                continue;
            }
            if (!image)
            {
                weights.push_back(One<Float>());
                partWeights[part] = area;
                total += partWeights[part];
                glowing += area;
                squares += area;
                continue;
            }
            const auto wrap = tube ? TextureWrap::Repeat : TextureWrap::Clamp;
            const auto resolution = image->getResolution();
            const auto width = x(resolution);
            const auto height = y(resolution);
            const auto pooled = (std::max(width, height) + MaxCells - One<ASizeT>()) / MaxCells;
            const auto columns = (width + pooled - One<ASizeT>()) / pooled;
            const auto rows = (height + pooled - One<ASizeT>()) / pooled;
            partRows[part] = static_cast<Float>(rows);
            partColumns[part] = static_cast<Float>(columns);
            imaged = true;
            auto sum = 0.0;
            auto squared = 0.0;
            for (auto row = Zero<ASizeT>(); row < rows; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < columns; ++column)
                {
                    // the image as the light shows it, between its texels' centers: at four points of each texel, so
                    // that a bright texel's fringe in its dark neighbours has its weight
                    auto peaks = Zero<Float>();
                    auto count = Zero<ASizeT>();
                    for (auto texelRow = row * pooled; texelRow < std::min((row + 1) * pooled, height); ++texelRow)
                    {
                        for (auto texel = column * pooled; texel < std::min((column + 1) * pooled, width); ++texel)
                        {
                            for (auto quarter = Zero<ASizeT>(); quarter < 4; ++quarter)
                            {
                                peaks += max3(valueAt(
                                    *image,
                                    (static_cast<Float>(texel) + static_cast<Float>(0.25)
                                     + Half<Float>() * static_cast<Float>(quarter % 2))
                                        / static_cast<Float>(width),
                                    (static_cast<Float>(texelRow) + static_cast<Float>(0.25)
                                     + Half<Float>() * static_cast<Float>(quarter / 2))
                                        / static_cast<Float>(height),
                                    wrap
                                ));
                                ++count;
                            }
                        }
                    }
                    // a disc's cells beyond its circle hold none of it to speak of
                    const auto across = Two<Float>() * (static_cast<Float>(row) + Half<Float>())
                        / static_cast<Float>(rows) - One<Float>();
                    const auto along = Two<Float>() * (static_cast<Float>(column) + Half<Float>())
                        / static_cast<Float>(columns) - One<Float>();
                    const auto outside = round && along * along + across * across > One<Float>();
                    const auto weight =
                        outside ? Zero<Float>() : peaks * scales[part] / static_cast<Float>(count);
                    weights.push_back(weight);
                    sum += weight;
                    squared += static_cast<double>(weight) * weight;
                }
            }
            const auto perCell = area / static_cast<double>(rows * columns);
            partWeights[part] = sum * perCell;
            total += partWeights[part];
            glowing += area;
            squares += squared * perCell;
        }
        // the mean of the squares per the mean's square
        if (!imaged || !(total > 0.0) || !std::isfinite(total)
            || !(squares * glowing >= static_cast<double>(minContrast) * total * total))
        {
            return;
        }

        auto before = 0.0;
        for (auto part = Zero<ASizeT>(); part < TableParts; ++part)
        {
            const auto rows = static_cast<ASizeT>(partRows[part]);
            const auto columns = static_cast<ASizeT>(partColumns[part]);
            mostRows = std::max(mostRows, rows);
            mostColumns = std::max(mostColumns, columns);
            partStarts[part] = static_cast<Float>(before / total);
            before += partWeights[part];
            rowOffsets[part] = static_cast<Float>(rowStarts.size());
            cellOffsets[part] = static_cast<Float>(cellStarts.size());
            densityOffsets[part] = static_cast<Float>(cellDensities.size());
            const auto* const cells = weights.data() + firstWeights[part];
            auto partSum = 0.0;
            for (auto cell = Zero<ASizeT>(); cell < rows * columns; ++cell)
            {
                partSum += cells[cell];
            }
            auto rowsBefore = 0.0;
            for (auto row = Zero<ASizeT>(); row < rows; ++row)
            {
                rowStarts.push_back(
                    partSum > 0.0 ? static_cast<Float>(rowsBefore / partSum)
                                  : static_cast<Float>(row) / static_cast<Float>(rows)
                );
                auto rowSum = 0.0;
                for (auto column = Zero<ASizeT>(); column < columns; ++column)
                {
                    rowSum += cells[row * columns + column];
                }
                auto cellsBefore = 0.0;
                for (auto column = Zero<ASizeT>(); column < columns; ++column)
                {
                    cellStarts.push_back(
                        rowSum > 0.0 ? static_cast<Float>(cellsBefore / rowSum)
                                     : static_cast<Float>(column) / static_cast<Float>(columns)
                    );
                    const auto weight = cells[row * columns + column];
                    cellsBefore += weight;
                    // the cell's share of the light per its area: its part's share (its weights' sum times its
                    // area per cell, per the total) times its own per the weights' sum, per the area per cell
                    cellDensities.push_back(
                        partWeights[part] > 0.0 ? static_cast<Float>(weight / total) : Zero<Float>()
                    );
                }
                cellStarts.push_back(One<Float>());
                rowsBefore += rowSum;
            }
            rowStarts.push_back(One<Float>());
        }
        partStarts[TableParts] = One<Float>();
    }

    bool LightSurface::spreadsByImages() const noexcept
    {
        return !cellDensities.empty();
    }

    bool LightSurface::glowsFromBothSides() const noexcept
    {
        return bothSides;
    }

    LightSurface::Points
    LightSurface::samplePoints(const LightInfo& light, const Float8& xiX, const Float8& xiY) const noexcept
    {
        using vectorization::select;
        // each lane's part: the last whose start its value has reached (a part without light ends where it starts,
        // so the next one takes its values), and the value's share of the part's width
        auto parts = Zero<Float8>();
        for (auto part = One<ASizeT>(); part < TableParts; ++part)
        {
            parts = select(xiX >= Float8(partStarts[part]), Float8(static_cast<Float>(part)), parts);
        }
        const auto atParts = convert<Int8>(parts);
        const auto starts = gather(partStarts, atParts);
        const auto widths = gather(partStarts + 1, atParts) - starts;
        const auto inPart = clamp(
            (xiX - starts) / select(widths > Zero<Float8>(), widths, One<Float8>()), Zero<Float8>(), Float8(BelowOne)
        );
        const auto rowCounts = gather(partRows, atParts);
        const auto columnCounts = gather(partColumns, atParts);
        // the row by the one variable, the column by the other's share of its part, a point evenly in the cell
        const auto rowsAt = gather(rowOffsets, atParts);
        const auto rows = intervalOf(rowStarts.data(), rowsAt, rowCounts, mostRows, xiY);
        const auto atRows = convert<Int8>(rowsAt + rows);
        const auto rowLow = gather(rowStarts.data(), atRows);
        const auto rowWidths = gather(rowStarts.data() + 1, atRows) - rowLow;
        const auto inRow = clamp(
            (xiY - rowLow) / select(rowWidths > Zero<Float8>(), rowWidths, One<Float8>()), Zero<Float8>(),
            Float8(BelowOne)
        );
        const auto cellsAt = gather(cellOffsets, atParts) + rows * (columnCounts + One<Float8>());
        const auto columns = intervalOf(cellStarts.data(), cellsAt, columnCounts, mostColumns, inPart);
        const auto atCells = convert<Int8>(cellsAt + columns);
        const auto cellLow = gather(cellStarts.data(), atCells);
        const auto cellWidths = gather(cellStarts.data() + 1, atCells) - cellLow;
        const auto inCell = clamp(
            (inPart - cellLow) / select(cellWidths > Zero<Float8>(), cellWidths, One<Float8>()), Zero<Float8>(),
            Float8(BelowOne)
        );
        const auto densities = gather(
            cellDensities.data(), convert<Int8>(gather(densityOffsets, atParts) + rows * columnCounts + columns)
        );
        // from -1 to 1 across the part
        const auto two = Two<Float8>();
        const auto u = (columns + inCell) / columnCounts * two - One<Float8>();
        const auto v = (rows + inRow) / rowCounts * two - One<Float8>();

        // the flat parts' frames, lane by lane
        const auto box = light.isBox();
        const auto* const shape = box ? nullptr : &*light.shape;
        const auto tube = shape && shape->kind == ShapeLightKind::Tube;
        FlatPart flats[TableParts] = {};
        for (auto part = Zero<ASizeT>(); part < TableParts; ++part)
        {
            flats[part] = box ? (part < MaxImages ? boxFace(light, part) : FlatPart{})
                              : (part < 3 ? roundPart(*shape, part) : FlatPart{});
        }
        Float3 centers[Lanes];
        Float3 tangentsU[Lanes];
        Float3 tangentsV[Lanes];
        Float3 normals[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto& flat = flats[static_cast<ASizeT>(parts[lane])];
            centers[lane] = convert<Float3>(flat.center);
            tangentsU[lane] = convert<Float3>(flat.tangentU);
            tangentsV[lane] = convert<Float3>(flat.tangentV);
            normals[lane] = convert<Float3>(flat.normal);
        }
        Points points;
        points.fromCenter = multiplyAdd(Float3x8(tangentsV), v, multiplyAdd(Float3x8(tangentsU), u, Float3x8(centers)));
        points.normals = Float3x8(normals);
        points.densities = densities;
        if (shape)
        {
            // a round part's square beyond its circle isn't the light's: a disc, a tube's caps
            const auto beyond = u * u + v * v > One<Float8>();
            points.densities =
                select(tube ? beyond & (parts > Zero<Float8>()) : beyond, Zero<Float8>(), points.densities);
        }
        if (tube)
        {
            // the side: u around the axis from -tangentU on, v along it
            const auto onSide = parts == Zero<Float8>();
            Float8 sines, cosines;
            sincos(u * Float8(Pi<Float>()), sines, cosines);
            const auto outwards = Float3x8(convert<Float3>(shape->tangentU)) * cosines
                + Float3x8(convert<Float3>(shape->tangentV)) * sines;
            const auto onTube = outwards * Float8(shape->radius)
                + Float3x8(convert<Float3>(shape->axis)) * (v * Float8(shape->halfLength));
            points.fromCenter = select(onSide, onTube, points.fromCenter);
            points.normals = select(onSide, outwards, points.normals);
        }
        return points;
    }

    Float8 LightSurface::densitiesAt(
        const LightInfo& light, const Float3x8& fromCenter, Float3x8& normals
    ) const noexcept
    {
        const auto places = placesOf(light, fromCenter, fromCenter, false);
        normals = places.normals;
        const auto atParts = convert<Int8>(places.parts);
        const auto rowCounts = gather(partRows, atParts);
        const auto columnCounts = gather(partColumns, atParts);
        const auto rows = min(floor(places.v * rowCounts), rowCounts - One<Float8>());
        const auto columns = min(floor(places.u * columnCounts), columnCounts - One<Float8>());
        return gather(
            cellDensities.data(), convert<Int8>(gather(densityOffsets, atParts) + rows * columnCounts + columns)
        );
    }

    Float4 LightSurface::factorAt(const LightInfo& light, const Float4& fromCenter, const Float4& toward) const noexcept
    {
        const auto factors = factorsAt(
            light, Float3x8(convert<Float3>(fromCenter)), Float3x8(convert<Float3>(toward)), One<UInt_32>()
        );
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
