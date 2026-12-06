#pragma once

namespace raytracer
{
    // How a CSG node combines its two operands
    enum class CSGOperation
    {
        // Inside either
        Union,

        // Inside both
        Intersection,

        // Inside the first but not the second
        Difference,
    };
}
