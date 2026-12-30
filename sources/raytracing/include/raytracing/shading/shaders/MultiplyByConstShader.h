#pragma once

#include "../Shader.h"

namespace raytracer
{
    template <typename ContainmentType, typename IntersectionType, typename OutputType, typename OtherShader>
    class MultiplyByConstShader : public Shader<ContainmentType, IntersectionType, OutputType>
    {
        OutputType constant;

        const OtherShader* otherShader;

    public:
        MultiplyByConstShader(const OutputType& constantIn, const OtherShader& otherShaderIn) noexcept
            : constant(constantIn), otherShader(&otherShaderIn)
        {
        }

        ~MultiplyByConstShader() override = default;

        [[nodiscard]] OutputType
        sample(const ContainmentType& containment, const IntersectionType& intersection) const noexcept override
        {
            return constant * otherShader->sample(containment, intersection);
        }

        [[nodiscard]] bool samplesImage() const noexcept override
        {
            return otherShader->samplesImage();
        }

        [[nodiscard]] bool takesWidth() const noexcept override
        {
            return otherShader->takesWidth();
        }

        [[nodiscard]] const OutputType& getConstant() const noexcept
        {
            return constant;
        }

        [[nodiscard]] const OtherShader& getOtherShader() const noexcept
        {
            return *otherShader;
        }
    };
}
