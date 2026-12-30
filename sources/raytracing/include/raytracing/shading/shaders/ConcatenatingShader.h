#pragma once

#include "../Shader.h"

namespace raytracer
{
    template <
        typename ContainmentType, typename IntersectionType, typename OutputType, typename ConcatenationFunctor,
        typename LeftShader, typename RightShader>
    class ConcatenatingShader : public Shader<ContainmentType, IntersectionType, OutputType>
    {
    public:
        ConcatenatingShader(ConcatenationFunctor concat, const LeftShader& left, const RightShader& right) noexcept
            : concat(concat), left(&left), right(&right)
        {
        }

        ~ConcatenatingShader() override = default;

        [[nodiscard]] OutputType
        sample(const ContainmentType& containment, const IntersectionType& intersection) const noexcept override
        {
            return concat(left->sample(containment, intersection), right->sample(containment, intersection));
        }

        [[nodiscard]] bool samplesImage() const noexcept override
        {
            return left->samplesImage() || right->samplesImage();
        }

        [[nodiscard]] bool takesWidth() const noexcept override
        {
            return left->takesWidth() || right->takesWidth();
        }

        [[nodiscard]] const ConcatenationFunctor& getConcat() const noexcept
        {
            return concat;
        }

        [[nodiscard]] const LeftShader& getLeft() const noexcept
        {
            return *left;
        }

        [[nodiscard]] const RightShader& getRight() const noexcept
        {
            return *right;
        }

    protected:
        ConcatenationFunctor concat;
        const LeftShader* left;
        const RightShader* right;
    };
}
