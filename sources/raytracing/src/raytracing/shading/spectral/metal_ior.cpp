#include "raytracing/shading/spectral/metal_ior.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    namespace
    {
        struct MetalConstants
        {
            Float n;
            Float k;
        };

        [[nodiscard]] MetalConstants getPlaceholderConstants(const Metal metal) noexcept
        {
            switch (metal)
            {
            case Metal::Cu: return {static_cast<Float>(0.27), static_cast<Float>(3.60)};
            case Metal::Au: return {static_cast<Float>(0.18), static_cast<Float>(3)};
            case Metal::Al: return {OneHalf<Float>(), static_cast<Float>(7.60)};
            case Metal::Fe: return {static_cast<Float>(2.87), static_cast<Float>(3.35)};
            case Metal::Ag: return {static_cast<Float>(0.05), static_cast<Float>(4)};
            }
            return {One<Float>(), static_cast<Float>(3)};
        }
    }

    ComplexIOR metalIOR(const Metal metal, const Float8& /*wavelengths*/) noexcept
    {
        const auto [n, k] = getPlaceholderConstants(metal);
        return ComplexIOR{Float8(n), Float8(k)};
    }
}
