#include "raytracing/PassLoad.h"

#include <algorithm>
#include <cstdio>
#include <logging.h>
#include <omp.h>
#include <string>

#include <windows.h>

static const auto Log = logging::scope("Raytracer");

namespace raytracer
{
    namespace
    {
        // the process's CPU time, kernel and user, of all its threads
        [[nodiscard]] double processCpuSeconds() noexcept
        {
            FILETIME creation, exit, kernel, user;
            if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user))
            {
                return 0.0;
            }
            const auto ticks = [](const FILETIME& time)
            {
                return (static_cast<unsigned long long>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
            };
            // 100 ns each
            return static_cast<double>(ticks(kernel) + ticks(user)) * 1e-7;
        }
    }

    PassLoad::PassLoad(const char* const nameIn, const bool enabledIn)
        : name(nameIn), enabled(enabledIn), started(), cpuSecondsStarted(),
          threads(enabledIn ? static_cast<size_t>(omp_get_max_threads()) : size_t{0})
    {
        start();
    }

    void PassLoad::start() noexcept
    {
        if (!enabled)
        {
            return;
        }
        cpuSecondsStarted = processCpuSeconds();
        started = Clock::now();
    }

    void PassLoad::threadDone() noexcept
    {
        const auto thread = static_cast<size_t>(omp_get_thread_num());
        if (thread < threads.size())
        {
            threads[thread].time = Clock::now();
            threads[thread].done = true;
        }
    }

    void PassLoad::finish()
    {
        if (!enabled)
        {
            return;
        }
        const auto seconds = [](const Clock::duration duration)
        {
            return std::chrono::duration<double>(duration).count();
        };
        const auto wall = seconds(Clock::now() - started);
        const auto cpu = processCpuSeconds() - cpuSecondsStarted;

        auto count = 0;
        auto busyMin = 0.0, busyMax = 0.0, busySum = 0.0;
        for (const auto& thread : threads)
        {
            if (!thread.done)
            {
                continue;
            }
            const auto busy = seconds(thread.time - started);
            busyMin = count == 0 ? busy : std::min(busyMin, busy);
            busyMax = std::max(busyMax, busy);
            busySum += busy;
            ++count;
        }

        char text[256];
        auto length = std::snprintf(text, sizeof(text), "Pass %s: %.4fs", name, wall);
        if (count > 0)
        {
            const auto busyMean = busySum / count;
            length += std::snprintf(
                text + length, sizeof(text) - static_cast<size_t>(length),
                ", %d threads busy %.4f/%.4f/%.4fs (min/mean/max), imbalance %.2f, tail %.4fs", count, busyMin,
                busyMean, busyMax, busyMean > 0.0 ? busyMax / busyMean : 1.0, busyMax - busyMin
            );
        }
        std::snprintf(
            text + length, sizeof(text) - static_cast<size_t>(length), ", %.1f cores busy (%.3fs CPU)",
            wall > 0.0 ? cpu / wall : 0.0, cpu
        );
        Log.info([message = std::string(text)] { return message; });
    }
}
