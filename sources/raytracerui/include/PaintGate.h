#pragma once

namespace raytracerui
{
    // Lets one paint of a window run at a time. A panel of the frame that is being drawn may run the window's messages
    // (a file dialog's loop does), and a paint among them would begin a second frame within the first: ImGui has one
    // frame at a time. Such a paint is refused, and the one that runs is told at its end to paint once more
    class PaintGate
    {
    public:
        // Whether the paint may run (then leave() ends it); if not, one runs already and will be told
        [[nodiscard]] bool enter() noexcept;

        // Ends the paint that entered; whether another one was refused meanwhile: the window is to be painted again
        [[nodiscard]] bool leave() noexcept;

    private:
        bool painting{false};
        bool refused{false};
    };
}
