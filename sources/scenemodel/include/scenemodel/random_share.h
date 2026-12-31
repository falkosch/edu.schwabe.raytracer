#pragma once

#include <vectorization.h>

namespace scenemodel
{
    // A random number from 0 to below 1 of a seed, one per use; the same with every compiler
    [[nodiscard]] vectorization::Float
    randomShare(vectorization::UInt_32 seed, vectorization::UInt_32 use) noexcept;
}
