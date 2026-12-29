#include "raytracing/shading/heat/SurfaceBalance.h"
#include "../../../stdafx.h"

namespace raytracer
{
    // Stefan and Boltzmann's constant (W / (m^2 K^4), CODATA 2018)
    static constexpr auto StefanBoltzmann = static_cast<Float>(5.670374e-8);

    // W / (m^2 K) that a body of the temperature radiates more per kelvin
    [[nodiscard]] static Float radiatedPerKelvin(const Float emissivity, const Float kelvin) noexcept
    {
        constexpr auto Four = static_cast<Float>(4);
        return Four * emissivity * StefanBoltzmann * kelvin * kelvin * kelvin;
    }

    void SurfaceBalance::setBuoyancy(const Float upwards, const Float share) noexcept
    {
        const auto tilt = vectorization::min(vectorization::abs(upwards), One<Float>());
        const auto free = share * static_cast<Float>(9.482) / (static_cast<Float>(7.283) - tilt);
        const auto held = share * static_cast<Float>(1.81) / (static_cast<Float>(1.382) + tilt);
        const auto facesUp = upwards > Zero<Float>();
        rising = facesUp ? free : held;
        sinking = facesUp ? held : free;
    }

    Float SurfaceBalance::temperature(const Float power) const noexcept
    {
        constexpr auto Four = static_cast<Float>(4);
        // what it would gain at the air's temperature
        const auto gain = power + conductance * (inside - air);
        if (gain == Zero<Float>())
        {
            return air;
        }
        const auto linear = convection + conductance;
        const auto radiation = emissivity * StefanBoltzmann;
        const auto airSquared = air * air;
        const auto warmer = gain > Zero<Float>();
        const auto buoyancy = warmer ? rising : sinking;
        if (!(linear + radiation + buoyancy > Zero<Float>()))
        {
            return air;
        }

        // Newton's steps on the gain less the losses, which grow ever faster with the distance from the air's
        // temperature: from beyond the root they come to it without passing it. Each loss alone would settle beyond it
        // (that of a colder body's radiation falls ever slower instead: a few steps more)
        constexpr auto Most = std::numeric_limits<Float>::max();
        const auto size = vectorization::abs(gain);
        const auto byContact = linear > Zero<Float>() ? size / linear : Most;
        const auto byFlow = buoyancy > Zero<Float>() ? std::pow(size / buoyancy, static_cast<Float>(0.75)) : Most;
        auto away = vectorization::min(byContact, byFlow);
        if (warmer && radiation > Zero<Float>())
        {
            away = vectorization::min(
                away, vectorization::sqrt(vectorization::sqrt(airSquared * airSquared + gain / radiation)) - air
            );
        }
        else if (!warmer)
        {
            // (none of the two settles above 0 K: from the air's temperature on where it radiates)
            constexpr auto NearlyAll = static_cast<Float>(0.9);
            away = away < air ? away : radiation > Zero<Float>() ? Zero<Float>() : NearlyAll * air;
        }
        auto kelvin = warmer ? air + away : air - away;
        constexpr auto Steps = 12;
        constexpr auto Tolerance = static_cast<Float>(1e-3);
        for (auto step = 0; step < Steps; ++step)
        {
            const auto squared = kelvin * kelvin;
            const auto difference = kelvin - air;
            const auto flow = buoyancy * std::cbrt(vectorization::abs(difference));
            const auto left =
                gain - (linear + flow) * difference - radiation * (squared * squared - airSquared * airSquared);
            constexpr auto FlowGrowth = static_cast<Float>(4.0 / 3.0);
            const auto change = left / (linear + FlowGrowth * flow + Four * radiation * squared * kelvin);
            kelvin = vectorization::max(kelvin + change, Zero<Float>());
            if (vectorization::abs(change) < Tolerance)
            {
                break;
            }
        }
        return kelvin;
    }

    Float SurfaceBalance::radiatedShare(const Float kelvin) const noexcept
    {
        const auto all = losses(kelvin);
        return all > Zero<Float>() ? radiatedPerKelvin(emissivity, kelvin) / all : Zero<Float>();
    }

    Float SurfaceBalance::airLosses(const Float kelvin) const noexcept
    {
        constexpr auto Least = static_cast<Float>(10);
        constexpr auto RootOfLeast = static_cast<Float>(2.154434690031884);
        const auto difference = kelvin - air;
        const auto flow = difference < Zero<Float>() ? sinking : rising;
        // (a branch: most surfaces are nearer than that, and the cube roots were 2 to 3 % of a thermal render)
        const auto size = vectorization::abs(difference);
        const auto root = size > Least ? std::cbrt(size) : RootOfLeast;
        return radiatedPerKelvin(emissivity, kelvin) + convection + flow * root;
    }

    Float SurfaceBalance::convected(const Float kelvin) const noexcept
    {
        constexpr auto Least = static_cast<Float>(10);
        constexpr auto RootOfLeast = static_cast<Float>(2.154434690031884);
        const auto difference = kelvin - air;
        const auto flow = difference < Zero<Float>() ? sinking : rising;
        const auto size = vectorization::abs(difference);
        return convection + flow * (size > Least ? std::cbrt(size) : RootOfLeast);
    }

    Float SurfaceBalance::losses(const Float kelvin) const noexcept
    {
        return airLosses(kelvin) + conductance;
    }
}
