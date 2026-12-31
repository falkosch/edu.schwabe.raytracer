#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The light that the air gives by itself at night, 87 km up: by day the sun splits its molecules, and at night they
    // join again. Its radiance at the wavelengths (nm) from the height above the horizon (the direction's sine, 0 or
    // more) through clear air of the turbidity, in a sky's scale (skyExposure): 22 magnitudes per square arcsecond at
    // the zenith in the colours of the dark sky over Paranal (Patat 2003, a mean over each band: its green line at 558
    // nm isn't one here). The layer is seen the longer the lower the direction (van Rhijn 1921), and the air takes the
    // more of it: brightest about 10 degrees above the horizon
    [[nodiscard]] Float8 airglow(Float height, Float turbidity, const Float8& wavelengths) noexcept;

    // Its parts for a ray that knows what the air lets through (airTransmittance): the layer's radiance straight up
    // without the air before it, and how many times longer than that a way through it is
    [[nodiscard]] Float8 airglowLayer(Float turbidity, const Float8& wavelengths) noexcept;
    [[nodiscard]] Float airglowLength(Float height) noexcept;

    // Its luminance
    [[nodiscard]] Float airglowLuminance(Float height, Float turbidity) noexcept;
}
