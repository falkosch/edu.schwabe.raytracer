#include "scenemodel/camera_compilation.h"
#include "../stdafx.h"

#include <cmath>

namespace scenemodel
{
    namespace
    {
        // Shorter than this, a direction has none
        constexpr Float NoLength = 1e-6f;

        Vector3 minus(const Vector3& a, const Vector3& b)
        {
            return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
        }

        Vector3 plus(const Vector3& a, const Vector3& b)
        {
            return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
        }

        Vector3 scaled(const Vector3& a, const Float factor)
        {
            return {a[0] * factor, a[1] * factor, a[2] * factor};
        }

        Float dot(const Vector3& a, const Vector3& b)
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        Vector3 cross(const Vector3& a, const Vector3& b)
        {
            return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        }

        Float length(const Vector3& a)
        {
            return std::sqrt(dot(a, a));
        }

        Vector3 normalized(const Vector3& a)
        {
            return scaled(a, One<Float>() / length(a));
        }

        Float4 row(const Vector3& axis, const Vector3& position)
        {
            return Float4(axis[0], axis[1], axis[2], -dot(axis, position));
        }

        Vector3 axis(const Float4& row)
        {
            return {x(row), y(row), z(row)};
        }
    }

    MFloat4x4 compileCamera(const CameraModel& camera)
    {
        // the view's z axis points back, from the look-at point to the camera: the camera looks along -z
        auto back = minus(camera.position, camera.lookAt);
        back = length(back) > NoLength ? normalized(back) : Vector3{Zero<Float>(), Zero<Float>(), One<Float>()};
        auto right = cross({Zero<Float>(), One<Float>(), Zero<Float>()}, back);
        if (!(length(right) > NoLength))
        {
            // straight up or down: -z is the image's up
            right = cross({Zero<Float>(), Zero<Float>(), -One<Float>()}, back);
        }
        right = normalized(right);
        const auto up = cross(back, right);
        return MFloat4x4(
            row(right, camera.position), row(up, camera.position), row(back, camera.position), OneW<Float4>()
        );
    }

    CameraModel cameraOfView(const MFloat4x4& view, const Float fieldOfView, const Float lookAtDistance)
    {
        const auto right = axis(view.row0);
        const auto up = axis(view.row1);
        const auto back = axis(view.row2);
        // the view matrix translates by -(R position): R's rows are orthonormal, so R^T undoes it
        const auto position = scaled(
            plus(plus(scaled(right, w(view.row0)), scaled(up, w(view.row1))), scaled(back, w(view.row2))), -One<Float>()
        );
        const auto distance = lookAtDistance > NoLength ? lookAtDistance : One<Float>();
        CameraModel camera;
        camera.position = position;
        camera.lookAt = minus(position, scaled(back, distance));
        camera.fieldOfView = fieldOfView;
        return camera;
    }

    Float lookAtDistance(const CameraModel& camera)
    {
        return length(minus(camera.lookAt, camera.position));
    }
}
