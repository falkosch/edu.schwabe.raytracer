#pragma once

#include "LightSurface.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // Weighs the facets of a form light that lights by its facets (FacetEmitter, FacetTreeEmitter) by the brightness
    // of the surface's image on them, so that the shadow rays go to the bright ones more often (triangles by their
    // power with a texture): each facet's weight is half of 1 and half of the image's mean on it (at points spread
    // over it, by the form's texture coordinates there) per its mean over all facets. The mean is 1 over the facets'
    // area, and no weight is below a half: a facet whose bright texels the points missed keeps samples (the light
    // stays what it is, whatever the weights). Only where the facets' means have contrast (the mean of their squares
    // over the area at least minContrast times the squared mean, as LightSurface::spreadByImages): an image that is
    // dark but for a part of it. Else, and for other lights, the facets have no weights. Tells whether it set them.
    // The image varies within a facet as before: a few large facets (a box's) gain nothing.
    bool weighFacetsByImage(
        LightInfo& light, const LightSurface& surface, Float minContrast = static_cast<Float>(LightSurface::MinContrast)
    );
}
