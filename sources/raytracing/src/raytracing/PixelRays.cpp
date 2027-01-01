#include "raytracing/PixelRays.h"
#include "../stdafx.h"

#include "raytracing/shading/SceneShader.h"

#include <numeric>

namespace raytracer
{
    namespace
    {
        Size2 calculateSuperSamplingLengths(const Size2::ValueType superSamplingFactor) noexcept
        {
            const auto superSamplingLength = superSamplingFactor + One<Size2::ValueType>();
            return Size2(superSamplingLength, superSamplingLength * superSamplingLength);
        }

        // (a sequence of its own beside the pixel's others)
        constexpr UInt_32 LensSeed = 0x4c454e53u;
        constexpr UInt_32 LensOrderSeed = 0x4f524452u;
    }

    PixelRays::PixelRays(const RaytraceConfiguration& configuration)
        : position(configuration.view.getWorldPosition())
    {
        const auto inverseResolution = reciprocal(convert<Float4>(configuration.resolution));

        // x-increments
        nearRightDir = configuration.view.getVFNearRightDirection() * xxxx(inverseResolution);
        farRightDir = configuration.view.getVFFarRightDirection() * xxxx(inverseResolution);

        // y-increments
        nearBottomDir = configuration.view.getVFNearBottomDirection() * yyyy(inverseResolution);
        farBottomDir = configuration.view.getVFFarBottomDirection() * yyyy(inverseResolution);

        // Super-sampling anti-aliasing parameters
        ssLength = calculateSuperSamplingLengths(configuration.superSamplingFactor);

        const auto ssInverseFactor = Float4(reciprocal(static_cast<Float>(x(ssLength))));
        ssAvg = ssInverseFactor * ssInverseFactor;
        ssNearRightDir = nearRightDir * ssInverseFactor;
        ssFarRightDir = farRightDir * ssInverseFactor;
        ssNearBottomDir = nearBottomDir * ssInverseFactor;
        ssFarBottomDir = farBottomDir * ssInverseFactor;

        // each sub-sample's column and row in its pixel's grid, once per frame instead of a division per ray
        const auto xSSLength = x(ssLength);
        sampleCoordinates.reserve(y(ssLength));
        for (auto sample = Zero<Size2::ValueType>(); sample < y(ssLength); ++sample)
        {
            sampleCoordinates.push_back(convert<Float4>(Size2(sample % xSSLength, sample / xSSLength)));
        }

        // add an offset to the top-left-point to correct sample-positioning
        nearTopLeft =
            multiplyAdd(Half<Float4>(), ssNearRightDir + ssNearBottomDir, configuration.view.getVFNearFromCamera());
        farTopLeft =
            multiplyAdd(Half<Float4>(), ssFarRightDir + ssFarBottomDir, configuration.view.getVFFarFromCamera());

        // a sub-sample's square on the planes, as wide as its steps' geometric mean, and the planes' distance
        viewDirection = normalize3(zeroW(cross3(farBottomDir, farRightDir)));
        const auto between = dot3(farTopLeft - nearTopLeft, viewDirection);
        viewDirection = between < Zero<Float>() ? -viewDirection : viewDirection;
        if (configuration.textureFiltering && configuration.sceneShader->samplesImages())
        {
            const auto nearWidth = vectorization::sqrt(length3(ssNearRightDir) * length3(ssNearBottomDir));
            const auto farWidth = vectorization::sqrt(length3(ssFarRightDir) * length3(ssFarBottomDir));
            viewCone = RayCone(nearWidth, (farWidth - nearWidth) / vectorization::abs(between));
        }

        const auto& lens = configuration.lens;
        // (without primary rays for the blur the image is the pinhole's)
        if (!lens.isOpen() || configuration.dofPrimaryRays == Zero<ASizeT>())
        {
            return;
        }
        // The sensor lies where the image's width takes its own: half its width per the tangent of half the
        // horizontal field of view behind the lens. That and the focus distance give the focal length, and that per
        // the f-number the opening
        const auto farRight = configuration.view.getVFFarRightDirection();
        const auto tangent = Half<Float>() * lens.sensorWidth / sensorDistance(configuration.view, lens.sensorWidth);
        const auto radius = lens.openingRadius(sensorDistance(configuration.view, lens.sensorWidth));
        throughLens = true;
        aperture = shading::ApertureShape(lens.blades);
        lensRight = normalize3(zeroW(farRight)) * Float4(radius);
        lensUp = normalize3(zeroW(-configuration.view.getVFFarBottomDirection())) * Float4(radius);
        focusDistance = Float4(lens.focusDistance);
        nearDistance = Float4(dot3(configuration.view.getVFNearFromCamera(), viewDirection));
        lensWidth = viewCone.hasExtent()
                        ? Two<Float>() * radius / vectorization::sqrt(static_cast<Float>(y(ssLength)))
                        : Zero<Float>();
        blurScale = radius * static_cast<Float>(x(configuration.resolution)) / tangent;
        const auto count = static_cast<UInt_32>(y(ssLength));
        for (auto step = One<UInt_32>(); step <= count; ++step)
        {
            if (std::gcd(step, count) == One<UInt_32>())
            {
                lensSteps.push_back(step);
            }
        }
    }

    Float4 PixelRays::pixelNearTopLeft(const Float4& pixelCoordinates) const noexcept
    {
        return multiplyAdd(
            nearBottomDir, yyyy(pixelCoordinates), multiplyAdd(nearRightDir, xxxx(pixelCoordinates), nearTopLeft)
        );
    }

    Float4 PixelRays::pixelFarTopLeft(const Float4& pixelCoordinates) const noexcept
    {
        return multiplyAdd(
            farBottomDir, yyyy(pixelCoordinates), multiplyAdd(farRightDir, xxxx(pixelCoordinates), farTopLeft)
        );
    }

