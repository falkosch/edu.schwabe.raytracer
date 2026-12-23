#include "csg_benchmarks.h"
#include "deformation_benchmarks.h"
#include "intersection_benchmarks.h"
#include "mesh_benchmarks.h"
#include "mesh_memory_benchmarks.h"
#include "scene_benchmarks.h"

#include <intrin.h>
#include <logging.h>
#include <windows.h>

#include <array>
#include <charconv>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;

namespace
{
    [[nodiscard]] UInt_64 measureCPUClockFrequency() noexcept
    {
        LARGE_INTEGER frequency, startTime, stopTime;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&startTime);
        stopTime.QuadPart = startTime.QuadPart + (frequency.QuadPart << 2);

        const auto start = __rdtsc();
        while (startTime.QuadPart < stopTime.QuadPart)
        {
            QueryPerformanceCounter(&startTime);
        }
        const auto stop = __rdtsc();

        return (stop - start) >> 2;
    }

    // Pins the thread to the given logical processor, or to the first one the process may use. Returns the index.
    [[nodiscard]] int pinToSingleCore(const int requestedCore)
    {
        const auto thisProcess = GetCurrentProcess();
        DWORD_PTR processAffinityMask{}, systemAffinityMask{};
        GetProcessAffinityMask(thisProcess, &processAffinityMask, &systemAffinityMask);

        auto core = 0;
        DWORD_PTR singleCoreMask = 1;
        if (requestedCore >= 0)
        {
            core = requestedCore;
            singleCoreMask = DWORD_PTR{1} << requestedCore;
        }
        else
        {
            while (singleCoreMask && !(singleCoreMask & processAffinityMask))
            {
                singleCoreMask <<= 1;
                ++core;
            }
        }

        SetThreadAffinityMask(GetCurrentThread(), singleCoreMask);
        return core;
    }

    struct Options
    {
        bool runIntersections = true;
        bool runMeshes = true;
        bool runScenes = true;
        bool runDeformations = true;
        bool runCSG = true;
        bool runMemory = true;
        ASizeT meshRepetitions = 15;
        int core = -1;
        std::vector<std::string> meshFiles;
    };

    constexpr auto Usage = "usage: benchmarks [--data=<dir>] "
        "[--only=intersections|meshes|scenes|deformations|csg|memory] "
        "[--repetitions=<n>] [--core=<n>] [--mesh=<file>]...";

    template <typename T>
    [[nodiscard]] bool parseNumber(const std::string_view value, T& out)
    {
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), out);
        return error == std::errc() && end == value.data() + value.size();
    }

    // Returns false and logs the reason on invalid arguments. --data changes the working directory, because the mesh
    // files are resolved relative to it (like in the UI).
    [[nodiscard]] bool parseOptions(const int argc, char* argv[], Options& options)
    {
        constexpr std::string_view dataPrefix = "--data=";
        constexpr std::string_view repetitionsPrefix = "--repetitions=";
        constexpr std::string_view corePrefix = "--core=";
        constexpr std::string_view meshPrefix = "--mesh=";

        for (auto i = 1; i < argc; ++i)
        {
            if (const auto argument = std::string_view(argv[i]); argument.starts_with(dataPrefix))
            {
                const auto directory = std::filesystem::path(argument.substr(dataPrefix.size()));
                auto error = std::error_code();
                std::filesystem::current_path(directory, error);
                if (error)
                {
                    Log.error([d = directory.string(), m = error.message()]
                    {
                        auto message = "Cannot change to data directory " + d;
                        message += ": ";
                        message += m;
                        return message;
                    });
                    return false;
                }
            }
            else if (argument == "--only=intersections")
            {
                options.runMemory = false;
                options.runMeshes = false;
                options.runScenes = false;
                options.runDeformations = false;
                options.runCSG = false;
            }
            else if (argument == "--only=meshes")
            {
                options.runMemory = false;
                options.runIntersections = false;
                options.runScenes = false;
                options.runDeformations = false;
                options.runCSG = false;
            }
            else if (argument == "--only=scenes")
            {
                options.runMemory = false;
                options.runIntersections = false;
                options.runMeshes = false;
                options.runDeformations = false;
                options.runCSG = false;
            }
            else if (argument == "--only=deformations")
            {
                options.runMemory = false;
                options.runIntersections = false;
                options.runMeshes = false;
                options.runScenes = false;
                options.runCSG = false;
            }
            else if (argument == "--only=csg")
            {
                options.runMemory = false;
                options.runIntersections = false;
                options.runMeshes = false;
                options.runScenes = false;
                options.runDeformations = false;
            }
            else if (argument == "--only=memory")
            {
                options.runIntersections = false;
                options.runMeshes = false;
                options.runScenes = false;
                options.runDeformations = false;
                options.runCSG = false;
            }
            else if (argument.starts_with(repetitionsPrefix))
            {
                if (!parseNumber(argument.substr(repetitionsPrefix.size()), options.meshRepetitions) ||
                    options.meshRepetitions == 0)
                {
                    Log.error([a = std::string(argument)] { return "Invalid repetition count: " + a; });
                    return false;
                }
            }
            else if (argument.starts_with(corePrefix))
            {
                DWORD_PTR processAffinityMask{}, systemAffinityMask{};
                GetProcessAffinityMask(GetCurrentProcess(), &processAffinityMask, &systemAffinityMask);
                if (!parseNumber(argument.substr(corePrefix.size()), options.core) || options.core < 0 ||
                    options.core >= static_cast<int>(sizeof(DWORD_PTR) * 8) ||
                    !(processAffinityMask & (DWORD_PTR{1} << options.core)))
                {
                    Log.error([a = std::string(argument)] { return "Invalid or unavailable core: " + a; });
                    return false;
                }
            }
            else if (argument.starts_with(meshPrefix))
            {
                options.meshFiles.emplace_back(argument.substr(meshPrefix.size()));
            }
            else
            {
                Log.error([a = std::string(argument)] { return "Unknown argument " + a + "\n" + Usage; });
                return false;
            }
        }

        if (options.meshFiles.empty())
        {
            options.meshFiles = {"meshes/teapot.off", "meshes/dragon2.off"};
        }
        return true;
    }
}

