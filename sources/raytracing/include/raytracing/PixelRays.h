#pragma once

#include "RaytraceConfiguration.h"
#include "shading/RayCone.h"

#include <primitives/Ray.h>
#include <vector>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The primary rays of a frame's pixels and their sub-samples: the camera's near and far plane divided by the
    // resolution and the super-sampling, so that a ray is interpolated instead of unprojected
    struct PixelRays
    {
        // x: sub-samples per row of a pixel, y: sub-samples of a pixel
        Size2 ssLength;

        // the camera's position, and the top left origin of its planes seen from there
        Float4 position;
        Float4 nearTopLeft, farTopLeft;
        // a pixel's step on the camera's near and far plane, to the right
        Float4 nearRightDir, farRightDir;
        // a pixel's step on the camera's near and far plane, to the bottom
        Float4 nearBottomDir, farBottomDir;
        // a sub-sample's steps
        Float4 ssNearRightDir, ssFarRightDir;
        Float4 ssNearBottomDir, ssFarBottomDir;
        // super sample weight
        Float4 ssAvg;
        // a sub-sample's column and row in its pixel's grid (x, y), by its index
        std::vector<Float4, AlignedAllocator<Float4>> sampleCoordinates;
        // the camera's viewing direction, and the cone of a sub-sample around it (without extent where textures aren't
        // filtered or the scene has none)
        Float4 viewDirection;
        RayCone viewCone;

        explicit PixelRays(const RaytraceConfiguration& configuration);

        [[nodiscard]] Float4 pixelNearTopLeft(const Float4& pixelCoordinates) const noexcept;

        [[nodiscard]] Float4 pixelFarTopLeft(const Float4& pixelCoordinates) const noexcept;

        Ray setupRayOfSampleInPixel(
            Size2::ValueType sample, const Float4& pixelNearTopLeft, const Float4& pixelFarTopLeft
        ) const noexcept;

        // How wide such a ray is: a cone of the solid angle that its sub-sample's part of the image takes
        [[nodiscard]] RayCone coneOf(const Ray& ray) const noexcept;

        void samplePixel(Float4* pixel, const Float4& sample) const noexcept;

        [[nodiscard]] Float4 superSampledPixelDepth(const Float4& sampledDepth) const noexcept;

        [[nodiscard]] Size2::ValueType pixelSubSamplesCount() const noexcept;

        [[nodiscard]] static Size2::ValueType
        imageIndexOfPixel(const Size2& coordsOfPixel, const Size2& resolution) noexcept;

        static Float4 samplePixelDepth(const Float4& sampledPixelDepth, const Float4& depth) noexcept;
    };
}
