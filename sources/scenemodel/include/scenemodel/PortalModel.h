#pragma once

#include <string>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A portal of the background's light: a rectangle in an opening of a room (a window, a door), through which an
    // image's or a sky's light comes in. It shows nothing and blocks nothing: the points in front of it send more of
    // the background's shadow rays through it, which lowers the noise in a room and leaves its light as it is. Its
    // middle, the angles in degrees about x, y and z (as an object's rotation) and its width and height: unturned it
    // lies in the xy plane and faces +z, the side of the room.
    struct PortalModel
    {
        std::string name;
        Float3 position{};
        Float3 rotation{};
        Float2 size{One<Float>()};

        // Compares every member (the vectors' == yield a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const PortalModel& other) const noexcept;
    };
}
