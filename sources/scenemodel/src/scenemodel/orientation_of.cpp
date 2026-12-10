#include "scenemodel/orientation_of.h"
#include "../stdafx.h"

namespace scenemodel
{
    MFloat4x4 orientationOf(const Float3& rotation) noexcept
    {
        return rotate(
            rotate(rotate(Identity<MFloat4x4>(), z(rotation), OneZ<Float4>()), y(rotation), OneY<Float4>()),
            x(rotation), OneX<Float4>()
        );
    }
}
