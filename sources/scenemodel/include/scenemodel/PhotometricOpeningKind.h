#pragma once

namespace scenemodel
{
    // What a photometric light's luminous opening is (PhotometricOpeningModel)
    enum class PhotometricOpeningKind
    {
        // none: the light is a point
        Point,
        // the opening its profile's file gives, at a scale
        Profile,
        // a rectangle of a size
        Rectangle,
        // an ellipse of a size, a circle where its two sizes are the same
        Ellipse,
    };
}
