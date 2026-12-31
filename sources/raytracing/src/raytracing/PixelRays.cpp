#include "raytracing/PixelRays.h"
#include "../stdafx.h"

#include "raytracing/shading/SceneShader.h"

namespace raytracer
{
    namespace
    {
        Size2 calculateSuperSamplingLengths(const Size2::ValueType superSamplingFactor) noexcept
        {
            const auto superSamplingLength = superSamplingFactor + One<Size2::ValueType>();
            return Size2(superSamplingLength, superSamplingLength * superSamplingLength);
        }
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
