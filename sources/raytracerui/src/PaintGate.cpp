#include "stdafx.h"
#include "PaintGate.h"

namespace raytracerui
{
    bool PaintGate::enter() noexcept
    {
        if (painting)
        {
            refused = true;
            return false;
        }
        painting = true;
        return true;
    }

    bool PaintGate::leave() noexcept
    {
        painting = false;
        const auto again = refused;
        refused = false;
        return again;
    }
}
