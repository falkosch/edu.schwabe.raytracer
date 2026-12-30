#pragma once

#include "NoiseShape.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Fractal noise with its gradient, all octaves in the lanes of one gradientNoise: up to MaxOctaves cost what one
    // costs. Octave i has features of the size 1 / 2^i and weighs gain^i. Each octave lies turned and shifted another
    // way, so that neither the cells' axes nor the corners show, where the noise of every octave would be 0 together.
    class OctaveNoise final
    {
    public:
        static constexpr ASizeT MaxOctaves = Float8::SIZE;

        // octaves: from 1 to MaxOctaves (taken into that range)
        OctaveNoise(UInt_32 seed, ASizeT octaves, Float gain, NoiseShape shape) noexcept;

        // The gradient of the noise at the point (x, y, z) and its value (w): 0 on average, two deviations reach from
        // -1/2 to 1/2. width: the diameter over which it is the mean, about: an octave fades as its features get as
        // small as that. All 0 where none is left (from VanishingWidth on), without a look at the noise.
        [[nodiscard]] Float4 at(const Float4& point, Float width = Zero<Float>()) const noexcept;

        // From this width on nothing is left of the noise, in units of its largest features
        static constexpr auto VanishingWidth = static_cast<Float>(2.5);

    private:
        // the axes of each octave's cells in the point's space, times its frequency, and where its origin lies
        Float3x8 axesX;
        Float3x8 axesY;
        Float3x8 axesZ;
        Float3x8 origins;
        // the octaves' weights, scaled to the values' range
        Float8 weights;
        UInt8_32 seeds;
        NoiseShape shape;
    };
}
