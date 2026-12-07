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

## Related backlog items

- `DONE/rendering-subsurface-scattering.md`: the profile as built
