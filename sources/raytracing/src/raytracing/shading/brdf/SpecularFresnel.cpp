#include "raytracing/shading/brdf/SpecularFresnel.h"

#include "raytracing/shading/spectral/spectrum.h"

#include <array>
#include <cassert>

namespace raytracer::brdf
{
    using vectorization::max;
    using vectorization::min;

    namespace
    {
        // Schlick's (1 - mu)^5 and the edge term's mu (1 - mu)^6 at F82-tint's edge, mu = 1 / 7
        constexpr auto EdgeSchlickTerm = static_cast<Float>(7776.0 / 16807.0);
        constexpr auto EdgeTerm = static_cast<Float>(46656.0 / 823543.0);

        // Points of a mean over the hemisphere weighed by the cosine, by their squared cosines, and their shares
        struct HemispherePoint
        {
            Float squaredCosine;
            Float share;
        };
        constexpr std::array HemispherePoints{
            HemispherePoint{static_cast<Float>(0.0694318442), static_cast<Float>(0.1739274226)},
            HemispherePoint{static_cast<Float>(0.3300094782), static_cast<Float>(0.3260725774)},
            HemispherePoint{static_cast<Float>(0.6699905218), static_cast<Float>(0.3260725774)},
            HemispherePoint{static_cast<Float>(0.9305681558), static_cast<Float>(0.1739274226)}
        };

        [[nodiscard]] spectral::SpectralVector clampReflectance(const spectral::SpectralVector& reflectance) noexcept
        {
            return min(max(reflectance, Zero<spectral::SpectralVector>()), One<spectral::SpectralVector>());
        }
    }

    SpecularFresnel::SpecularFresnel() noexcept
        : SpecularFresnel(Zero<spectral::SpectralVector>(), Zero<spectral::SpectralVector>(), One<Float4>(), false)
    {
    }

    SpecularFresnel::SpecularFresnel(
        const spectral::SpectralVector& weight, const spectral::SpectralVector& f0, const Float4& eta,
        const bool dielectric
    ) noexcept
        : weight(min(max(weight, Zero<spectral::SpectralVector>()), One<spectral::SpectralVector>())),
          f0(min(max(f0, Zero<spectral::SpectralVector>()), One<spectral::SpectralVector>())),
          edge(Zero<spectral::SpectralVector>()), eta(eta), etaItoT(One<spectral::SpectralVector>()),
          etaTtoI(One<spectral::SpectralVector>()), filmPhases(Zero<spectral::SpectralVector>()),
          filmRatioSquared(One<Float>()), dielectric(dielectric), edged(false), perWavelength(false), covered(false),
          reflecting(
              spectral::spectralMax(this->weight) > Zero<Float>()
              && (dielectric ? z(eta) != w(eta) : spectral::spectralMax(this->f0) > Zero<Float>())
          )
    {
    }

    SpecularFresnel SpecularFresnel::opaque(
        const spectral::SpectralVector& weight, const spectral::SpectralVector& f0
    ) noexcept
    {
        // an F0 of 0 is no specular lobe: Schlick's (1 - cos)^5 would still reflect at grazing angles
        const auto reflecting = spectral::spectralMax(f0) > Zero<Float>();
        return {reflecting ? weight : Zero<spectral::SpectralVector>(), f0, One<Float4>(), false};
    }

    SpecularFresnel SpecularFresnel::opaque(
        const spectral::SpectralVector& weight, const spectral::SpectralVector& f0, const spectral::SpectralVector& f82
    ) noexcept
    {
        auto lobe = opaque(weight, f0);
        // b = (Schlick's reflectance at the edge - f82) / (mu (1 - mu)^6)
        const auto schlickAtEdge = multiplyAdd(
            One<spectral::SpectralVector>() - lobe.f0, spectral::SpectralVector(EdgeSchlickTerm), lobe.f0
        );
        lobe.edge = (schlickAtEdge - f82) / spectral::SpectralVector(EdgeTerm);
        lobe.edged = true;
        return lobe;
    }

