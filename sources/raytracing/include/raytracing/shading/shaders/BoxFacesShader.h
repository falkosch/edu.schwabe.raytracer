#pragma once

#include "../Shader.h"

#include <bit>

namespace raytracer
{
    // A box in two values by its faces: one on the faces of the mask, the other elsewhere. The face is the one of the
    // intersection's model-space normal (msSurfaceNormal, along one of the box's axes); the mask has the bit
    // 2 * axis + 1 for the face at the axis's positive end and 2 * axis for the negative one, as LightInfo::faceBit: a box
    // light's emitter emits from the light's emitting faces only.
    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class BoxFacesShader final : public Shader<ContainmentType, IntersectionType, OutputType>
    {
        UInt_32 faces;
        OutputType onFaces;
        OutputType elsewhere;

    public:
        BoxFacesShader(const UInt_32 facesIn, const OutputType& onFacesIn, const OutputType& elsewhereIn) noexcept
            : faces(facesIn), onFaces(onFacesIn), elsewhere(elsewhereIn)
        {
        }

        ~BoxFacesShader() override = default;

        [[nodiscard]] OutputType
        sample(const ContainmentType&, const IntersectionType& intersection) const noexcept override
        {
            // the axis of the normal's largest component (the first of equal ones, z if none compares), and its side:
            // from the lanes' bits of two comparisons
            const auto& normal = intersection.msSurfaceNormal;
            const auto magnitude = abs(normal);
            const auto largest = (static_cast<UInt_32>(isNegative(magnitude == max3v(magnitude))) & 7u) | 4u;
            const auto axis = static_cast<UInt_32>(std::countr_zero(largest));
            const auto positive = (static_cast<UInt_32>(isNegative(normal > Zero<Float4>())) >> axis) & 1u;
            const auto bit = 1u << (2u * axis + positive);
            return (faces & bit) != 0u ? onFaces : elsewhere;
        }

        [[nodiscard]] UInt_32 getFaces() const noexcept
        {
            return faces;
        }
    };
}
