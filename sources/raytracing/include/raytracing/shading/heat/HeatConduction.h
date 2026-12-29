#pragma once

#include <vectorization.h>

#include <limits>

namespace raytracer
{
    using namespace vectorization;

    // How the heat that a surface takes up spreads into the material behind it and along it, by the equation of heat
    // conduction. A surface follows what warms it late: what it has at a time is the mean of what it took up before,
    // each moment weighed by the density of its step response's delays, and of a moment t seconds ago the heat has
    // spread by a normal distribution of the variance 2 diffusivity t along each axis of the surface (the equation
    // separates into the directions along a flat surface and across it). So its temperature is an expectation, which
    // the samples of the light it absorbs take (Raytracer::absorbedLight): each at a delay of its own and a point that
    // the delay puts beside the hit. A stone wall in the evening still has the noon's sun, and the edge of a shadow is
    // as soft as the heat had time to walk
    struct HeatConduction
    {
        // W / (m K); 0: each point settles by itself and at once
        Float conductivity{};

        // The volume's heat capacity, J / (m^3 K)
        Float capacity{};

        // How deep the material goes behind the surface, in metres, with nothing beyond that takes its heat: a sheet's
        // half where both of its sides lose heat. Infinite: solid, as deep as the heat gets
        Float thickness{std::numeric_limits<Float>::infinity()};

        [[nodiscard]] bool conducts() const noexcept;

        // How far heat gets (m^2 / s): the conductivity per the capacity
        [[nodiscard]] Float diffusivity() const noexcept;

        // The seconds within which the surface has taken up the shares (0 to less than 1) of what warms it since then:
        // the inverse of its step response, for a surface that loses the watts per square metre and kelvin (above 0) to
        // the air and by its radiation. Of a deep material 1 - erfcx(x), x^2 the time per that in which the losses
        // equal the heat's way inwards (Carslaw and Jaeger 1959, 2.5), with a tail so long that a part of what stone
        // has is older than a day; a thin one warms as a whole, 1 - exp(-t losses / (capacity thickness)). One in
        // between follows the faster: the first until the heat has reached its back, then the second
        [[nodiscard]] Float8 delays(const Float8& shares, Float losses) const noexcept;

        // How far the heat has spread along the surface after the seconds: the standard deviation per axis, in metres
        [[nodiscard]] Float8 spreads(const Float8& seconds) const noexcept;

        // What a surface follows of a wave of what warms it, 1 + 0i a surface without inertia: (the part in step with
        // it, the part a quarter of a period behind it: above 0), for the angular frequency (1 / s) and the losses. The
        // exact response, 1 / (1 + effusivity sqrt(i w) tanh(sqrt(i w / diffusivity) thickness) / losses)
        [[nodiscard]] Float2 response(Float angularFrequency, Float losses) const noexcept;

        // The share of what the other side of a sheet takes up in the temperature of this one, both losing as much: 1/2
        // through a metal sheet, near 0 through a thick wall (0 with an infinite thickness, here that of all of it)
        [[nodiscard]] Float farShare(Float losses) const noexcept;
    };
}
