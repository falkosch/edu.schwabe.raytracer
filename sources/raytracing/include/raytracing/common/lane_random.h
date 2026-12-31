#pragma once

#include <vectorization.h>

namespace raytracer
{
    // The random numbers of 8 parts of what a seed generates (a tree, the plants on a landscape) by their seeds, one per
    // use: from 0 to below 1, from -1 to below 1. The same with every compiler
    [[nodiscard]] vectorization::Float8
    laneRandom(const vectorization::UInt8_32& seeds, vectorization::UInt_32 use) noexcept;
    [[nodiscard]] vectorization::Float8
    laneVariation(const vectorization::UInt8_32& seeds, vectorization::UInt_32 use) noexcept;
}
