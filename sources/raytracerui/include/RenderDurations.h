#pragma once

#include <vectorization.h>

namespace raytracerui
{
    using namespace vectorization;

    // The render times of the last fast previews and of the last full renders: a render whose kind was slow lately
    // shows its tiles while it runs, a fast one appears when it is done (so that quick previews don't flicker).
    class RenderDurations
    {
    public:
        // Renders that take longer count as slow (seconds)
        static constexpr Float_64 SlowRenderSeconds = 0.5;

        // A render of the kind took that long
        void add(bool fullRender, Float_64 seconds) noexcept;

        // The average of the kind's last renders, each weighing half as much as the one after it; 0 without any
        [[nodiscard]] Float_64 average(bool fullRender) const noexcept;

        // Whether the kind's next render is expected to take longer than SlowRenderSeconds, by the average. Without
        // a render of the kind so far, a full render is, a fast preview isn't.
        [[nodiscard]] bool expectsSlowRender(bool fullRender) const noexcept;

    private:
        // fast previews, full renders
        Float_64 averages[2]{};
        bool known[2]{};
    };
}
