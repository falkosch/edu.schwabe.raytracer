# The reflectance profile's source (Christensen and Burley 2015)

## Motivation

The subsurface reflectance profile (`shading::BurleyProfile`, "normalized diffusion") follows Christensen and
Burley's "Approximate Reflectance Profiles for Efficient Subsurface Scattering" (Pixar Technical Memo 15-04, 2015).
It was checked against their talk and Cycles' `bssrdf.h` (`DONE/rendering-subsurface-scattering.md`), not against
the memo itself.

## Open points

- Christensen and Burley's memo couldn't be fetched (Pixar's links redirect, the archive and the publishers
  refused, twice): that their profile, fitted to Monte Carlo references, includes the single scattering is from
  memory, not checked against the text
- With the PDF at hand (the user's copy, or a source that serves it): check that claim, and with it the decision
  not to add a single-scattering term to the profile (`DONE/rendering-subsurface-scattering.md`), and the profile's
  fit (the scaling of the mean free path by the albedo) against the memo's formulas

### Resolution

Checked against the memo (https://www.seanet.com/~myandper/abstract/memo1504.htm,
`.documents/subsurface-scattering/christensen-2015-reflectance-profiles-normalized-diffusion.pdf`, notes beside it).
Nothing in the code had to change but two comments.

- Single scattering: the profile includes it. The references are brute-force Monte Carlo simulations of a flat,
  semi-infinite medium, which count every order of scattering; the memo says so twice (the introduction's "built-in
  single-scatter term", and the end of section 2.2: the diffusion models need single scattering apart, this model
  doesn't). The decision not to add a single-scattering term stands: it would count that light twice.
- The profile: equation 2, R(r) = (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r), times the albedo A, is what `evaluate`
  computes (without A, which the diffusion channel brings; cut at 16 widths).
- The fit: d = l / s with the volume's mean free path l (equation 3) and s = 1.9 - A + 3.5 (A - 0.8)^2 (equation 6,
  section 4, light that enters diffusely) is `BurleyProfile::scale`, coefficient by coefficient. It is the fit for
  rough surfaces and for light whose direction isn't known, which is the case here (an entry point takes its
  lights' diffuse light), and the best of the three (3.9 % mean relative error; the searchlight fits of sections 3
  and 5, 5.5 % and 7.7 %, aren't used). The memo prints no table of s: its tables of the best s per albedo show only
  as points in figures 7, 9 and 10, so the formula is all there is to compare with.
- The albedo: the memo's A is the profile's integral without the Fresnel terms, which are factors of their own
  (equation 1). That is the diffusion channel under the GGX lobe here.
- The cdf: equation 11, 1 - e^(-r / d) / 4 - 3 e^(-r / (3 d)) / 4, is what `sampleRadii` inverts. The memo calls it
  not invertible in closed form; the page's updates and Golubev's post
  (https://zero-radiance.github.io/post/sampling-diffusion/) give the inverse,
  r = 3 d ln((1 + G^(-1/3) + G^(1/3)) / (4 u)) with u = 1 - xi and G = 1 + 4 u (2 u + sqrt(1 + 4 u^2)).
  `sampleRadii(widths, xi)` already has it: G = (2 u + sqrt(1 + 4 u^2))^2, and with c = G^(1/6) the code's root
  c - 1 / c times 1 + c^2 + c^-2 is c^3 - c^-3 = 4 u, Golubev's quotient. His form doesn't cancel for small u; within
  the cut u stays above 0.0036, where the difference c - 1 / c keeps 4 of a float's digits, so the code stays (another
  form would change the images' bytes for nothing). The mean of 8 wavelengths' profiles, which the renderer samples,
  has no closed inverse: its Newton steps stay, started from this one.
- Not covered by the memo, and so not by the profile: light that enters obliquely and anisotropic phase functions
  (its future work). The material's anisotropy is the random walk's alone, as before.
