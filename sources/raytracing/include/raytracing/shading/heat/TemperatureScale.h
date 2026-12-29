#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    namespace spectral
    {
        class SensorResponse;
    }

    // A thermal camera's calibration: the signal it has of a blackbody per its temperature and back, from 50 to 3000
    // kelvins. The temperature of a signal is the apparent one, a blackbody's that looks alike: the surface's own where
    // it reflects nothing
    class TemperatureScale
    {
    public:
        static constexpr auto Least = static_cast<Float>(50);
        static constexpr auto Most = static_cast<Float>(3000);

        explicit TemperatureScale(const spectral::SensorResponse& sensor);

        // The apparent temperatures (kelvins) of the signals, within Least and Most
        [[nodiscard]] Float8 temperatures(const Float8& signals) const noexcept;
        [[nodiscard]] Float temperature(Float signal) const noexcept;

        // A blackbody's signal at the kelvins (within Least and Most)
        [[nodiscard]] Float signal(Float kelvin) const noexcept;

    private:
        // The signals' logarithms evenly over the reciprocal temperatures from 1 / Most to 1 / Least, and the
        // reciprocal temperatures evenly over the logarithms from the highest signal's down: both close to straight
        // lines (Wien)
        std::vector<Float> logarithms;
        std::vector<Float> reciprocals;
    };
}
