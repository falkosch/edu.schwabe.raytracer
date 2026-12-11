#include "shading/fresnel_reflectance.h"

namespace shading
{
    using vectorization::max;
    using vectorization::min;
    using vectorization::sqrt;

    namespace
    {
        // ((a - b) / (a + b))^2, 0 where both are 0 (equal indices at a grazing angle, the limit of the interface that
        // reflects nothing)
        template <typename Vector>
        [[nodiscard]] Vector squaredRatio(const Vector& a, const Vector& b) noexcept
        {
            const auto sum = a + b;
            return select(sum > Zero<Vector>(), sqr((a - b) / sum), Zero<Vector>());
        }

        // The exact Fresnel equations for unpolarized light, the mean of the s- and p-polarized reflectances
        //   Rs = ((n1 cos_i - n2 cos_t) / (n1 cos_i + n2 cos_t))^2
        //   Rp = ((n1 cos_t - n2 cos_i) / (n1 cos_t + n2 cos_i))^2
        // divided by n1 (eta's x is n1 / n2, y is n2 / n1), cos_t from Snell's law; 1 beyond the critical angle, where
        // cos_t^2 is negative. Lane-wise, for the cosines of a Float4 or of a Float8.
        template <typename Vector>
        [[nodiscard]] Vector exactFresnel(const Vector& cosI, const Vector& etaItoT, const Vector& etaTtoI) noexcept
        {
            const auto etaItoTMulCosI = etaItoT * cosI;
            const auto cosSqrT = One<Vector>() - multiplySub(etaItoT, etaItoT, etaItoTMulCosI * etaItoTMulCosI);
            const auto cosT = sqrt(max(cosSqrT, Zero<Vector>()));
            const auto rs = squaredRatio(cosI, etaTtoI * cosT);
            const auto rp = squaredRatio(cosT, etaTtoI * cosI);
            const auto reflectance = Half<Vector>() * (rs + rp);
            return select(cosSqrT < Zero<Vector>(), One<Vector>(), reflectance);
        }

        Float4 exactFresnel(const Float4& cosI, const Float4& eta) noexcept
        {
            return exactFresnel(cosI, xxxx(eta), yyyy(eta));
        }
    }

    Float4 fresnelReflectance(const bool totalInternalReflection, const Float4& negNdotI, const Float4& eta) noexcept
    {
        // entering less dense material and TIR is the case
        if (const auto enteringLessDense = !!isNegative(wwww(eta) - zzzz(eta));
            totalInternalReflection & enteringLessDense)
        {
            return One<Float4>();
        }
        return exactFresnel(min(max(negNdotI, Zero<Float4>()), One<Float4>()), eta);
    }

    Float4 fresnelReflectance(const Float4& incident, const Float4& normal, const Float4& eta) noexcept
    {
        const auto NdotI = dotv(normal, incident);
        const auto refracted = refractEta(incident, normal, NdotI, xxxx(eta));
        return fresnelReflectance(allTrue3(!refracted), -NdotI, eta);
    }

    Float4 fresnelReflectance(const Float4& negNdotI, const Float4& eta) noexcept
    {
        return exactFresnel(min(max(negNdotI, Zero<Float4>()), One<Float4>()), eta);
    }

    Float8 fresnelReflectance(const Float8& negNdotI, const Float4& eta) noexcept
    {
        return exactFresnel(min(max(negNdotI, Zero<Float8>()), One<Float8>()), Float8(xxxx(eta)), Float8(yyyy(eta)));
    }

    Float8 fresnelReflectance(const Float8& negNdotI, const Float8& etaItoT, const Float8& etaTtoI) noexcept
    {
        return exactFresnel(min(max(negNdotI, Zero<Float8>()), One<Float8>()), etaItoT, etaTtoI);
    }
}
