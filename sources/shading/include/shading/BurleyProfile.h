#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // The reflectance profile of subsurface scattering by "normalized diffusion" (Christensen and Burley 2015,
    // "Approximate Reflectance Profiles for Efficient Subsurface Scattering"): how the light that enters a flat,
    // semi-infinite medium at a point leaves it around that point, by the distance r,
    //   R(r) = A (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r)
    // with the surface albedo A (what the medium reflects of the light in all, the diffusion channel) and the width
    // d = l / s of the mean free path l (the subsurface channel) and the scale s(A) fitted to Monte Carlo references
    // (their equation 6, for light that enters diffusely; the references count every order of scattering, so the
    // profile includes the single scattering and takes no term for it). Here without the albedo, which the diffusion
    // brings: the profile integrates to 1 over the plane. One width per wavelength; a profile is cut off at Truncation
    // widths and scaled to keep its integral (0.4 % of it lies beyond).
    struct BurleyProfile
    {
        // The radius a profile is cut off at, in its widths, and the share of the uncut profile within it:
        // 1 - e^-16 / 4 - 3 e^(-16 / 3) / 4
        static constexpr int Truncation = 16;
        static constexpr auto TruncatedShare = static_cast<Float>(0.9963790093708328);

        // The widths d per wavelength: none below 1 / 256 of the widest (a narrower profile is a point at the scale of
        // the others, and its samples would lie too close to the hit for the probe rays), all 0 without scattering
        Float8 widths;

        BurleyProfile(const Float8& albedo, const Float8& meanFreePaths) noexcept;

        // The scale s of an albedo: the mean free path per the profile's width
        static Float8 scale(const Float8& albedo) noexcept;

        // Whether there is a width above 0
        [[nodiscard]] bool scatters() const noexcept;

        // The largest radius a profile reaches to
        [[nodiscard]] Float reach() const noexcept;

        // The profiles at the distance r, per area: 0 beyond a profile's cut
        [[nodiscard]] Float8 evaluate(Float r) const noexcept;

        // The mean of the wavelengths' profiles at the distance r, per area: the density of the points that
        // sampleRadii's radii and an even angle give
        [[nodiscard]] Float density(Float r) const noexcept;

        // Radii with the density 2 pi r times the mean of the wavelengths' profiles, from uniform numbers xi, one per
        // lane: the inverse of the mean of their cdfs, by Newton's steps within a bracket (no closed form). Even
        // numbers give the quantiles of the mean profile, at which every wavelength's profile per the mean is a
        // smooth weight: the wavelengths share the points without the noise of a profile picked per point.
        [[nodiscard]] Float8 sampleRadii(const Float8& xi) const noexcept;

        // Radii with the density 2 pi r R(r) of profiles of the widths, one per lane, from uniform numbers xi: the
        // inverse of cdf(r) = 1 - e^(-r / d) / 4 - 3 e^(-r / (3 d)) / 4 (with x = e^(-r / (3 d)) the cubic
        // x^3 + 3 x = 4 (1 - xi), whose real root is 2 sinh(asinh(2 (1 - xi)) / 3); the memo knew no closed form, its
        // page's updates and Golubev's "Sampling Burley's Normalized Diffusion Profiles" give this one), within the cut
        static Float8 sampleRadii(const Float8& widths, const Float8& xi) noexcept;
    };
}
