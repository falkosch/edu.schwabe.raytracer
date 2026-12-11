#pragma once

#include "glass.h"
#include "wavelengths.h"

#include <array>

namespace raytracer::spectral
{
    using namespace vectorization;

    // How a dielectric's refraction index varies with the wavelength, relative to its index n_d at the helium d line
    // (587.56 nm): n(lambda) = n_d + (n_d - 1) curve(lambda), so that the material's Abbe number
    // V_d = (n_d - 1) / (n_F - n_C) stays what the law gives whatever n_d is. A named glass's curve is its Sellmeier
    // fit's (its own n_d gives its indices exactly: refractiveindex.info's database, CC0; SCHOTT's Zemax catalog
    // 2017-01-20b for N-BK7, F2 and SF11, Daimon and Masumura 2007 for water at 20 degrees Celsius, Peter 1923 for
    // diamond), any other's Cauchy's n = A + B / lambda^2 of the Abbe number. None by default: one index at every
    // wavelength.
    class Dispersion
    {
    public:
        // The wavelengths of the Fraunhofer lines the Abbe number takes (nm): the d, F and C lines
        static constexpr auto LambdaD = static_cast<Float>(587.5618);
        static constexpr auto LambdaF = static_cast<Float>(486.1327);
        static constexpr auto LambdaC = static_cast<Float>(656.2725);

        // No dispersion
        Dispersion() noexcept;

        // Cauchy's law of the Abbe number; none for an Abbe number of 0 or less
        [[nodiscard]] static Dispersion abbe(Float abbeNumber) noexcept;

        // The glass's Sellmeier law
        [[nodiscard]] static Dispersion of(Glass glass) noexcept;

        // The glass's index n_d
        [[nodiscard]] static Float indexOf(Glass glass) noexcept;

        // The glass's Abbe number V_d = (n_d - 1) / (n_F - n_C)
        [[nodiscard]] static Float abbeNumberOf(Glass glass) noexcept;

        // The Abbe number at or below which Cauchy's law gives a material of index nd an index of 0 or less within the
        // visible range (LAMBDA_MIN to LAMBDA_MAX: at its long end above an index of 1, at its short end below it); 0
        // for an index of 1, which doesn't disperse
        [[nodiscard]] static Float leastAbbeNumber(Float nd) noexcept;

        // The indices n_d at which Cauchy's law of the Abbe number keeps every visible index above 0: above x and below
        // y (infinity where the Abbe number is large enough for any index above 1)
        [[nodiscard]] static Float2 indexRangeOf(Float abbeNumber) noexcept;

        // Whether the index varies with the wavelength
        [[nodiscard]] bool disperses() const noexcept;

        // Whether every index of a material of index nd from LAMBDA_MIN to LAMBDA_MAX lies above 0: the law's domain
        // (indexRange). At an index of 0 or less nothing refracts, and the Fresnel equations reflect more than all
        // light: paths gain light at every reflection, and the rays in a prism multiplied without end
        [[nodiscard]] bool keepsIndicesPositive(Float nd) const noexcept;

        // The indices n_d at which the law keeps every visible index above 0: above x and below y (infinity where none
        // is too large). The indices rise or fall steadily with the wavelength, so the ends decide: from 0 on without
        // dispersion
        [[nodiscard]] Float2 indexRange() const noexcept;

        // The indices at the wavelengths (nm) of a material whose index is nd at the d line; within the law's domain
        // (keepsIndicesPositive) for a refraction
        [[nodiscard]] SpectralVector indicesAt(Float nd, const Float8& wavelengths) const noexcept;

    private:
        enum class Law { None, Cauchy, Sellmeier };

        Law law;
        // Cauchy: 1 / (V_d (1 / lambda_F^2 - 1 / lambda_C^2)), in square micrometres
        Float cauchyScale;
        // Sellmeier: n^2 = 1 + sum B_i lambda^2 / (lambda^2 - C_i), up to four terms in the lanes (lambda in
        // micrometres), and its own n_d with 1 / (n_d - 1)
        std::array<Float, 4> b;
        std::array<Float, 4> c;
        Float sellmeierD;
        Float rcpSellmeierD;
        // indexRange, from the law's curve at the ends of the visible range
        Float2 domain;

        void setDomain() noexcept;
    };
}
