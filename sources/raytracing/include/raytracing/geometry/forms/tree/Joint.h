#pragma once

#include "Sprouts.h"
#include "TreeStems.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where 8 sprouts grow out of the stems that carry them, and the way those go there
    struct Joint
    {
        // On the stem's middle line, the line's direction and the stem's upper side
        Float3x8 point;
        Float3x8 along;
        Float3x8 upper;
        // How far along the stem, 0 at its base to 1 at its tip; and from its tip (0) to where the sprouts begin (1)
        Float8 place;
        Float8 fromTip;
        // The stem's radius there and at its base, and its length
        Float8 radius;
        Float8 stemRadius;
        Float8 stemLength;
        // Which of the places along the stem it is (a whorl shares one), and which of that whorl
        Float8 node;
        Float8 inWhorl;

        Joint(
            const TreeStems& stems, const Sprouts& sprouts, ASizeT first, UInt_32 perWhorl, Float bare
        ) noexcept;
    };
}
