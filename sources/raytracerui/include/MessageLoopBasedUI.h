#pragma once

#include <windows.h>

namespace raytracerui
{
    class MessageLoopBasedUI
    {
    public:
        virtual ~MessageLoopBasedUI();

        [[nodiscard]] virtual WPARAM run() = 0;
    };
}
