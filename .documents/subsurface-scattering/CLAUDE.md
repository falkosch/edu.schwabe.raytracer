# Subsurface scattering: what the documents here settle

Read this before changing `shading::BurleyProfile` (`sources/shading/include/shading/BurleyProfile.h`) or
`Raytracer::traceSubsurface`, and before asking again what the profile's source says. The facts were checked against
the memo's text on 2027-01-02 (`.backlog/DONE/rendering-subsurface-profile-source.md`).

## Documents

- `christensen-2015-reflectance-profiles-normalized-diffusion.pdf`: Christensen, Burley, "Approximate Reflectance
  Profiles for Efficient Subsurface Scattering", Pixar Technical Memo 15-04, July 2015, 7 pages,
  https://www.seanet.com/~myandper/abstract/memo1504.htm (the page also has the talk and two updates on the inverse
  cdf). Pixar's own links redirect, the archive and the publishers refuse automated fetches: take this copy.
  Notes by section and equation in the `.md` of the same name
- Not a file here, a web page: Golubev, "Sampling Burley's Normalized Diffusion Profiles", 16 December 2019,
  https://zero-radiance.github.io/post/sampling-diffusion/. What it has:
    - the profile with a shape parameter s = 1 / d (its equation 1), the density in polar coordinates
      s (e^(-s r) + e^(-s r / 3)) / (8 pi) (3) and the cdf (4), the memo's equation 11
    - the inverse (5, 6), found by solving for the complementary cdf u = 1 - cdf instead of the cdf (Mathematica's
      answer for the cdf itself is unwieldy): s r = 3 ln((1 + G^(-1/3) + G^(1/3)) / (4 u)),
      G = 1 + 4 u (2 u + sqrt(1 + 4 u^2)). u = 0 is the infinite radius: the code divides by 4 u
    - a listing that also returns 1 / density without another exponential: with c = 1 + G^(1/3) + G^(-1/3),
      e^(-s r / 3) = 4 u / c and 1 / (e^(-s r) + e^(-s r / 3)) = c^3 / (4 u (c^2 + (4 u)^2)); the cube roots as
      `exp2(log2(g) / 3)`
    - what it doesn't have: the scale s(A) (the width is its input), several colour channels or wavelengths at once,
      timings against Newton steps or tables, anything on single scattering
- Not a file here, code: Cycles' `bssrdf.h`,
  https://github.com/blender/blender/blob/main/intern/cycles/kernel/closure/bssrdf.h (section "Christensen-Burley
  BSSRDF"; read again on 2027-01-02). The reference implementation the profile was first built after, and where its
  constants come from:
    - `bssrdf_burley_fitting`: equation 6, as here
    - `BURLEY_TRUNCATE` 16 and `BURLEY_TRUNCATE_CDF` 0.9963790093708328: `BurleyProfile::Truncation` and
      `TruncatedShare`. Cycles calls the 16 "a bit arbitrary"
    - `bssrdf_burley_inverse_cdf`: the closed inverse 2 sinh(asinh(2 (1 - xi)) / 3), as `sampleRadii(widths, xi)`
    - a difference to keep in mind when taking values from Blender: `bssrdf_burley_compatible_mfp` multiplies the
      radius by 0.25 / pi first, to look like Cycles' older cubic and Gaussian profiles. Here the subsurface channel is
      the memo's mean free path as it is, so a Blender radius gives a profile 4 pi times as wide here
    - Cycles picks one colour channel's radius per sample; here the radii are the quantiles of the wavelengths' mean
      profile (below)
    - it falls back to plain diffusion after a diffuse bounce (the disk sampling is noisy), as
      `Raytracer::traceSubsurface` does at the hits of diffuse rays
    - nothing in it on single scattering: it has no such term either
- The authors' SIGGRAPH 2015 talk (linked from the memo's page as "sig15talk"), which
  `DONE/rendering-subsurface-scattering.md` names as checked when the profile was built. Not read again in the check
  against the memo; the memo has all of it
- The memo's page answers automated fetches with a bot check: open it in a browser
- The memo's page names the same inverse in two updates (September 2018, a reader's form with
  h(u) = (9 - 16 u + 8 u^2 + 4 (1 - u) sqrt(5 - 8 u + 4 u^2))^(1/3); December 2019, Golubev's simpler one)

