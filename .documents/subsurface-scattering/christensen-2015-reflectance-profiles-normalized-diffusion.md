# Christensen and Burley 2015: approximate reflectance profiles (normalized diffusion)

Pixar Technical Memo 15-04, https://www.seanet.com/~myandper/abstract/memo1504.htm (the memo, the talk and two updates
on the inverse cdf). 7 pages. What `shading::BurleyProfile` takes from it, and what it doesn't say.

## The profile

- Equation 2 (section 2.3): R(r) = (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r), Burley's curve. It integrates to 1 over
  the plane for any d ("normalized diffusion"); times the surface albedo A it is the reflectance profile
- Equation 3 (section 3.2): d = l / s with the volume's mean free path l = 1 / (sigma_s + sigma_a) and a scale s that
  depends on A alone: a reference's shape for an albedo doesn't depend on l, R(r, l) = R(r / l, 1) / l^2
- A is the surface albedo, the integral of R over the plane, without the Fresnel terms (section 3.1): the surface's
  reflection and transmission are the BSSRDF's other factors (equation 1)
- The references are brute-force Monte Carlo simulations (as MCML, Wang et al. 1995) of a flat, semi-infinite,
  homogeneous medium with an isotropic phase function (g = 0). They count every order of scattering, so the fitted
  profile includes the single scattering: said in the introduction's list ("built-in single-scatter term") and at the
  end of section 2.2 (the diffusion models need a separate single-scattering term, this one doesn't). Figure 6
  compares it with the dipole, the better dipole and photon beam diffusion, each plus single scattering

## The three fits of s

| Section | Light enters                     | Distance               | s(A)                            | Mean error |
|---------|----------------------------------|------------------------|---------------------------------|------------|
| 3       | along the normal (searchlight)   | mean free path l       | 1.85 - A + 7 abs(A - 0.8)^3 (5) | 5.5 %      |
| 4       | diffusely (cosine distribution)  | mean free path l       | 1.9 - A + 3.5 (A - 0.8)^2 (6)   | 3.9 %      |
| 5       | along the normal                 | diffuse mean free path | 3.5 + 100 (A - 0.33)^4 (8)      | 7.7 %      |

- The errors are the mean relative ones against the references over all albedos; with the best s per albedo 4.9 %,
  2.6 % and 6.4 %
- The memo speaks of tables of the best s for A = 0.01 to 0.99 (section 3.2) but prints none: only some of their values
  as points in figures 7, 9 and 10. The formulas are all there is to check against
- Section 4 names what the diffuse fit is for: rough surfaces (dry skin, fruits, unpolished marble) and where the
  light's direction is ignored or unknown. The two fits of sections 3 and 4 look much alike in practice
- The diffuse mean free path of section 5: D = (sigma_t + sigma_a) / (3 sigma_t^2), sigma_tr = sqrt(sigma_a / D),
  l_d = 1 / sigma_tr (equation 7)

## Sampling (section 6)

- cdf(r) = 1 - e^(-r / d) / 4 - 3 e^(-r / (3 d)) / 4 (equation 11), of the density 2 pi r R(r)
- The memo calls it not invertible in closed form and names three ways: one of the two exponentials picked and weighed
  by multiple importance sampling, a few Newton steps, a table of the inverse for d = 1
- It is invertible (the page's updates of 2018 and 2019; Golubev, "Sampling Burley's Normalized Diffusion Profiles",
  https://zero-radiance.github.io/post/sampling-diffusion/): with u = 1 - cdf and x = e^(-r / (3 d)) the cubic
  x^3 + 3 x = 4 u. Golubev: r = 3 d ln((1 + G^(-1/3) + G^(1/3)) / (4 u)), G = 1 + 4 u (2 u + sqrt(1 + 4 u^2)), and
  1 / (e^(-r / d) + e^(-r / (3 d))) = c^3 / (4 u (c^2 + (4 u)^2)) with c = 1 + G^(1/3) + G^(-1/3) for the density
  without further exponentials. G is (2 u + sqrt(1 + 4 u^2))^2, so this is the root 2 sinh(asinh(2 u) / 3) that
  `BurleyProfile::sampleRadii(widths, xi)` takes, written as a quotient that doesn't cancel for small u

## Limits (section 8)

- The flat, semi-infinite, homogeneous medium: the authors hold higher accuracy of the fit for wasted as long as that
  stays
- No oblique light (a profile that isn't round), no anisotropic phase function: both future work