int main(const int argc, char* argv[])
{
    logging::Logger::instance().start();

    auto options = Options();
    if (!parseOptions(argc, argv, options))
    {
        logging::Logger::instance().stop();
        return 1;
    }

    // At normal priority: with the high priority class, the threads that build a tree together take ten times as long.
    if (options.runScenes)
    {
        benchmarks::runSceneBenchmarks(options.meshRepetitions);
    }
    if (options.runDeformations)
    {
        benchmarks::runDeformationBenchmarks(options.meshFiles, options.meshRepetitions);
    }
    if (options.runCSG)
    {
        benchmarks::runCSGBenchmarks();
    }
    if (options.runMemory)
    {
        benchmarks::runMeshMemoryBenchmarks(options.meshFiles);
    }
    if (!options.runIntersections && !options.runMeshes)
    {
        logging::Logger::instance().stop();
        return 0;
    }

    // less preemption and fewer migrations of the timed thread
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    const auto core = pinToSingleCore(options.core);
    Log.info([core] { return "Pinned to logical processor " + std::to_string(core); });

    const auto cpuFrequency = measureCPUClockFrequency();
    Log.info([cpuFrequency] { return "CPU clock frequency: " + std::to_string(cpuFrequency) + " Hz"; });

    const std::array rayCasts = {
        RayCast(
            Ray(Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()), OneZ<Float4>()),
            cullingOrientationToMask(-1), Zero<Size2>(), static_cast<Float>(5)
        ),
        RayCast(
            Ray(Float4(Zero<Float>(), Zero<Float>(), Two<Float>(), One<Float>()),
                Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>())),
            cullingOrientationToMask(-1), Zero<Size2>(), static_cast<Float>(5)
        ),
        RayCast(
            Ray(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()),
                Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>())),
            cullingOrientationToMask(-1), Zero<Size2>(), static_cast<Float>(5)
        ),
        RayCast(
            Ray(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()),
                Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())),
            cullingOrientationToMask(-1), Zero<Size2>(), static_cast<Float>(5)
        )
    };

    if (options.runIntersections)
    {
        constexpr ASizeT iterations{100000000};
        benchmarks::runIntersectionBenchmarks(rayCasts, iterations);
    }

    if (options.runMeshes)
    {
        benchmarks::runMeshBenchmarks(options.meshFiles, options.meshRepetitions);
    }

    logging::Logger::instance().stop();
    return 0;
}
