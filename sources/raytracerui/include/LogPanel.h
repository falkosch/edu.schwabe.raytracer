#pragma once

#include <logging.h>

#include <cstdint>
#include <vector>

namespace raytracerui
{
    // What the Log panel (F4) shows in its window: a button that clears the log's display buffer, then the buffer's
    // lines, coloured by their level, scrolling along with new ones while the view is at their end. It keeps a copy of
    // the lines and takes a new one only when the buffer changed (DisplayBuffer::revision), not every frame. The
    // lines of a message are rows of their own there: rows of one height, of which only those in view are drawn.
    class LogPanel
    {
    public:
        // Draws the button and the lines into the current window
        void draw(logging::DisplayBuffer& buffer);

        // Takes the buffer's lines anew where it changed since the last look; whether it did. The panel follows one
        // buffer: it tells a change by the buffer's revision alone.
        bool refresh(const logging::DisplayBuffer& buffer);

        // The rows as drawn: each line of the buffer's messages with its message's level
        [[nodiscard]] const std::vector<logging::DisplayLine>& rows() const noexcept;

    private:
        std::vector<logging::DisplayLine> shown;

        // The buffer's revision that the rows are of (a buffer without lines starts at 0)
        std::uint64_t revision{};
    };
}
