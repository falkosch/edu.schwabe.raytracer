#pragma once

#include <functional>

namespace raytracerui
{
    // Asks before an action drops a scene's edits that aren't saved (another scene opened, the window closed): a
    // modal question in the frame's ImGui, which lets the edits go or keeps the scene. Reload needs none: its button
    // names what it does
    class DiscardPrompt
    {
    public:
        // What opens another scene or closes the window; whether it changed the scene
        using Action = std::function<bool()>;

        // Runs the action at once where nothing is edited (its result); else draw() asks first
        bool request(bool edited, Action action);

        // Draws the question while one is open, in the window it is called in. The action's result in the frame in
        // which the user lets the edits go
        bool draw();

        // Whether a question is open
        [[nodiscard]] bool isOpen() const noexcept;

        // The question's title, and its buttons
        static constexpr const char* Title = "Unsaved edits";
        static constexpr const char* Discard = "Discard edits";
        static constexpr const char* Keep = "Cancel";

    private:
        Action pending;
        bool opening{};
    };
}
