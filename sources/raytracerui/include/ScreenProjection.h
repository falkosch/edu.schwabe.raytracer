#pragma once

#include <primitives.h>
#include <raytracing/scene/Camera.h>
#include <vectorization.h>

#include <optional>
#include <utility>

namespace raytracerui
{
    using namespace vectorization;

    // Projects points of the world onto the window as the camera shows them: the raytracer's image, whose rays leave
    // the camera through its view frustum's near plane, stretched over the window. Window coordinates are in pixels
    // from the window's top left (x to the right, y down; a window pixel's center lies half a pixel further); the
    // image's row 0 is the window's bottom (raytracer::Camera's conventions).
    class ScreenProjection
    {
    public:
        ScreenProjection(const raytracer::Camera& camera, const Size2& windowSize) noexcept;

        // How far the point lies in front of the camera, along its view direction (negative behind it)
        [[nodiscard]] Float depth(const Float4& point) const noexcept;

        // Where the point shows in the window; nullopt where it lies nearer than the near plane
        [[nodiscard]] std::optional<Float2> toWindow(const Float4& point) const noexcept;

        // Where the segment shows in the window, cut off at the near plane; nullopt where all of it lies nearer
        [[nodiscard]] std::optional<std::pair<Float2, Float2>>
        segment(const Float4& from, const Float4& to) const noexcept;

        // The smallest window rectangle (its top left and bottom right) around the box's corners; nullopt where one of
        // them lies nearer than the near plane
        [[nodiscard]] std::optional<std::pair<Float2, Float2>>
        windowBounds(const primitives::AxisAlignedBoundingBox& box) const noexcept;

        // Whether part of the box may show in the window: not where all its corners lie nearer than the near plane, or
        // all of them in front of it but outside the window on one side
        [[nodiscard]] bool mayShow(const primitives::AxisAlignedBoundingBox& box) const noexcept;

        // The ray the camera casts through the window position: where it starts (the camera) and its way from there
        // to the near plane
        [[nodiscard]] std::pair<Float4, Float4> rayThrough(const Float2& window) const noexcept;

        // The width of a window pixel in the world at the depth
        [[nodiscard]] Float pixelSize(Float depth) const noexcept;

        // The pixel (column, row from the bottom) of an image of the resolution, stretched over the window, at the
        // window position; nullopt outside the window
        [[nodiscard]] std::optional<Size2> imagePixel(const Float2& window, const Size2& resolution) const noexcept;

    private:
        Float4 position;
        // The near plane's corner as seen from the position
        Float4 nearCorner;
        Float4 right;
        Float4 bottom;

        // The view direction (a unit vector) and the near plane's depth along it
        Float4 forward;
        Float nearDepth;

        Float windowWidth;
        Float windowHeight;

        // Where the point at the depth (at least the near plane's) shows in the window
        [[nodiscard]] Float2 windowOf(const Float4& point, Float pointDepth) const noexcept;
    };
}
