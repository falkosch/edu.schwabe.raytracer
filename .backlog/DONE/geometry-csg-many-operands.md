# CSG with many operands: positives minus cutouts, front to back

## Motivation

Mostajabodaveh, Dietrich, Gierlinger, Michel and Stork: "CSG Ray Tracing Revisited: Interactive Rendering of Massive
Models Made of Non-planar Higher Order Primitives", GRAPP 2017 (DOI 10.5220/0006136402580265). Roth's intervals
(1982) are their baseline. For CAD models (an IC package, plant models) they avoid the interval lists:

- The model is a union of layers, each a union of positive solids minus a union of negative ones (cutouts):
  `L = (P1 + ... + Pp) - (N1 + ... + Nn)`. The layers are separate subtrees; the nearest layer hit wins.
- A layer is traced by its nearest hits, with two counters per ray (their Algorithm 1): entering a primitive adds 1,
  leaving it subtracts 1, to `posDepth` or `negDepth` by the primitive's sign. A hit is reported where
  `posDepth > 0` and `negDepth <= 0`; otherwise the ray continues. No intervals are stored; the primitives sit in the
  framework's BVH (OptiX, Embree).
- Results: a box with 200,000 holes at about 20 frames per second, a million spheres in a union at 40, 100 million
  primitives at 10 to 20 on 16 cores. Their weak case (Figure 3c): overlapping cutouts, where every continuation is a
  new ray from the BVH's root.

`CSGNode` (`DONE/geometry-csg-modeling.md`) is binary and suits a few operands. A box with n holes is a box minus a
balanced tree of n - 1 unions:

- The nodes' bounds act as a bounding volume hierarchy (an operand whose bounds the ray misses is skipped), but every
  operand along the ray computes its spans and every node merges its lists, also beyond the first hit.
- A node's list holds 16 spans; a ray through more holes asks again beyond `knownUntil`.
- At most `CSGNode::MaxDepth` = 16 nodes deep (`SpanBound::operands` has a bit per node): at most 2^15 cutouts.
- Each operand has two 4x4 matrices (128 bytes in single precision) and a form of its own; the scene model and the
  explorer list every operand.

Goal: CSG of thousands of operands at a cost per ray that grows with the operands along the ray up to its hit, not with
all of them.

## Scope

### 1. A layer form

- A `Form` with a list of positive and a list of negative operands (`CSGOperand`s: a solid and its transform), and the
  counting rule of their Algorithm 1. Without negatives it is a union of many operands, whose inner surfaces vanish
  (transmissive objects).
- Front to back through a KD-tree over the operands instead of a restart per continuation: in each leaf, the operands
  met there give their spans (`Form::findSpans`); their bounds are +1/-1 events, taken in order with the counters. The
  first event that the ray's culling sees where the state changes into or out of "inside a positive, not inside a
  negative" is the hit, and the traversal stops. Operands that contain the ray's origin (spans from negative infinity
  or entered before 0) count as entered from the start.
- To decide: the order of events across leaves. A tree that splits space (`BruteForceSAHKDTreeBalancer`) has an
  operand in several leaves (meet it once: a mark per operand and ray); a tree with each operand whole in one leaf
  (`ObjectSAHKDTreeBalancer`) has overlapping leaves, whose events are final only up to where the next leaf begins.
  `GeometryNode` and the traversers serve as they are, the operands as nodes.
