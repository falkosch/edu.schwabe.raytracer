#pragma once

#include "RaytraceConfiguration.h"
#include "shading/RayCone.h"

#include <primitives/Ray.h>
#include <shading/ApertureShape.h>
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

        // The order in which a pixel's sub-samples take their points of the lens's opening, and the shift of the
        // pixel's sequence of them (lensOrderOf)
        struct LensOrder
        {
            UInt_32 step;
            UInt_32 start;
            UInt4_32 offset;
        };

        // Whether the rays go through a lens (RaytraceParameters::lens), its opening's shape, its radius along the
        // image's right and up, and the distances of the plane in focus and of the near plane along the viewing
        // direction
        bool throughLens{};
        shading::ApertureShape aperture;
        Float4 lensRight, lensUp;
        Float4 focusDistance, nearDistance;
        // a sub-sample's share of the opening, as a cone's width there
        Float lensWidth{};
        // the blur's diameter in pixels per the difference of the reciprocal depths of a point and of the focus
        Float blurScale{};
        // the numbers below the sub-samples' that share no factor with it: the steps of their orders
        std::vector<UInt_32> lensSteps;

        explicit PixelRays(const RaytraceConfiguration& configuration);

        [[nodiscard]] Float4 pixelNearTopLeft(const Float4& pixelCoordinates) const noexcept;

        [[nodiscard]] Float4 pixelFarTopLeft(const Float4& pixelCoordinates) const noexcept;

        Ray setupRayOfSampleInPixel(
            Size2::ValueType sample, const Float4& pixelNearTopLeft, const Float4& pixelFarTopLeft
        ) const noexcept;

        // How wide such a ray is: a cone of the solid angle that its sub-sample's part of the image takes
        [[nodiscard]] RayCone coneOf(const Ray& ray) const noexcept;

        // The pinhole's ray through the middle of a pixel
        Ray setupRayOfPixel(const Float4& pixelNearTopLeft, const Float4& pixelFarTopLeft) const noexcept;

        // A pixel's order of lens points, by its seed: the sub-samples lie on a grid in the pixel, and lens points
        // that went in step with their places there would tilt the blur (Cook 1986, 5.1)
        [[nodiscard]] LensOrder lensOrderOf(UInt_32 strataSeed) const noexcept;

        // The ray through the lens that sees what the pinhole's ray sees in the plane in focus: from the point of the
        // opening that the pixel's order gives the sub-sample (of any round: the rounds continue the sequence) to the
        // pinhole ray's point in that plane, and like it from the near plane on
        Ray rayThroughLens(const Ray& pinhole, const LensOrder& order, ASizeT subSample) const noexcept;

        // How wide a ray through the lens is: its sub-sample's share of the opening at the lens, narrowing to the
        // sub-sample's part of the image in the plane in focus and widening again behind it. Without extent where the
        // pinhole's cones have none
        [[nodiscard]] RayCone lensConeOf(const Ray& ray) const noexcept;

        // How far behind the lens the sensor of the width lies that takes the view's width
        [[nodiscard]] static Float sensorDistance(const Camera& view, Float sensorWidth) noexcept;

        // The depth along the viewing direction of the point that far along a primary ray
        [[nodiscard]] Float viewDepth(const Ray& ray, Float distance) const noexcept;

        // The diameter in pixels of the blur of a point at that depth along the viewing direction (the thin lens
        // formula's circle of confusion on the sensor, in the image's pixels); 0 without a lens
        [[nodiscard]] Float blurDiameter(Float viewDepth) const noexcept;

        void samplePixel(Float4* pixel, const Float4& sample) const noexcept;

        [[nodiscard]] Float4 superSampledPixelDepth(const Float4& sampledDepth) const noexcept;

        [[nodiscard]] Size2::ValueType pixelSubSamplesCount() const noexcept;

        [[nodiscard]] static Size2::ValueType
        imageIndexOfPixel(const Size2& coordsOfPixel, const Size2& resolution) noexcept;

        static Float4 samplePixelDepth(const Float4& sampledPixelDepth, const Float4& depth) noexcept;
    };
}
