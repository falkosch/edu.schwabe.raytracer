#include "raytracing/common/RefractionIndices.h"
#include "../../stdafx.h"

namespace raytracer
{
    const Float RefractionIndices::Caesium = static_cast<Float>(0.345);
    const Float RefractionIndices::Vacuum = One<Float>();
    const Float RefractionIndices::AirSTP = static_cast<Float>(1.000292);
    const Float RefractionIndices::Aluminium = static_cast<Float>(1.0972);
    const Float RefractionIndices::Tabaxir = static_cast<Float>(1.15);
    const Float RefractionIndices::Water = static_cast<Float>(1.333);
    const Float RefractionIndices::Glass = OneHalf<Float>();
    const Float RefractionIndices::Diamond = static_cast<Float>(2.42);

    const Float4 RefractionIndices::refractionEta(const Float indexA, const Float indexB) noexcept
    {
        return Float4(indexA / indexB, indexB / indexA, indexA, indexB);
    }
}