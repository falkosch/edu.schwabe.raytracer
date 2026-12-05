#pragma once

#include <chrono>
#include <vector>

namespace raytracer
{
    // How busy the threads are in a pass of the render (the irradiance records of a level, the first round, the
    // adaptive rounds, the denoising, the whole trace): per thread the time until it left the pass's loop, and the
    // process's CPU time over the pass's wall time. finish() logs them: the threads' busy times (min, mean, max),
    // the imbalance (the busiest thread's time over the mean), the tail (from the first thread done to the last) and
    // the cores busy on average. A pass without threadDone() calls logs its time and cores only. Not enabled
    // (RaytraceBaseParameters::logPassLoad), it measures and logs nothing.
    class PassLoad
    {
    public:
        PassLoad(const char* name, bool enabled);

        // The pass begins (before its parallel region, or inside it by one thread while the others wait)
        void start() noexcept;

        // A thread of the pass's parallel region left its loop (before it waits for the others at a barrier)
        void threadDone() noexcept;

        // The pass is over, all threads done: logs the pass
        void finish() const;

    private:
        using Clock = std::chrono::steady_clock;

        struct ThreadDone
        {
            Clock::time_point time;
            bool done{};
        };

        const char* name;
        bool enabled;
        Clock::time_point started;
        double cpuSecondsStarted;
        std::vector<ThreadDone> threads;
    };
}
