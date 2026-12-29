#include "raytracing/shading/heat/SurfaceBalance.h"
#include "../../../stdafx.h"

namespace raytracer
{
    // Stefan and Boltzmann's constant (W / (m^2 K^4), CODATA 2018)
    static constexpr auto StefanBoltzmann = static_cast<Float>(5.670374e-8);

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
        if (!(linear + radiation > Zero<Float>()))
        {
            return air;
        }

        // Newton's steps on the gain less the losses, which fall ever faster with the temperature: from above the root
        // they come down to it without passing it. Each loss alone would settle above it
        auto kelvin = air;
        if (gain > Zero<Float>())
        {
            const auto byRadiation =
                radiation > Zero<Float>()
                    ? vectorization::sqrt(vectorization::sqrt(airSquared * airSquared + gain / radiation))
                    : std::numeric_limits<Float>::max();
            const auto byContact = linear > Zero<Float>() ? air + gain / linear : std::numeric_limits<Float>::max();
            kelvin = vectorization::min(byRadiation, byContact);
        }
        constexpr auto Steps = 8;
        constexpr auto Tolerance = static_cast<Float>(1e-3);
        for (auto step = 0; step < Steps; ++step)
        {
            const auto squared = kelvin * kelvin;
            const auto left =
                gain - linear * (kelvin - air) - radiation * (squared * squared - airSquared * airSquared);
            const auto change = left / (linear + Four * radiation * squared * kelvin);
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
        constexpr auto Four = static_cast<Float>(4);
        const auto radiation = Four * emissivity * StefanBoltzmann * kelvin * kelvin * kelvin;
        const auto losses = radiation + convection + conductance;
        return losses > Zero<Float>() ? radiation / losses : Zero<Float>();
    }
}