    SpecularFresnel SpecularFresnel::dielectricInterface(
        const spectral::SpectralVector& weight, const Float4& eta
    ) noexcept
    {
        return {weight, Zero<spectral::SpectralVector>(), eta, true};
    }

    SpecularFresnel SpecularFresnel::dispersiveInterface(
        const spectral::SpectralVector& weight, const Float4& eta, const spectral::SpectralVector& etaItoT,
        const spectral::SpectralVector& etaTtoI
    ) noexcept
    {
        auto lobe = dielectricInterface(weight, eta);
        lobe.etaItoT = etaItoT;
        lobe.etaTtoI = etaTtoI;
        lobe.perWavelength = true;
        return lobe;
    }

    SpecularFresnel SpecularFresnel::filmed(const ThinFilm& film) const noexcept
    {
        assert(dielectric);
        auto lobe = *this;
        if (!perWavelength)
        {
            lobe.etaItoT = spectral::SpectralVector(x(eta));
            lobe.etaTtoI = spectral::SpectralVector(y(eta));
            lobe.perWavelength = true;
        }
        // the film's index and phases by the medium on the viewer's side
        const auto etaI = z(eta);
        lobe.filmRatioSquared = sqr(film.index / etaI);
        lobe.filmPhases = film.phases * spectral::SpectralVector(etaI);
        lobe.covered = true;
        lobe.reflecting = spectral::spectralMax(weight) > Zero<Float>() && (etaI != w(eta) || film.index != etaI);
        return lobe;
    }

    spectral::SpectralVector SpecularFresnel::spectralReflectance(
        const spectral::SpectralVector& cosines
    ) const noexcept
    {
        // a branch: the film's cosine costs more than the bare interface's reflectance
        return covered
                   ? filmReflectance(
                       cosines, etaItoT, etaTtoI, spectral::SpectralVector(filmRatioSquared), filmPhases
                   )
                   : fresnelReflectance(cosines, etaItoT, etaTtoI);
    }

    spectral::SpectralVector SpecularFresnel::filmDifference(const Float cosine) const noexcept
    {
        const auto cosines = spectral::SpectralVector(cosine);
        return spectralReflectance(cosines) - fresnelReflectance(cosines, etaItoT, etaTtoI);
    }

    spectral::SpectralVector SpecularFresnel::albedoUnderFilm(
        const spectral::SpectralVector& bare, const Float cosine
    ) const noexcept
    {
        return covered ? clampReflectance(bare + filmDifference(cosine)) : bare;
    }

    spectral::SpectralVector SpecularFresnel::reflectance(const Float4& cosine) const noexcept
    {
        const auto clamped = min(max(cosine, Zero<Float4>()), One<Float4>());
        if (perWavelength)
        {
            return weight * spectralReflectance(spectral::SpectralVector(clamped));
        }
        if (dielectric)
        {
            return weight * spectral::SpectralVector(fresnelReflectance(clamped, eta));
        }
        const auto schlick = schlickFresnelSpectral(f0, spectral::SpectralVector(clamped));
        if (edged)
        {
            // less b cos (1 - cos)^6 (the cosine in all lanes)
            const auto oneMinusCos = One<Float4>() - clamped;
            const auto edgeTerm = clamped * sqr(sqr(oneMinusCos) * oneMinusCos);
            return weight * (schlick - edge * spectral::SpectralVector(edgeTerm));
        }
        return weight * schlick;
    }

    SpecularFresnel::AngularTerm SpecularFresnel::AngularTerms::operator[](const ASizeT lane) const noexcept
    {
        return {main[lane], edge[lane], cosines[lane]};
    }

