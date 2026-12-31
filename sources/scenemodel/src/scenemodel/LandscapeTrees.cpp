#include "scenemodel/LandscapeTrees.h"
#include "../stdafx.h"

#include <algorithm>

namespace scenemodel
{
    bool LandscapeTrees::operator==(const LandscapeTrees& other) const noexcept
    {
        const auto& [ownFalling, ownTrunks] = *this;
        const auto& [otherFalling, otherTrunks] = other;
        return ownFalling == otherFalling
            && std::ranges::equal(ownTrunks, otherTrunks, [](const Float2& a, const Float2& b)
            {
                return allTrue(a == b);
            });
    }
}
