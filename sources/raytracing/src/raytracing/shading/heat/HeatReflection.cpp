#include "raytracing/shading/heat/HeatReflection.h"

#include "raytracing/shading/brdf/SpecularFresnel.h"

#include <shading.h>

#include <cmath>

namespace raytracer
{
    using vectorization::clamp;
    using vectorization::min;

    namespace
    {
        // Schlick's (1 - mu)^5 and the edge term's mu (1 - mu)^6 at F82-tint's edge, mu = 1 / 7, and the means of both
        // over the hemisphere, weighed by the cosine
        constexpr auto EdgeSchlickTerm = static_cast<Float>(7776.0 / 16807.0);
        constexpr auto EdgeTerm = static_cast<Float>(46656.0 / 823543.0);
        constexpr auto MeanSchlickTerm = static_cast<Float>(1.0 / 21.0);
        constexpr auto MeanEdgeTerm = static_cast<Float>(1.0 / 126.0);

        [[nodiscard]] Float schlickEdge(const Float f0) noexcept
        {
            return multiplyAdd(One<Float>() - f0, EdgeSchlickTerm, f0);
        }

        // What a smooth lobe reflects of heat from all directions
        [[nodiscard]] Float meanReflectance(const Float f0, const Float edge) noexcept
        {
            return f0 + (One<Float>() - f0) * MeanSchlickTerm - (schlickEdge(f0) - edge) / EdgeTerm * MeanEdgeTerm;
        }
    }

    Float HeatReflection::metalEdge(const Float emissivity) noexcept
    {
        const auto schlick = schlickEdge(One<Float>() - emissivity);
        if (!(emissivity > Zero<Float>()))
        {
            return schlick;
        }
        // The emissivity 4 n / ((n + 1)^2 + n^2), solved for n
        const auto half = Two<Float>() - emissivity;
        const auto discriminant = half * half - Two<Float>() * emissivity * emissivity;
        if (discriminant < Zero<Float>())
        {
            return schlick;
        }
        const auto index = Float8((half + std::sqrt(discriminant)) / (Two<Float>() * emissivity));
        return min(x1(shading::conductorReflectance(Float8(brdf::SpecularFresnel::EdgeCosine), index, index)), schlick);
    }

    HeatReflection HeatReflection::of(const HeatProperties& properties, const Float metalness) noexcept
    {
        const auto emissivity = clamp(properties.emissivity, Zero<Float>(), One<Float>());
        const auto f0 = min(One<Float>() - emissivity, properties.specular);
        const auto passed = One<Float>() - f0;
        const auto diffusion = passed > emissivity ? One<Float>() - emissivity / passed : Zero<Float>();

        // (branches: few materials are metals, and of those most have no other part)
        HeatReflection reflection;
        reflection.specular = f0;
        reflection.diffusion = diffusion;
        reflection.edge = properties.metal ? metalEdge(emissivity) : schlickEdge(f0);
        reflection.edged = properties.metal;
        // (without a lobe, no Schlick term: SpecularFresnel::opaque)
        reflection.emissivity = f0 > Zero<Float>()
            ? (One<Float>() - meanReflectance(f0, reflection.edge)) * (One<Float>() - diffusion)
            : emissivity;
        if (metalness > Zero<Float>())
        {
            const auto metalEmissivity = clamp(properties.metalEmissivity, Zero<Float>(), One<Float>());
            const auto metalF0 = One<Float>() - metalEmissivity;
            const auto edge = metalEdge(metalEmissivity);
            const auto rest = One<Float>() - metalness;
            reflection.specular = reflection.specular * rest + metalF0 * metalness;
            reflection.diffusion = reflection.diffusion * rest;
            reflection.edge = reflection.edge * rest + edge * metalness;
            reflection.edged = true;
            reflection.emissivity =
                reflection.emissivity * rest + (One<Float>() - meanReflectance(metalF0, edge)) * metalness;
        }
        return reflection;
    }
}
