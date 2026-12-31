#include "raytracing/geometry/forms/landscape/LevelClearing.h"
#include "../../../../stdafx.h"

#include <algorithm>

namespace raytracer
{
    bool LevelClearing::operator==(const LevelClearing& other) const noexcept
    {
        // stops compiling when a member is added
        const auto& [outlineA, marginA, blendA, heightA] = *this;
        const auto& [outlineB, marginB, blendB, heightB] = other;
        return marginA == marginB && blendA == blendB && heightA == heightB
            && std::ranges::equal(outlineA, outlineB, [](const Float2& a, const Float2& b) { return allTrue(a == b); });
    }
}