    SpecularFresnel::AngularTerms SpecularFresnel::angularTerms(const Float8& cosines) const noexcept
    {
        const auto clamped = min(max(cosines, Zero<Float8>()), One<Float8>());
        if (perWavelength)
        {
            // each wavelength's reflectance at the cosine: reflectanceOf
            return {Zero<Float8>(), Zero<Float8>(), clamped};
        }
        if (dielectric)
        {
            return {fresnelReflectance(clamped, eta), Zero<Float8>(), clamped};
        }
        const auto oneMinusCos = One<Float8>() - clamped;
        const auto schlick = sqr(sqr(oneMinusCos)) * oneMinusCos;
        // the edge term for every lobe (two products): reflectanceOf takes it only where the lobe has an edge
        return {schlick, schlick * oneMinusCos * clamped, clamped};
    }

    spectral::SpectralVector SpecularFresnel::reflectanceAt(const spectral::SpectralVector& cosines) const noexcept
    {
        assert(dielectric);
        const auto clamped = min(max(cosines, Zero<spectral::SpectralVector>()), One<spectral::SpectralVector>());
        if (perWavelength)
        {
            return weight * spectralReflectance(clamped);
        }
        return weight * fresnelReflectance(clamped, eta);
    }

    spectral::SpectralVector SpecularFresnel::reflectanceOf(const AngularTerm& angularTerm) const noexcept
    {
        if (perWavelength)
        {
            return weight * spectralReflectance(spectral::SpectralVector(angularTerm.cosine));
        }
        const auto term = spectral::SpectralVector(angularTerm.main);
        if (dielectric)
        {
            return weight * term;
        }
        const auto schlick = multiplyAdd(One<spectral::SpectralVector>() - f0, term, f0);
        if (edged)
        {
            return weight * (schlick - edge * spectral::SpectralVector(angularTerm.edge));
        }
        return weight * schlick;
    }

    spectral::SpectralVector SpecularFresnel::directionalAlbedo(
        const Float cosine, const Float roughness
    ) const noexcept
    {
        const auto& tables = SpecularAlbedo::tables();
        if (dielectric)
        {
            // E_R / (E_R + E_T)
            const auto lobes = tables.dielectric(cosine, roughness, eta);
            const auto sum = xxxx(lobes) + yyyy(lobes);
            const auto bare = select(sum > Zero<Float4>(), xxxx(lobes) / sum, Zero<Float4>());
            return weight * albedoUnderFilm(spectral::SpectralVector(bare), cosine);
        }
        // (F0 E_1 + (1 - F0) E_5) (1 + F0 (1 - E_1) / E_1), from one lookup
        const auto schlick = tables.schlick(cosine, roughness);
        const auto schlickTerm = spectral::SpectralVector(yyyy(schlick));
        auto singleScattering = multiplyAdd(f0, spectral::SpectralVector(xxxx(schlick)) - schlickTerm, schlickTerm);
        if (edged)
        {
            // less b E_6
            singleScattering = singleScattering - edge * spectral::SpectralVector(wwww(schlick));
        }
        const auto E1 = xxxx(schlick);
        const auto lost = select(E1 > Zero<Float4>(), (One<Float4>() - E1) / E1, Zero<Float4>());
        return weight * singleScattering
            * multiplyAdd(f0, spectral::SpectralVector(lost), One<spectral::SpectralVector>());
    }

    SpecularFresnel::AlbedoTerms SpecularFresnel::albedoTerms(
        const Float8& cosines, const Float roughness
    ) const noexcept
    {
        const auto& tables = SpecularAlbedo::tables();
        AlbedoTerms terms;
        if (dielectric)
        {
            Float8 ER, ET;
            tables.dielectric(cosines, roughness, eta, ER, ET);
            const auto sum = ER + ET;
            terms.first = select(sum > Zero<Float8>(), ER / sum, Zero<Float8>());
            if (covered)
            {
                terms.second = cosines;
            }
            return terms;
        }
        tables.schlick(cosines, roughness, terms.first, terms.second);
        terms.lost = select(terms.first > Zero<Float8>(), (One<Float8>() - terms.first) / terms.first, Zero<Float8>());
        terms.edge = edged ? tables.schlickEdge(cosines, roughness) : Zero<Float8>();
        return terms;
    }

