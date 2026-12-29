#include "scenemodel/metal_spectra.h"
#include "../stdafx.h"

#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/spectral/metal_ior.h>

#include <array>

namespace scenemodel
{
    namespace
    {
        using raytracer::spectral::Metal;

        // Metal's values, Cu to Ag
        constexpr ASizeT MetalCount = 5;
        static_assert(static_cast<ASizeT>(Metal::Ag) + 1 == MetalCount);

        using MetalTables = std::array<std::shared_ptr<const SpectrumTable>, MetalCount>;

        [[nodiscard]] MetalTables tablesAt(const Float cosine)
        {
            MetalTables tables;
            for (auto metal = Zero<ASizeT>(); metal < MetalCount; ++metal)
            {
                tables[metal] = std::make_shared<const SpectrumTable>(SpectrumTable{
                    {}, raytracer::spectral::MetalTableFirst, raytracer::spectral::MetalTableStep,
                    raytracer::spectral::metalReflectances(static_cast<Metal>(metal), cosine)
                });
            }
            return tables;
        }

        [[nodiscard]] MetalTables tablesBeyondAt(const Float cosine)
        {
            MetalTables tables;
            for (auto metal = Zero<ASizeT>(); metal < MetalCount; ++metal)
            {
                tables[metal] = std::make_shared<const SpectrumTable>(SpectrumTable{
                    {}, raytracer::spectral::MetalBeyondFirst, raytracer::spectral::MetalBeyondStep,
                    raytracer::spectral::metalReflectancesBeyond(static_cast<Metal>(metal), cosine)
                });
            }
            return tables;
        }
    }

    std::shared_ptr<const SpectrumTable> metalReflectance(const Metal metal)
    {
        static const auto tables = tablesAt(One<Float>());
        return tables[static_cast<ASizeT>(metal)];
    }

    std::shared_ptr<const SpectrumTable> metalEdgeReflectance(const Metal metal)
    {
        static const auto tables = tablesAt(raytracer::brdf::SpecularFresnel::EdgeCosine);
        return tables[static_cast<ASizeT>(metal)];
    }

    std::shared_ptr<const SpectrumTable> metalReflectanceBeyond(const Metal metal)
    {
        static const auto tables = tablesBeyondAt(One<Float>());
        return tables[static_cast<ASizeT>(metal)];
    }

    std::shared_ptr<const SpectrumTable> metalEdgeReflectanceBeyond(const Metal metal)
    {
        static const auto tables = tablesBeyondAt(raytracer::brdf::SpecularFresnel::EdgeCosine);
        return tables[static_cast<ASizeT>(metal)];
    }
}
