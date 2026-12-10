#pragma once

#include <array>
#include <cstddef>

namespace raytracer::sky
{
    // The spectral sky and solar radiance models of Hosek and Wilkie (2012, 2013), version 1.4a: their coefficients
    // as they publish them (3-clause BSD, see hosek_wilkie_data.cpp), in their order, per band of 320 to 720 nm, 40 nm
    // apart. Radiances in W / (m^2 sr nm).
    inline constexpr std::size_t HosekWilkieBands = 11;

    // The sky's 9 parameters at 6 control points of the solar elevation, for 10 turbidities (1 to 10) and 2 ground
    // albedos (0 and 1): [albedo][turbidity][control point][parameter]
    extern const std::array<std::array<double, 1080>, HosekWilkieBands> HosekWilkieConfigurations;

    // The sky's radiance scale at the same 6 control points: [albedo][turbidity][control point]
    extern const std::array<std::array<double, 120>, HosekWilkieBands> HosekWilkieRadiances;

    // The sun's direct radiance by the solar elevation: 45 cubic pieces per turbidity, each piece's coefficients from
    // the cubic one down to the constant: [turbidity][piece][coefficient]
    extern const std::array<std::array<double, 1800>, HosekWilkieBands> HosekWilkieSolarRadiances;

    // The limb darkening's polynomial of degree 5 in the cosine across the solar disc, from the constant up
    extern const std::array<std::array<double, 6>, HosekWilkieBands> HosekWilkieLimbDarkening;
}