- Hit record and self-occlusion as in `CSGNode`: the leaf form's (`node`, texture coordinates), normals into the
  layer's space, a cutout's flipped. The operand within a layer is an index, not path bits: it needs room in
  `SpanBound` (or the surface's high bits).
- Nesting: a layer as an operand of a `CSGNode` (its spans up to the list's capacity, `knownUntil`), and nodes as a
  layer's operands (a hole with a countersink: a cylinder and a cone).
- `getIndividualIntersectionCosts()` for the scene's SAH: measured, by the operands' costs and the tree.

### 2. Operands that store little

- Their point on storage: a primitive's few parameters, no full matrix where it isn't needed. An operand that is only
  moved and uniformly scaled (holes, spheres) needs 4 values instead of two matrices. Measure the memory per operand
  at 10^5 operands before and after.

### 3. Scene model

- A layer form in scene files (lists of positives and cutouts) and the explorer, which can't show thousands of rows:
  a pattern instead, one operand repeated on a grid (a count and a spacing per axis), for perforated plates, grilles
  and the paper's test models. Ties in with "limited repetition" in `geometry-csg-modeling.md`.

### 4. Checks

- Benchmarks after the paper's three test models: a box with n spheres on top (union), the same spheres cut out of
  it, a box minus a 3D grid of overlapping spheres; n from 10 to 10^5. Cycles per ray, build time and memory of the
  layer against a balanced tree of `CSGNode`s.
- Unit tests: a layer against the equivalent `CSGNode` tree, nearest hits and spans over many rays: the origin inside
  a positive, inside a cutout, inside both; touching and coincident surfaces; overlapping cutouts; culled rays from
  inside (glass).
- A layer object in the Forms scene (a perforated plate or a box minus spheres); the three default renders stay
  byte-identical.

### 5. Not taken

- Extruded polygons (their IC package's primitive): meshes have the loft of two convex outlines (`buildLoftMesh`); a
  non-convex extrusion as a form only where a scene needs one.
- Double precision for the torus's quartic: the tori here already solve it with care (`torusCrossings`).
- The comparison with rasterized CSG (Goldfeather, SCS, OpenCSG), the accumulation buffer, OptiX and Embree specifics,
  the RVM format of the plant models.

### Resolution

- The layer: `CSGLayer` (`geometry/forms/csg/`) over `CSGLayerOperand`s, each a finite solid of its own and whether it
  is cut out. Positives and cutouts lie in one KD-tree (`ObjectSAHKDTreeBalancer`, each operand whole in one leaf; a
  node of up to 4 operands is a leaf, above that the SAH decides), which the ray traverses nearest first. The operands
  of a leaf give their spans, their bounds become events in one sorted buffer (`MaxEvents` = 64), the counting rule
  takes them with two counters. Order across leaves: the leaves' boxes overlap, so the events met are final up to the
  frontier, the nearest entry of the subtrees still deferred; no operand is met twice, so no marks. After a leaf the
  nearest subtree deferred comes next, not the latest: taken as a stack, the box deferred beside its 10^5 cutouts held
  the frontier back until the ray had passed them all (50800 cycles per ray, now 2100 to 2500). Events at one distance
  count together (touching and coincident surfaces are no surface); a full buffer drops its farthest events, the sweep
  stops there and looks again beyond (up to 64 times). Operands the ray starts in count as entered by their spans from
  negative infinity.
- Hit record and self-occlusion as in `CSGNode`: the leaf form's record, its normals brought into the layer's space, a
  cutout's flipped; self-occlusion by the leaf form, so each copy of a grid has a form of its own. The operand's index
  takes the low `bit_width(n - 1)` bits of `SpanBound::operands`, its form's path bits lie above it:
  `Form::getOperandBits()` tells a form's bits (a node one more than its operands', a layer its index's more), and nodes
  and layers nest both ways within `SpanBound::OperandBits` = 32 (asserted, checked by the scene model). A layer's
  `findSpans` gives its spans up to the list's capacity and where the events end (`knownUntil`), so a `CSGNode` takes it
  as an operand. Its bounds are its positives'.
- Costs: `CSGLayer::TraversalCosts` (250 cycles: the hit record, the events' setup) plus the tree's SAH cost per ray
  through its root box, an operand's its form's plus `CSGLayerOperand::SweepCosts` (20). The estimate lies within a
  factor of 2 of the rays through the plates and up to 3 above those into the box without overlapping spheres, which
  stop early.
- Operands that store little: no transform where it leaves the form as it is, the translation and the reciprocal of a
  uniform scale in one `Float4` where it moves and scales the form alike along each axis, the model matrix and its
  transposed inverse where it turns, stretches or mirrors it (a negative scale turns the normals around). At 10^5
  operands a layer takes 177 to 181 bytes per operand, 305 to 309 with matrices for every operand (the tree, the
  operands and their forms; `allocation_counter.cpp` counts what operator new hands out). Leaves of up to 4 operands
  took a quarter less memory than leaves of 2 at the same speed.
- Scene model: `FormKind::CSGLayer` with positives (`FormModel::operands`) and `cutouts`, `FormOperandModel`s that are
  finite solids (not a plane, disc or mesh; CSG forms and layers among them) with a grid each (`count` and `spacing` per
  axis, the copies around where the placement puts the operand). `compileForm` gives a `CSGLayer`, positives first, none
  without positives, with more than `FormModel::MaxLayerOperands` = 2^20 solids (`layerOperandCount`) or more than 32
  operand bits (`operandBits`, also for CSG forms). Scene files: `{"type": "csg-layer", "positives": [...], "cutouts":
  [...]}`, each operand `{"form", "placement", "count", "spacing"}`, in the schema (`layerOperand`); not as form lights.
  The explorer lists the positives and the cutouts with their forms, placements, counts and spacings, adds and removes
  them, and names the form ("box minus 27 x sphere"); a kind changed and back keeps a layer's operands. An object whose
  CSG form doesn't compile is left out (`SceneCompiler`) instead of taking the mesh it keeps the name of.
- Benchmarks (`csg_benchmarks.cpp`, `--only=csg`): the three models as a layer, a layer whose operands keep matrices (a
  full turn about y) and a balanced tree of `CSGNode`s (up to 2^15 operands), 4096 rays from all around through the
  bounds, back faces culled, with their hit records. Cycles per ray, the layer's estimate, build times and bytes per
  operand (one of two runs, which differ by up to 15 %):

  | Model                         | Operands | Layer | Estimate | With matrices | CSG nodes | Layer build | Nodes build | Bytes per operand (layer / matrices / nodes) |
  |-------------------------------|---------:|------:|---------:|--------------:|----------:|------------:|------------:|----------------------------------------------|
  | spheres on a plate            |       10 |   464 |      473 |           397 |       766 |     0.02 ms |     0.02 ms | 233 / 348 / 453                              |
  | spheres on a plate            |      101 |   417 |      431 |           416 |      1639 |     0.12 ms |     0.06 ms | 178 / 304 / 492                              |
  | spheres on a plate            |     1025 |   516 |      450 |           525 |      2624 |     0.86 ms |     0.35 ms | 167 / 295 / 496                              |
  | spheres on a plate            |    10001 |   593 |      459 |           596 |      4006 |     8.29 ms |     3.44 ms | 176 / 304 / 496                              |
  | spheres on a plate            |    99857 |   724 |      475 |           811 |         - |    67.60 ms |           - | 181 / 309 / -                                |
  | spheres cut out of a plate    |       10 |   382 |      473 |           378 |       731 |     0.03 ms |     0.01 ms | 233 / 348 / 453                              |
  | spheres cut out of a plate    |      101 |   440 |      431 |           442 |      1241 |     0.10 ms |     0.04 ms | 178 / 304 / 492                              |
  | spheres cut out of a plate    |     1025 |   578 |      450 |           579 |      1560 |     0.78 ms |     0.39 ms | 167 / 295 / 496                              |
  | spheres cut out of a plate    |    10001 |   708 |      459 |           643 |      2617 |     7.43 ms |     3.20 ms | 176 / 304 / 496                              |
  | spheres cut out of a plate    |    99857 |   717 |      475 |           922 |         - |    64.37 ms |           - | 181 / 309 / -                                |
  | box minus overlapping spheres |        9 |   605 |      495 |           624 |       988 |     0.02 ms |     0.01 ms | 230 / 358 / 448                              |
  | box minus overlapping spheres |      126 |  1063 |      903 |          1204 |      4812 |     0.12 ms |     0.05 ms | 170 / 302 / 493                              |
  | box minus overlapping spheres |     1001 |  1219 |     1590 |          1326 |     13149 |     0.69 ms |     0.30 ms | 171 / 300 / 496                              |
  | box minus overlapping spheres |    10649 |  1818 |     3202 |          1987 |     43463 |     6.56 ms |     3.29 ms | 174 / 302 / 496                              |
  | box minus overlapping spheres |    97337 |  2142 |     6428 |          2358 |         - |    59.90 ms |           - | 177 / 305 / -                                |

  The layer's rays grow with the logarithm of the operands where they stop at the first surface, the nodes' with the
  operands they pass: at 10^4 operands 4 to 7 times as fast on the plates, 24 times in the overlapping cutouts. The nodes
  build faster (no tree to sort). Up to 15 of the 4096 rays hit the layer elsewhere than the nodes or the layer with
  matrices: rays that graze spheres a hundredth to a thousandth of their distance across, where the sphere's test loses
  its digits; a brute-force check in double precision found either side wrong (`geometry-sphere-test-precision.md`).
- Tests: `CSGLayer_test` compares layers with the equivalent `CSGNode` trees over 600 rays each (nearest hits, normals,
  spans, rays from the hits): positives only, cutouts, overlapping cutouts, each placement (unplaced, moved and scaled,
  turned, stretched, mirrored), the origin inside a positive, a cutout or both, touching and coincident surfaces, glass
  seen from inside, nesting both ways (a countersunk hole of a node, a layer in an intersection), 257 operands in many
  leaves; besides against the signed distance, a buffer that overflows (70 concentric spheres), bounds, faces and the
  hit's form. The scene model's tests (`FormOperandModel`, compilation with grids, limits, reading and writing, the
  schema) and the explorer's (the kinds offered, counts, spacings, added and removed operands) have theirs.
- Forms scene: in front on the floor a box without 3 x 3 x 3 overlapping spheres with its normal-colored twin
  (`docs/screenshots/forms.png`). Cornell box, Lighting and Showcase render byte-identical to HEAD with the same
  counters.
- Found on the way: the sphere's test loses its digits on small spheres far away (`geometry-sphere-test-precision.md`),
  and `CSGNode`'s cost estimate sums all its operands (an open point in `geometry-csg-modeling.md`).

## Related backlog items

- `geometry-csg-modeling.md`: the binary CSG's open parts (meshes as operands, limited repetition, the node's cost
  estimate).
- `DONE/geometry-csg-modeling.md`: spans, `CSGNode`, `mergeSpans`.
- `geometry-scene-tree-object-sah.md`: the balancers, also for a tree over a layer's operands.
- `geometry-sphere-test-precision.md`: the sphere's test on small spheres far away, found by the benchmarks.
