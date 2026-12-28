#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where a ray's line enters or leaves a solid (a Span): the distance along it, and what the form needs to tell the
    // intersection there (Form::spanIntersection)
    struct SpanBound
    {
        // How many bits operands has, for the operands of all CSG forms from the outermost one down to the form
        static constexpr ASizeT OperandBits = 32;

        Float distance;

        // The form's own number of the surface there (a cone's side or cap, a solid's face); 0 where the form tells the
        // surface by the point
        UInt_32 surface;

        // The operands of the CSG forms from the outermost one down to the form, the outermost one's in the lowest
        // bits: a node's in one bit (0 for the first operand, 1 for the second), a layer's index in as many as its
        // operands need (Form::getOperandBits)
        UInt_32 operands;

        // Whether the normal there points into the form: a subtracted operand's surface bounds the difference from
        // outside it
        bool flipped;

        // Whether the surface is cut out there (a closed mesh's cutouts, Mesh::setCutout): the solid begins or ends
        // there all the same, but a ray sees no surface and goes on to the next bound
        bool cutOut;
    };
}
