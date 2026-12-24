#include "ScreenProjection.h"
#include "stdafx.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace raytracerui
{
    namespace
    {
        // The box's corner of the bits: the maximum's x, y and z where bit 0, 1 and 2 are set, else the minimum's
        Float4 boxCorner(const primitives::AxisAlignedBoundingBox& box, const ASizeT bits) noexcept
        {
            return Float4(
                (bits & 1u) != 0 ? x(box.maximum) : x(box.minimum),
                (bits & 2u) != 0 ? y(box.maximum) : y(box.minimum),
                (bits & 4u) != 0 ? z(box.maximum) : z(box.minimum),
                One<Float>()
            );
        }
    }

    ScreenProjection::ScreenProjection(const raytracer::Camera& camera, const Size2& windowSize) noexcept
        : position(camera.getWorldPosition()), nearTopLeft(camera.getVFNearTopLeft()),
          right(camera.getVFNearRightDirection()), bottom(camera.getVFNearBottomDirection()),
          forward(normalize3(cross3(right, bottom))), nearDepth(dot3(nearTopLeft - position, forward)),
          windowWidth(static_cast<Float>(std::max(x(windowSize), One<Size2::ValueType>()))),
          windowHeight(static_cast<Float>(std::max(y(windowSize), One<Size2::ValueType>())))
    {
        // the near plane lies in front of the camera, whichever way its right and bottom directions turn
        if (nearDepth < Zero<Float>())
        {
            forward = -forward;
            nearDepth = -nearDepth;
        }
    }

    Float ScreenProjection::depth(const Float4& point) const noexcept
    {
        return dot3(point - position, forward);
    }

    std::optional<Float2> ScreenProjection::toWindow(const Float4& point) const noexcept
    {
        const auto pointDepth = depth(point);
        if (pointDepth < nearDepth)
        {
            return std::nullopt;
        }
        return windowOf(point, pointDepth);
    }

    std::optional<std::pair<Float2, Float2>>
    ScreenProjection::segment(const Float4& from, const Float4& to) const noexcept
    {
        const auto fromDepth = depth(from);
        const auto toDepth = depth(to);
        if (fromDepth < nearDepth && toDepth < nearDepth)
        {
            return std::nullopt;
        }
        // the end nearer than the near plane moves along the segment onto it
        const auto crossing = [this, fromDepth, toDepth, &from, &to]
        {
            const auto t = (nearDepth - fromDepth) / (toDepth - fromDepth);
            return windowOf(from + (to - from) * Float4(t), nearDepth);
        };
        return std::pair{
            fromDepth < nearDepth ? crossing() : windowOf(from, fromDepth),
            toDepth < nearDepth ? crossing() : windowOf(to, toDepth)
        };
    }

    std::optional<std::pair<Float2, Float2>> ScreenProjection::windowBounds(
        const primitives::AxisAlignedBoundingBox& box
    ) const noexcept
    {
        auto lowest = Float2(std::numeric_limits<Float>::max());
        auto highest = Float2(std::numeric_limits<Float>::lowest());
        for (auto corner = Zero<ASizeT>(); corner < ASizeT{8}; ++corner)
        {
            const auto projected = toWindow(boxCorner(box, corner));
            if (!projected)
            {
                return std::nullopt;
            }
            lowest = min(lowest, *projected);
            highest = max(highest, *projected);
        }
        return std::pair{lowest, highest};
    }

    bool ScreenProjection::mayShow(const primitives::AxisAlignedBoundingBox& box) const noexcept
    {
        if (const auto bounds = windowBounds(box))
        {
            return x(bounds->second) >= Zero<Float>() && x(bounds->first) <= windowWidth
                && y(bounds->second) >= Zero<Float>() && y(bounds->first) <= windowHeight;
        }
        // a corner nearer than the near plane: the box shows unless all of them are
        for (auto corner = Zero<ASizeT>(); corner < ASizeT{8}; ++corner)
        {
            if (depth(boxCorner(box, corner)) >= nearDepth)
            {
                return true;
            }
        }
        return false;
    }

    std::pair<Float4, Float4> ScreenProjection::rayThrough(const Float2& window) const noexcept
    {
        // windowOf the other way round
        const auto u = x(window) / windowWidth;
        const auto v = One<Float>() - y(window) / windowHeight;
        return {position, nearTopLeft + right * Float4(u) + bottom * Float4(v)};
    }

    Float ScreenProjection::pixelSize(const Float pointDepth) const noexcept
    {
        return length3(right) / windowWidth * pointDepth / nearDepth;
    }

    std::optional<Size2> ScreenProjection::imagePixel(const Float2& window, const Size2& resolution) const noexcept
    {
        const auto wx = x(window);
        const auto wy = y(window);
        if (!(wx >= Zero<Float>() && wx < windowWidth && wy >= Zero<Float>() && wy < windowHeight)
            || x(resolution) == Zero<Size2::ValueType>() || y(resolution) == Zero<Size2::ValueType>())
        {
            return std::nullopt;
        }
        const auto columns = static_cast<Float>(x(resolution));
        const auto rows = static_cast<Float>(y(resolution));
        const auto column = std::min(static_cast<ASizeT>(std::floor(wx / windowWidth * columns)),
                                     x(resolution) - One<ASizeT>());
        const auto row = std::min(static_cast<ASizeT>(std::floor((windowHeight - wy) / windowHeight * rows)),
                                  y(resolution) - One<ASizeT>());
        return Size2(column, row);
    }

    Float2 ScreenProjection::windowOf(const Float4& point, const Float pointDepth) const noexcept
    {
        // where the ray from the camera to the point crosses the near plane, in the frustum's right and bottom
        // directions: the image's column and row as fractions (row 0 at the bottom of the view)
        const auto onNearPlane = position + (point - position) * Float4(nearDepth / pointDepth);
        const auto offset = onNearPlane - nearTopLeft;
        const auto u = dot3(offset, right) / dot3(right, right);
        const auto v = dot3(offset, bottom) / dot3(bottom, bottom);
        return Float2(u * windowWidth, (One<Float>() - v) * windowHeight);
    }
}
