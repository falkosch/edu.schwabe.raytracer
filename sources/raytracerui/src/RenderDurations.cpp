#include "RenderDurations.h"
#include "stdafx.h"

namespace raytracerui
{
    void RenderDurations::add(const bool fullRender, const Float_64 seconds)
    {
        const auto kind = fullRender ? 1 : 0;
        averages[kind] = known[kind] ? 0.5 * (averages[kind] + seconds) : seconds;
        known[kind] = true;
    }

    Float_64 RenderDurations::average(const bool fullRender) const
    {
        return averages[fullRender ? 1 : 0];
    }

    bool RenderDurations::expectsSlowRender(const bool fullRender) const
    {
        const auto kind = fullRender ? 1 : 0;
        return known[kind] ? averages[kind] > SlowRenderSeconds : fullRender;
    }
}
