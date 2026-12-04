#pragma once

#include <vectorization.h>

#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer::brdf
{
    using namespace vectorization;

    // The roughness (the GGX alpha) up to which a reflection is a mirror: one ray in the mirrored direction instead of
    // glossy samples, and area lights show by their emissive object instead of a highlight. The Float nearest to 0.02,
    // as a scene's roughness of 0.02 is in either precision (0.02f is less as a double)
    constexpr auto MirrorRoughness = static_cast<Float>(0.02);

    // Trowbridge-Reitz (GGX) normal distribution function
    [[nodiscard]] Float ggxD(Float NoH, Float alpha) noexcept;

    // Smith height-correlated geometry term for GGX
    [[nodiscard]] Float ggxG_smith(Float NoV, Float NoL, Float alpha) noexcept;

    // Smith height-correlated visibility term for GGX: G / (4 * NoV * NoL), with the NoV * NoL factor of G cancelled.
    // NoV and NoL must be positive.
    [[nodiscard]] Float ggxV_smith(Float NoV, Float NoL, Float alpha) noexcept;

    // Full GGX microfacet BRDF: D * G * F / (4 * NoV * NoL)
    // N, V, L are unit vectors; alpha is roughness^2; F0 is reflectance at normal incidence (RGB).
    Float4 evaluateGGX(const Float4& N, const Float4& V, const Float4& L, const Float4& F0, Float alpha) noexcept;

    // GGX microfacet BRDF without Fresnel: D * G / (4 * NoV * NoL). Takes the cosines of the normal with the view
    // direction, the light direction and the half vector, clamped to >= 0, so callers can reuse cosines they already
    // have (NoV is the same for every light, NoL is the Lambert term).
    [[nodiscard]] Float evaluateGGX_DG(Float NoV, Float NoL, Float NoH, Float alpha) noexcept;

    // Per-wavelength Schlick Fresnel: F0 and result are per-wavelength coefficients [0,1].
    // cosTheta is uniform across wavelengths (purely angular), passed as a SpectralVector so
    // callers can widen broadcast Float4 dot products directly without going through scalar.
    spectral::SpectralVector schlickFresnelSpectral(const spectral::SpectralVector& F0,
                                                    const spectral::SpectralVector& cosTheta) noexcept;

    // VNDF importance sampling (Heitz 2018): given surface normal N, view direction V,
    // roughness alpha, and two uniform random numbers xi (in xy), returns a sampled light direction.
    Float4 sampleGGX(const Float4& N, const Float4& V, const Float4& xi, Float alpha) noexcept;

    // The microfacet normal of sampleGGX: a normal of the GGX distribution of visible normals seen from V (Heitz 2018),
    // for rough refraction (Walter et al. 2007) as well as reflection
    Float4 sampleGGXNormal(const Float4& N, const Float4& V, const Float4& xi, Float alpha) noexcept;

    // Smith's masking function G1 of the GGX distribution for one direction, from its cosine to the normal (positive)
    [[nodiscard]] Float smithG1(Float cosine, Float alpha) noexcept;

    // The density per solid angle of the directions sampleGGX returns: G1(V) * D(H) / (4 * NoV) for the half vector H
    // of V and the direction. NoV must be positive; directions below the surface have a density too.
    [[nodiscard]] Float pdfGGX(Float NoV, Float NoH, Float alpha) noexcept;

    // The same terms for 8 directions at once, one per SIMD lane (the samples of a hit: its NoV and alpha are the same
    // in every lane), apart from the scalar ones by rounding. evaluateGGX_DG is 0 in the lanes whose NoL isn't
    // positive; the others are undefined in the lanes whose cosines aren't.
    Float8 ggxD(const Float8& NoH, Float alpha) noexcept;
    Float8 ggxG_smith(Float NoV, const Float8& NoL, Float alpha) noexcept;
    Float8 ggxV_smith(Float NoV, const Float8& NoL, Float alpha) noexcept;
    Float8 evaluateGGX_DG(Float NoV, const Float8& NoL, const Float8& NoH, Float alpha) noexcept;
    Float8 smithG1(const Float8& cosine, Float alpha) noexcept;
    Float8 pdfGGX(Float NoV, const Float8& NoH, Float alpha) noexcept;
}