    Ray PixelRays::setupRayOfSampleInPixel(
        const Size2::ValueType sample, const Float4& pixelNearTopLeft, const Float4& pixelFarTopLeft
    ) const noexcept
    {
        const auto& sampleCoords = sampleCoordinates[sample];
        const auto origin = multiplyAdd(
            ssNearBottomDir, yyyy(sampleCoords), multiplyAdd(ssNearRightDir, xxxx(sampleCoords), pixelNearTopLeft)
        );
        return Ray(
            position + origin,
            normalize(
                multiplyAdd(
                    ssFarBottomDir, yyyy(sampleCoords),
                    multiplyAdd(ssFarRightDir, xxxx(sampleCoords), pixelFarTopLeft - origin)
                )
            )
        );
    }

    RayCone PixelRays::coneOf(const Ray& ray) const noexcept
    {
        // The square lies across the viewing direction, so the ray sees it tilted by its cosine to it, and gets as far
        // from the camera as its way along that direction
        const auto cosine = max(dot3(ray.direction, viewDirection), Zero<Float>());
        const auto tilted = vectorization::sqrt(cosine);
        return {viewCone.width * tilted, viewCone.spread * cosine * tilted};
    }

    Ray PixelRays::setupRayOfPixel(const Float4& pixelNearTopLeft, const Float4& pixelFarTopLeft) const noexcept
    {
        // the middle of the sub-samples' grid
        const auto middle = Float4(Half<Float>() * static_cast<Float>(x(ssLength) - One<Size2::ValueType>()));
        const auto origin = multiplyAdd(ssNearBottomDir + ssNearRightDir, middle, pixelNearTopLeft);
        return Ray(
            position + origin,
            normalize(multiplyAdd(ssFarBottomDir + ssFarRightDir, middle, pixelFarTopLeft - origin))
        );
    }

    PixelRays::LensOrder PixelRays::lensOrderOf(const UInt_32 strataSeed) const noexcept
    {
        const auto order = deriveSeed(strataSeed, LensOrderSeed);
        const auto count = static_cast<UInt_32>(y(ssLength));
        return {
            lensSteps[order % static_cast<UInt_32>(lensSteps.size())], (order >> 16) % count,
            sequenceOffset2D(deriveSeed(strataSeed, LensSeed))
        };
    }

    Ray PixelRays::rayThroughLens(const Ray& pinhole, const LensOrder& order, const ASizeT subSample) const noexcept
    {
        // the sub-sample's place in the pixel's order, within its round
        const auto count = static_cast<ASizeT>(y(ssLength));
        const auto inRound = subSample % count;
        const auto index = subSample - inRound + (inRound * order.step + order.start) % count;
        const auto point = aperture.point(sequencePoint2D(order.offset, index));
        const auto onLens = multiplyAdd(lensUp, yyyy(point), lensRight * xxxx(point));
        // the pinhole ray's point in the plane in focus, seen from the camera's position
        const auto inFocus = pinhole.direction * (focusDistance / dot3v(pinhole.direction, viewDirection));
        const auto direction = normalize(inFocus - onLens);
        return Ray(
            position + multiplyAdd(direction, nearDistance / dot3v(direction, viewDirection), onLens), direction
        );
    }

    Float PixelRays::sensorDistance(const Camera& view, const Float sensorWidth) noexcept
    {
        // half the sensor's width per the tangent of half the horizontal field of view
        const auto direction = normalize3(view.getVFFarFromCamera() + Half<Float4>() * view.getVFFarRightDirection()
                                          + Half<Float4>() * view.getVFFarBottomDirection());
        const auto farDistance = dot3(view.getVFFarFromCamera(), direction);
        return sensorWidth * farDistance / length3(view.getVFFarRightDirection());
    }

    RayCone PixelRays::lensConeOf(const Ray& ray) const noexcept
    {
        auto cone = coneOf(ray);
        // the lens's part is gone where the ray meets the plane in focus
        const auto cosine = max(dot3(ray.direction, viewDirection), Zero<Float>());
        cone.width += lensWidth;
        cone.spread -= lensWidth * cosine / (x(focusDistance) - x(nearDistance));
        return cone;
    }

    Float PixelRays::viewDepth(const Ray& ray, const Float distance) const noexcept
    {
        return x(nearDistance) + distance * dot3(ray.direction, viewDirection);
    }

    Float PixelRays::blurDiameter(const Float viewDepth) const noexcept
    {
        return blurScale * vectorization::abs(reciprocal(x(focusDistance)) - reciprocal(viewDepth));
    }

    void PixelRays::samplePixel(Float4* const pixel, const Float4& sample) const noexcept
    {
        store(multiplyAdd(sample, ssAvg, Float4(pixel)), pixel);
    }

    Float4 PixelRays::superSampledPixelDepth(const Float4& sampledDepth) const noexcept
    {
        return log3(xy_zw(sampledDepth, sampledDepth * ssAvg));
    }

    Size2::ValueType PixelRays::pixelSubSamplesCount() const noexcept
    {
        return y(ssLength);
    }

    Size2::ValueType PixelRays::imageIndexOfPixel(const Size2& coordsOfPixel, const Size2& resolution) noexcept
    {
        return x(coordsOfPixel) + y(coordsOfPixel) * x(resolution);
    }

    Float4 PixelRays::samplePixelDepth(const Float4& sampledPixelDepth, const Float4& depth) noexcept
    {
        return xz_xz(xx_yy(min(depth, sampledPixelDepth), max(depth, sampledPixelDepth)), depth);
    }
}
