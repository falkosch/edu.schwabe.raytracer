#pragma once

#include "../Shader.h"

namespace raytracer
{
    template <typename ContainmentType, typename IntersectionType, typename OutputType>
    class ConstShader final : public Shader<ContainmentType, IntersectionType, OutputType>
    {
        OutputType constant;

    public:
        explicit ConstShader(const OutputType& constantIn) noexcept : constant(constantIn)
        {
        }

        ~ConstShader() override = default;

        [[nodiscard]] OutputType sample(const ContainmentType&, const IntersectionType&) const noexcept override
        {
            return constant;
        }

        [[nodiscard]] const OutputType& getConstant() const noexcept
        {
            return constant;
        }
    };
}
