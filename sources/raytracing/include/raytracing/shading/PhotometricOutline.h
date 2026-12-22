#pragma once

namespace raytracer
{
    // What a luminaire's luminous opening is seen along the luminaire's axis (PhotometricOpening)
    enum class PhotometricOutline
    {
        // a point, or an opening that stands along the axis: nothing across it
        None,
        Rectangle,
        // a circle where its two extents are the same
        Ellipse,
    };
}
