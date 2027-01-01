# Research documents

Papers and patents to look things up in, in a folder per topic. The PDFs stay on this machine: **never commit an
original PDF** (`.gitignore` here leaves them out; don't force one in). What they teach may be committed as Markdown.

- **Before a design,** look here for documents on its topic, besides the links in the backlog item.
- **File names:** `<topic>/<first author>-<year>-<keywords>.pdf`, lowercase, ASCII, with hyphens (`ü` becomes `ue`). The
  keywords are the words one would search for: the method and what it is applied to, not the whole title. The year is
  that of publication. `ls .documents/*/*guiding*` or `*/veach-*` then finds a document without this list.
- **A new document** goes into the folder of its topic, or a new one (kebab-case) if none fits, gets its name by that
  pattern (files come with names like `Mue17a.pdf`, or with a wrong one: look at the first page), and a line below:
  title, authors, year, link, what it is good for here.
- **Proceedings and courses** hold several works: list the chapters that matter with their pages.
- **Notes** on a document go beside it as `<same name>.md`, in our own words, with the page or section of each fact. No
  copied passages or figures. What a backlog item needs stands in that item.
- **References** to a document name its public link first, as the PDF isn't in the repository, then its path here.
- Text of a PDF: `pdftotext`; scanned ones (the patent) by `pdftoppm` and `tesseract`.

"Items" below are files of `.backlog/`. *Nothing for us* means: read, no item came from it, no need to read it again for
the same question.

## path-guiding

- `mueller-2017-practical-path-guiding-sd-tree`: Müller, Gross, Novák, "Practical Path Guiding for Efficient
  Light-Transport Simulation", https://studios.disneyresearch.com/?p=30284. The SD-tree learns where light comes from.
  Item `rendering-path-guiding`
- `lafortune-1995-5d-tree-variance-reduction`: Lafortune, Willems, "A 5D Tree to Reduce the Variance of Monte Carlo Ray
  Tracing", 6th Eurographics Workshop on Rendering. Its forerunner; reads the light in the lobe's own unit square. Item
  `rendering-path-guiding`

## global-illumination

- `jensen-2003-monte-carlo-ray-tracing-course`: Jensen (ed.) and others, "Monte Carlo Ray Tracing", SIGGRAPH 2003 course
  44. A textbook: quasi-Monte Carlo by Owen (p. 69-88), path tracing (p. 95-119), irradiance caching (p. 153), photon
  maps (p. 156-161). Items `rendering-further-bounces`, `rendering-sample-patterns`, `rendering-tracing-modes`
- `majercik-2021-ddgi-resampling`: Majercik, Müller, Keller, Nowrouzezahrai, McGuire, "Dynamic Diffuse Global
  Illumination Resampling", https://doi.org/10.1145/3450623.3464635. Neighbours reuse ray hits, probes stand for the
  further bounces. An alternative in `rendering-path-guiding`
- `lafortune-1993-bidirectional-path-tracing`: Lafortune, Willems, "Bi-directional Path Tracing", Compugraphics 1993.
  Nothing for us: the photons bring what it is best at
- `cline-2005-energy-redistribution-path-tracing`: Cline, Talbot, Egbert, "Energy Redistribution Path Tracing",
  https://doi.org/10.1145/1073204.1073330. Mutated paths. Nothing for us

## sampling

- `ramamoorthi-2012-visibility-sampling-soft-shadows`: Ramamoorthi, Anderson, Meyer, Nowrouzezahrai, "A Theory of Monte
  Carlo Visibility Sampling", https://doi.org/10.1145/2231816.2231819. Which pattern for which light shape. Item
  `rendering-sample-patterns`
- `veach-1995-multiple-importance-sampling`: Veach, Guibas, "Optimally Combining Sampling Techniques for Monte Carlo
  Rendering", https://doi.org/10.1145/218380.218498. The heuristics and their bounds. Items `rendering-sample-patterns`,
  `rendering-lights-behind-rough-glass`
- `mitchell-1996-stratified-sampling-consequences`: Mitchell, "Consequences of Stratified Sampling in Graphics",
  https://doi.org/10.1145/237170.237265. How fast the variance falls: n^-2 smooth, n^-1.5 at edges, n^-1 in clutter.
  Item `rendering-sample-patterns`
- `cook-1986-stochastic-sampling`: Cook, "Stochastic Sampling in Computer Graphics", https://doi.org/10.1145/7529.8927.
  Jitter in the pixel, the lens and time. Items `illumination-camera-lens`, `rendering-sample-patterns`
- `niederreiter-2006-mcqmc-2004-proceedings`: Niederreiter, Talay (eds.), "Monte Carlo and Quasi-Monte Carlo Methods
  2004", Springer, 505 pages. It came under the title of one of its chapters, on MCMC. For us:
    - p. 217, Keller, "Myths of Computer Graphics": which point sets, and what is wrongly said about them
    - p. 245, Kollig, Keller, "Illumination in the Presence of Weak Singularities": a bound for near points of light,
      without losing their light. Item `rendering-further-bounces`
    - p. 259, Kontkanen, Räsänen, Keller, "Irradiance Filtering for Monte Carlo Ray Tracing": a few rays per pixel,
      filtered, five times faster than an irradiance cache. Item `rendering-irradiance-caching`, candidate C

## adaptive-sampling-denoising

- `zwicker-2015-adaptive-sampling-reconstruction-survey`: Zwicker et al., "Recent Advances in Adaptive Sampling and
  Reconstruction for Monte Carlo Rendering", https://doi.org/10.1111/cgf.12592. The overview to start with. Item
  `rendering-full-render-denoising`
- `firmino-2023-denoising-aware-adaptive-sampling`: Firmino, Frisvad, Jensen, "Denoising-Aware Adaptive Sampling for
  Monte Carlo Ray Tracing", https://doi.org/10.1145/3588432.3591537. More samples where the denoiser is unsure. Item
  `rendering-full-render-denoising`
- `kettunen-2015-gradient-domain-path-tracing`: Kettunen, Manzi, Aittala, Lehtinen, Durand, Zwicker, "Gradient-Domain
  Path Tracing", https://doi.org/10.1145/2766997. Samples the differences between pixels. Item
  `rendering-irradiance-caching`, candidate E

## neural-rendering

- `yan-2025-deep-learning-path-tracing-survey`: Yan et al., "A Survey on Deep Learning for Monte Carlo Path Tracing",
  https://doi.org/10.1145/3768618. Nothing for us to build: training data, GPUs. Its pages 11 and 14 on what to filter
  apart went into `rendering-irradiance-caching`
- `mueller-2024-neural-control-variates-patent`: NVIDIA, "Neural Network Control Variates", application US 2024/0020443,
  granted as US 12,374,102, https://patents.google.com/patent/US12374102B2/en. Not to be built here
  (`rendering-path-guiding`, *Alternatives*)

## participating-media

- `fang-2010-mesh-based-photon-migration-pluecker`: Fang, "Mesh-based Monte Carlo method using fast ray-tracing in
  Plücker coordinates", Biomedical Optics Express 1(1), 165-175. Photons through a head's layers. Item
  `rendering-subsurface-layers`
- `wang-2020-anisotropic-porous-media-rejection-sampling`: Wang, Li, Zhou, Liu, "Acceptance-Rejection Sampling Based
  Monte Carlo Ray Tracing in Anisotropic Porous Media", Energy 199, 117455. Nothing for us: our fog needs no rejection

## wave-optics

- `freniere-1999-edge-diffraction-ray-bending`: Freniere, Gregory, Hassler, "Edge diffraction in Monte Carlo ray
  tracing", SPIE 3780. A ray that passes an edge is bent at random, by its distance. Item `illumination-camera-lens`

## vegetation

- `disney-2000-canopy-reflectance-review`: Disney, Lewis, North, "Monte Carlo ray tracing in optical canopy reflectance
  modelling", Remote Sensing Reviews. How leaves and crowns reflect and pass light. Item `DONE/scene-leaf-optics`

## inverse-rendering

- `li-2018-differentiable-ray-tracing-edge-sampling`: Li, Aittala, Durand, Lehtinen, "Differentiable Monte Carlo Ray
  Tracing through Edge Sampling", https://doi.org/10.1145/3272127.3275109. Finds a scene for a picture. Nothing for us:
  triangle meshes only, 10 to 20 times the time

## other-fields

- `roccia-2012-solfast-solar-concentrators`: Roccia et al., "SOLFAST, a Ray-Tracing Monte-Carlo software for solar
  concentrating facilities", https://doi.org/10.1088/1742-6596/369/1/012029. Starts its rays on the mirrors. Item
  `rendering-sample-patterns`, step 4
- `duan-2020-qmc-heliostat-flux`: Duan, He, Lin, Zhao, Feng, "Quasi-Monte Carlo ray tracing algorithm for radiative flux
  distribution simulation", Solar Energy 211, 167-182. Nothing for us
- `kersevan-2019-molflow-synrad`: Kersevan, Ady, "Recent developments of Monte-Carlo codes Molflow+ and Synrad+",
  https://doi.org/10.18429/JACoW-IPAC2019-TUPMP037. Gas in vacuum chambers. Nothing for us

## subsurface-scattering

- `christensen-2015-reflectance-profiles-normalized-diffusion`: Christensen, Burley, "Approximate Reflectance Profiles
  for Efficient Subsurface Scattering", Pixar Technical Memo 15-04,
  https://www.seanet.com/~myandper/abstract/memo1504.htm. The profile of `shading::BurleyProfile` and its three fits of
  the scale s(A). Notes beside it, what it settles for the code in the folder's `CLAUDE.md`. Item
  `DONE/rendering-subsurface-profile-source`
- No file, a web page: Golubev, "Sampling Burley's Normalized Diffusion Profiles", 2019,
  https://zero-radiance.github.io/post/sampling-diffusion/. The closed inverse of the profile's cdf, which the memo says
  doesn't exist, and the density without further exponentials. The same root as `BurleyProfile::sampleRadii(widths,
  xi)` takes (the folder's `CLAUDE.md` shows why). Item `DONE/rendering-subsurface-profile-source`