## What is settled

- **The profile includes the single scattering. Don't add a single-scattering term** (Jensen et al. 2001 or any
  other): it would count that light twice. The memo says so in its introduction ("built-in single-scatter term") and
  at the end of section 2.2. The reason: the profile isn't diffusion theory but a curve fitted to brute-force Monte
  Carlo simulations of a flat, semi-infinite medium, which count every order of scattering. The dipole, the better
  dipole and photon beam diffusion need the term apart; figure 6 compares with them plus single scattering
- **The profile** is the memo's equation 2 times the albedo A:
  R(r) = A (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r). Without A it integrates to 1 over the plane for any d
  ("normalized"). `evaluate` computes it without A, which the diffusion channel brings
- **The width** is d = l / s (equation 3): l the volume's mean free path 1 / (sigma_s + sigma_a), the subsurface
  channel, and s a scale that depends on the albedo alone
- **The scale** in the code is equation 6, s = 1.9 - A + 3.5 (A - 0.8)^2, the fit for light that enters diffusely
  (section 4). It is the right one of the memo's three:
    - it is meant for rough surfaces and for light whose direction is ignored or unknown, and an entry point here
      takes its lights' diffuse light
    - it is the most accurate (3.9 % mean relative error against the references; the searchlight fit of section 3,
      s = 1.85 - A + 7 abs(A - 0.8)^3, has 5.5 %, the one by the diffuse mean free path of section 5,
      s = 3.5 + 100 (A - 0.33)^4, 7.7 %)
    - Cycles' `bssrdf.h` takes the same
- **There is no table to check against.** The memo speaks of tables of the best s for A = 0.01 to 0.99 but prints
  none; some values show as points in figures 7, 9 and 10. The three formulas are all the memo gives
- **The albedo** A is the profile's integral without the Fresnel terms (section 3.1), which are factors of their own
  in the BSSRDF (equation 1). Here that is the diffusion channel under the GGX lobe: no Fresnel factor in the profile
- **The cdf** of the density 2 pi r R(r) is 1 - e^(-r / d) / 4 - 3 e^(-r / (3 d)) / 4 (equation 11)
- **Its inverse has a closed form, and the code has it.** The memo (section 6) says it has none and proposes Newton
  steps, a table or one exponential picked with multiple importance sampling; that is outdated. With u = 1 - xi and
  x = e^(-r / (3 d)) the cdf is the cubic x^3 + 3 x = 4 u:
    - `BurleyProfile::sampleRadii(widths, xi)`: x = c - 1 / c with c = (2 u + sqrt(1 + 4 u^2))^(1/3), which is
      2 sinh(asinh(2 u) / 3)
    - Golubev: x = 4 u / (1 + G^(1/3) + G^(-1/3)) with G = 1 + 4 u (2 u + sqrt(1 + 4 u^2))
    - They are the same root: G = c^6, and (c - 1 / c) (1 + c^2 + c^-2) = c^3 - c^-3 = 4 u
    - Golubev's quotient doesn't cancel for small u (far radii), the code's difference does. Within the cut at 16
      widths u stays above 0.0036, where the difference keeps about 4 of a float's 7 digits: enough for a radius.
      Don't swap the form for its own sake: it changes the images' bytes. Worth it only if the cut goes
- **The Newton steps of `sampleRadii(xi)` stay.** The renderer samples the mean of the 8 wavelengths' profiles
  (radii picked by one wavelength's profile left blotches of colour, `DONE/rendering-subsurface-scattering.md`), and
  a mean of profiles of different widths has no closed inverse. The closed form is their start

## What the memo doesn't cover

- Light that enters obliquely (a profile that isn't round) and anisotropic phase functions: its references have
  g = 0, both are its future work. The material's anisotropy is the random walk's alone
- Anything but a flat, semi-infinite, homogeneous medium: thin parts, curved surfaces, layers. The authors hold a
  better fit for wasted as long as that assumption stays (section 8). The random walk
  (`Raytracer::traceSubsurfaceWalk`) is the answer to those, not a finer profile