    spectral::SpectralVector SpecularFresnel::directionalAlbedoOf(
        const AlbedoTerms& terms, const ASizeT lane
    ) const noexcept
    {
        if (dielectric)
        {
            return weight * albedoUnderFilm(spectral::SpectralVector(terms.first[lane]), terms.second[lane]);
        }
        // as directionalAlbedo
        const auto E1 = terms.first[lane];
        const auto schlickTerm = spectral::SpectralVector(terms.second[lane]);
        auto singleScattering = multiplyAdd(f0, spectral::SpectralVector(E1) - schlickTerm, schlickTerm);
        if (edged)
        {
            singleScattering = singleScattering - edge * spectral::SpectralVector(terms.edge[lane]);
        }
        return weight * singleScattering
            * multiplyAdd(f0, spectral::SpectralVector(terms.lost[lane]), One<spectral::SpectralVector>());
    }

    spectral::SpectralVector SpecularFresnel::multipleScattering(
        const Float cosine, const Float roughness
    ) const noexcept
    {
        const auto& tables = SpecularAlbedo::tables();
        if (dielectric)
        {
            // 1 / (E_R + E_T)
            const auto lobes = tables.dielectric(cosine, roughness, eta);
            const auto sum = xxxx(lobes) + yyyy(lobes);
            return spectral::SpectralVector(select(sum > Zero<Float4>(), One<Float4>() / sum, One<Float4>()));
        }
        // 1 + F0 (1 - E_1) / E_1
        const auto E1 = xxxx(tables.schlick(cosine, roughness));
        const auto lost = select(E1 > Zero<Float4>(), (One<Float4>() - E1) / E1, Zero<Float4>());
        return multiplyAdd(f0, spectral::SpectralVector(lost), One<spectral::SpectralVector>());
    }

    spectral::SpectralVector SpecularFresnel::averageAlbedo(const Float roughness) const noexcept
    {
        const auto& tables = SpecularAlbedo::tables();
        if (dielectric)
        {
            const auto bare = spectral::SpectralVector(xxxx(tables.averageDielectric(roughness, eta)));
            if (!covered)
            {
                return weight * bare;
            }
            // the mean of the film's difference over the hemisphere, by the squared cosines (even in them, as the
            // projected solid angle is): Gauss and Legendre's four points
            auto difference = Zero<spectral::SpectralVector>();
            for (const auto& [squaredCosine, share] : HemispherePoints)
            {
                difference += spectral::SpectralVector(share) * filmDifference(vectorization::sqrt(squaredCosine));
            }
            return weight * clampReflectance(bare + difference);
        }
        // the means of F0 E_1 + (1 - F0) E_5 + F0^2 (1 - E_1) + F0 (1 - F0) E_5 (1 - E_1) / E_1
        const auto averages = tables.averageSchlick(roughness);
        const auto E1 = spectral::SpectralVector(xxxx(averages));
        const auto E5 = spectral::SpectralVector(yyyy(averages));
        const auto compensatedTerm = spectral::SpectralVector(zzzz(averages));
        const auto oneMinusF0 = One<spectral::SpectralVector>() - f0;
        const auto linear = multiplyAdd(f0, E1, oneMinusF0 * E5);
        const auto quadratic = f0 * multiplyAdd(f0, One<spectral::SpectralVector>() - E1, oneMinusF0 * compensatedTerm);
        if (edged)
        {
            // less b (E_6 + F0 E_6 (1 - E_1) / E_1)
            const auto E6 = spectral::SpectralVector(wwww(averages));
            const auto compensatedEdge = spectral::SpectralVector(tables.averageEdge(roughness));
            return weight * (linear + quadratic - edge * multiplyAdd(f0, compensatedEdge, E6));
        }
        return weight * (linear + quadratic);
    }

    bool SpecularFresnel::reflects() const noexcept
    {
        return reflecting;
    }

    bool SpecularFresnel::isDielectric() const noexcept
    {
        return dielectric;
    }
}
