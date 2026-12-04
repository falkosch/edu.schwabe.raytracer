#include "scenemodel/camera_compilation.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        // Shorter than this, a direction has none
        constexpr auto NoLength = static_cast<Float>(1e-6);

        Float4 row(const Float3& axis, const Float3& position) noexcept
        {
            return convert<Float4>(axis, -dot(axis, position));
        }

        Float3 axis(const Float4& row) noexcept
        {
            return convert<Float3>(row);
        }
    }

    MFloat4x4 compileCamera(const CameraModel& camera) noexcept
    {
        // the view's z axis points back, from the look-at point to the camera: the camera looks along -z
        auto back = camera.position - camera.lookAt;
        back = length(back) > NoLength ? normalize(back) : OneZ<Float3>();
        auto right = cross(OneY<Float3>(), back);
        if (!(length(right) > NoLength))
        {
            // straight up or down: -z is the image's up
            right = cross(-OneZ<Float3>(), back);
        }
        right = normalize(right);
        const auto up = cross(back, right);
        return MFloat4x4(
            row(right, camera.position), row(up, camera.position), row(back, camera.position), OneW<Float4>()
        );
    }

    CameraModel cameraOfView(const MFloat4x4& view, const Float fieldOfView, const Float lookAtDistance) noexcept
    {
        const auto right = axis(view.row0);
        const auto up = axis(view.row1);
        const auto back = axis(view.row2);
        // the view matrix translates by -(R position): R's rows are orthonormal, so R^T undoes it
        const auto position = -(right * w(view.row0) + up * w(view.row1) + back * w(view.row2));
        const auto distance = lookAtDistance > NoLength ? lookAtDistance : One<Float>();
        CameraModel camera;
        camera.position = position;
        camera.lookAt = position - back * distance;
        camera.fieldOfView = fieldOfView;
        return camera;
    }

    Float lookAtDistance(const CameraModel& camera) noexcept
    {
        return length(camera.lookAt - camera.position);
    }
}
