#pragma once

#include "PhotometricOpeningKind.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The luminous opening of a photometric light: none (the light is a point: hard shadows, no luminaire to see),
    // the one its profile's file gives (LM-63's luminous opening in metres, times the scale: the scene's units per
    // metre; a point where the file gives none), or a rectangle or an ellipse of the size, flat across the light's
    // axis: its full size along the light's side u (the profile's plane C = 0) and along v. Each point of the opening
    // sends the profile's light, so far away the light is the same, with soft shadows and less light close to it.
    // With a height (along the axis, around the light's position) the rectangle is a box with luminous sides, the
    // ellipse a cylinder, and an ellipsoid has its three sizes: every point of the solid that a direction sees sends
    // the profile's light there per the area the solid shows. A profile's opening has the height of its file.
    // The opening is black from where the profile sends no light; with a `glow` it shows at least that share of its
    // brightest direction's radiance (a luminaire's diffuser, which still glows from the side): what is seen of it,
    // not the light it sends.
    struct PhotometricOpeningModel
    {
        PhotometricOpeningKind kind{PhotometricOpeningKind::Point};
        Float scale{One<Float>()};
        Float2 size{static_cast<Float>(0.2)};
        Float height{};
        Float glow{};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const PhotometricOpeningModel& other) const noexcept;
    };
}
