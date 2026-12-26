#pragma once

#include <shading.h>
#include <vectorization.h>

#include "raytracing/shading/brdf/ThinFilm.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    using namespace shading;
}

namespace raytracer::brdf
{
    using namespace vectorization;
    using namespace shading;

    // The Fresnel reflectance of a surface's specular lobe, one law for all it reflects (one microfacet BRDF): the
    // highlights of lights, the mirror and glossy reflections of other objects and the highlights that glossy rays find
    // at emitters. An opaque surface takes Schlick's approximation of its specular channel (F0), a measured metal's
    // less an edge term (F82-tint), a transmissive surface (a dielectric interface) the Fresnel reflectance of its
    // refraction indices (fresnelReflectance). The reflectance
    // channel weighs the whole lobe, clamped to [0, 1] (as OpenPBR's specular_weight), and so is F0 (a measured table
    // above 1 would reflect more light than arrives: such paths are never cut); a dielectric interface transmits
    // what its lobe doesn't reflect, except where it reflects totally (no light passes there, and the weight's share is
    // lost).
    class SpecularFresnel
    {
    public:
        // A lobe that reflects nothing
        SpecularFresnel() noexcept;

        // An opaque surface: the weight times Schlick's approximation of f0; nothing for an f0 of 0
        [[nodiscard]] static SpecularFresnel opaque(
            const spectral::SpectralVector& weight, const spectral::SpectralVector& f0
        ) noexcept;

        // An opaque surface whose reflectance at the cosine EdgeCosine (about 82 degrees) is f82 (a conductor's by the
        // exact equations): Schlick's curve less b cos (1 - cos)^6, b such that it meets f82 there (F82-tint: Kutz et
        // al. 2021, OpenPBR's metals; Schlick's curve for an f82 that is Schlick's there). A measured metal's curve
        // within 0.05 of the exact equations at every angle (Schlick's alone up to 0.19 above them near grazing
        // angles: aluminium, iron), its mean over the hemisphere within 0.4 %
        [[nodiscard]] static SpecularFresnel opaque(
            const spectral::SpectralVector& weight, const spectral::SpectralVector& f0,
            const spectral::SpectralVector& f82
        ) noexcept;

        // The cosine of F82-tint's edge, 1 / 7
        static constexpr auto EdgeCosine = static_cast<Float>(1.0 / 7.0);

        // A dielectric interface: the weight times the Fresnel reflectance of the indices, eta laid out as
        // RefractionIndices::refractionEta(etaI, etaT) gives it, with I the medium on the viewer's side
        [[nodiscard]] static SpecularFresnel
        dielectricInterface(const spectral::SpectralVector& weight, const Float4& eta) noexcept;

        // A dispersive dielectric interface: eta as dielectricInterface takes it for what is the same at every
        // wavelength (the albedo tables, the samples' angular terms), and each wavelength's etaI / etaT and etaT / etaI
        // for a facet's reflectance (reflectance), which reflects totally at some wavelengths and not at others
        [[nodiscard]] static SpecularFresnel dispersiveInterface(
            const spectral::SpectralVector& weight, const Float4& eta, const spectral::SpectralVector& etaItoT,
            const spectral::SpectralVector& etaTtoI
        ) noexcept;

        // This dielectric interface, dispersive or not, under a thin film (filmReflectance): its two sides' light
        // interferes, each wavelength's by its phase, in the highlights, reflections and refractions alike. The albedo
        // tables know no film: the albedos are the bare interface's, more by what the film reflects more of a smooth
        // surface (exact for one)
        [[nodiscard]] SpecularFresnel filmed(const ThinFilm& film) const noexcept;

        // The reflectance of a facet (or microfacet) towards the viewer per wavelength, from the cosine between its
        // normal on the viewer's side and the direction to the viewer (or to a light), in all lanes and clamped to
        // [0, 1]: the weight where a dielectric interface reflects totally
        [[nodiscard]] spectral::SpectralVector reflectance(const Float4& cosine) const noexcept;

        // The reflectance's angular part for 8 cosines at once, one per SIMD lane (the samples of a hit), the same at
        // every wavelength: Schlick's (1 - cos)^5 or the dielectric interface's Fresnel reflectance, and the edge
        // term cos (1 - cos)^6 (0 for a dielectric interface; only an edged lobe takes it). reflectanceOf gives the
        // reflectance per wavelength for one of them, as reflectance does for its cosine. A dispersive interface has
        // no part that is the same at every wavelength: its terms keep the cosines (clamped), and reflectanceOf
        // takes each wavelength's indices at them (a wavelength past its critical angle at a microfacet reflects
        // all there, where the d line's reflectance was less: at a rough exit near the critical angles), nor has one
        // under a film
        struct AngularTerm
        {
            Float main;
            Float edge;
            Float cosine;
        };
        struct AngularTerms
        {
            Float8 main;
            Float8 edge;
            Float8 cosines;

