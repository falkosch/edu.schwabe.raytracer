# Lane buffers, kind E: scalar by nature

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 2 hold scalars for a reason. They stay arrays unless the code around them changes; what is to do is to
make them say so, and to check whether the reason has to hold.

## Scope

Paths under `sources/raytracing/`.

- `include/raytracing/shading/FacetEmitter.h:51` `View::starts[MaxFacets + Float8::SIZE]`: a scalar running sum
  (`FacetEmitter.cpp:367-371`) that only scalars read, a `std::upper_bound` and indexed reads in `sample` and
  `density`. It is never loaded as a vector: the `alignas` and the padding by `Float8::SIZE` are superfluous (check
  the padding's readers first). A search in lanes (8 samples bisecting at once) would need a gather; a prefix sum in
  lanes would change the order of the additions.
- `src/raytracing/shading/FormLightGeometry.cpp:250` `found`: the distances of 8 virtual
  `findNearestIntersection` calls, loaded as `Float8(found) / lengths`. The scalars come from the calls;
  `Float8 found; found[lane] = ...` is the same store under another type. It goes with an intersection interface
  for 8 rays, which nothing else asks for (at setup, once per light).

Both get a comment that names the reason, so that a later survey doesn't list them again.

### Resolution

- `View::starts` is `Float starts[MaxFacets + 1]`: nothing read the padding (the writers and readers end at the
  facets' count, at most `MaxFacets`), and nothing loads it as a vector. Its comment says why it is scalar.
- `found` is a `Float8` whose lanes the virtual calls write, with a comment; the result is `found / lengths`.

## Constraints

- No change of behaviour: comments, and the `alignas` and padding of `starts` if nothing reads them.

## Key files

- `sources/raytracing/include/raytracing/shading/FacetEmitter.h`,
  `sources/raytracing/src/raytracing/shading/FacetEmitter.cpp`, `FormLightGeometry.cpp`

## Verification

With the kind-D change (`DONE/simd-lane-buffers-block-tables.md`): the tests in three presets, byte-identical renders.

## Commits

- `fac070c0` refactor: tables read in blocks are arrays of Float8 blocks
