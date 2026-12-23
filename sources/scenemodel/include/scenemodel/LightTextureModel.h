#pragma once

#include "LightTextureMode.h"

#include <vectorization.h>

#include <array>
#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // The images on a box, disc or tube light's glowing surface (files of data/textures: scene-linear ones as they
    // are, the others decoded from sRGB), whose colours colour the light: a disc's in its square and a tube's around
    // its side (`image`), a box's one per emitting face (`faces`, in the order of LightModel::faceBit's bits: -x, +x,
    // -y, +y, -z, +z; upright as seen from outside, the top's as seen from above with -z up, the bottom's from below
    // with +z up; a rectangle's, a box without an extent along an axis, is its emitting face's, the positive one's
    // where both emit). An empty name is no image: the surface glows plainly. `rotation` turns the images on the
    // surface, in degrees: counterclockwise as seen from outside about each face's middle (in the face's coordinates:
    // a quarter turn fits a rectangle's image to it again; what a turned image doesn't cover is black), a tube's
    // about its axis. A form light's `image` lies on its form by the form's texture coordinates (as a material's
    // texture does), repeated; its rotation shifts it along u, a full turn once around.
    struct LightTextureModel
    {
        static constexpr ASizeT FaceCount = 6;

        std::string image;
        std::array<std::string, FaceCount> faces{};
        LightTextureMode mode{LightTextureMode::Distribute};
        Float rotation{};

        [[nodiscard]] bool operator==(const LightTextureModel& other) const = default;
    };
}