            [[nodiscard]] AngularTerm operator[](ASizeT lane) const noexcept;
        };
        [[nodiscard]] AngularTerms angularTerms(const Float8& cosines) const noexcept;
        [[nodiscard]] spectral::SpectralVector reflectanceOf(const AngularTerm& angularTerm) const noexcept;

        // A dielectric interface's reflectance per wavelength, each at a cosine of its own (a dispersive interface's
        // wavelengths, each refracting through a microfacet of its own), clamped as reflectance's
        [[nodiscard]] spectral::SpectralVector reflectanceAt(const spectral::SpectralVector& cosines) const noexcept;

        // The lobe's directional albedo per wavelength (SpecularAlbedo), multiple scattering compensated: what it
        // reflects of light from the direction at the cosine to the normal (or towards it, by reciprocity), for the
        // roughness (the GGX alpha)
        [[nodiscard]] spectral::SpectralVector directionalAlbedo(Float cosine, Float roughness) const noexcept;

        // The same for 8 cosines, one per lane: what doesn't depend on the wavelength for all of them at once
        // (albedoTerms: the tables' values), the albedo per wavelength of one lane from it (directionalAlbedoOf)
        struct AlbedoTerms
        {
            // Schlick's E_1 and E_5, or a dielectric interface's E_R / (E_R + E_T) and nothing (under a film the
            // cosines)
            Float8 first;
            Float8 second;
            // what Schlick's lobe loses between its microfacets per what it reflects: (1 - E_1) / E_1, 0 without E_1
            Float8 lost;
            // an edged lobe's E_6 (SpecularAlbedo), 0 for the others
            Float8 edge;
        };
        [[nodiscard]] AlbedoTerms albedoTerms(const Float8& cosines, Float roughness) const noexcept;
        [[nodiscard]] spectral::SpectralVector
        directionalAlbedoOf(const AlbedoTerms& terms, ASizeT lane) const noexcept;

        // The compensation of the multiple scattering between the microfacets that the single-scattering GGX lobe
        // loses (Turquin 2019), a factor on the lobe for the view direction at the cosine to the normal: 1 + F0 (1 -
        // E_1) / E_1 on an opaque surface (exact for F = 1, the white furnace), 1 / (E_R + E_T) for both lobes of a
        // dielectric interface; 1 for a mirror
        [[nodiscard]] spectral::SpectralVector multipleScattering(Float cosine, Float roughness) const noexcept;

        // Its cosine-weighted mean over the hemisphere: what it reflects of light from all directions alike
        [[nodiscard]] spectral::SpectralVector averageAlbedo(Float roughness) const noexcept;

        // Whether the lobe reflects: a weight above 0, and an F0 above 0 (opaque) or indices that differ (dielectric,
        // the film's among them)
        [[nodiscard]] bool reflects() const noexcept;

        // Whether the lobe is a dielectric interface's
        [[nodiscard]] bool isDielectric() const noexcept;

    private:
        spectral::SpectralVector weight;
        spectral::SpectralVector f0;
        // F82-tint's b per wavelength, where edged
        spectral::SpectralVector edge;
        Float4 eta;
        // the indices per wavelength of an interface whose reflectance has no part common to all (perWavelength): a
        // dispersive one's, or eta's in all lanes under a film
        spectral::SpectralVector etaItoT;
        spectral::SpectralVector etaTtoI;
        // the film's, as filmReflectance takes them, where it covers the interface
        spectral::SpectralVector filmPhases;
        Float filmRatioSquared;
        bool dielectric;
        bool edged;
        bool perWavelength;
        bool covered;
        // reflects(), set where the lobe is built: the hit's lights and each of their samples ask
        bool reflecting;

        SpecularFresnel(
            const spectral::SpectralVector& weight, const spectral::SpectralVector& f0, const Float4& eta,
            bool dielectric
        ) noexcept;

        // The interface's reflectance without the weight where it has indices per wavelength, at a cosine per
        // wavelength from 0 to 1: under its film or bare
        [[nodiscard]] spectral::SpectralVector
        spectralReflectance(const spectral::SpectralVector& cosines) const noexcept;

        // What the film adds to a smooth interface's reflectance per wavelength (negative where it takes from it)
        [[nodiscard]] spectral::SpectralVector filmDifference(Float cosine) const noexcept;

        // The bare interface's albedo at the cosine with that, where there is a film
        [[nodiscard]] spectral::SpectralVector
        albedoUnderFilm(const spectral::SpectralVector& bare, Float cosine) const noexcept;
    };
}
