#include "scenemodel/SpotBarnDoorsModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        bool sameMembers(const SpotBarnDoorsModel& a, const SpotBarnDoorsModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [size, distance] = a;
            const auto& [otherSize, otherDistance] = b;
            return allTrue(size == otherSize) && distance == otherDistance;
        }
    }

    bool SpotBarnDoorsModel::operator==(const SpotBarnDoorsModel& other) const
    {
        return sameMembers(*this, other);
    }
}
