# Provenance of reconstructed Portal 2 physics functions

Keep the provenance comment immediately above each affected function definition.
Do not mark an existing source implementation as reconstructed merely because
its symbol was found or its interface was inventoried.

## Reference binary

Reference ID: `portal2-osx32-vphysics`.

- Steam Portal 2: `bin/osx32/vphysics.dylib`, Mach-O i386, 1,950,784 bytes.
- SHA-256: `5d2ead0cb66de0adb6c42b6569eb97fb9e570c8225ab8f712bfda0e5395a229e`.
- Mach-O UUID: `DB1FEF1C-1634-36EB-944C-D120631122F1`.

Addresses in comments refer to this binary. They are evidence locations, not
native pointers, offsets, or layout constants to copy into the 64-bit port.
Preserve the existing copyright and license notices.

## Comment format

Use `VPHYSICS_RECONSTRUCTED` for code derived from the reference binary and
`VPHYSICS_REFERENCE_CHECKED` for an existing implementation subsequently
compared with it. Both markers must identify the original function, address,
reference ID, evidence, coverage, and verification state. For example:

```cpp
// VPHYSICS_RECONSTRUCTED: CPhysicsObject::SyncWith @ 0x00023800.
// Reference: portal2-osx32-vphysics (see RECONSTRUCTION.md).
// Evidence: Ghidra decompilation and targeted assembly checks.
// Coverage: four enable states and the original getter/setter ordering.
// Verification: CANDIDATE; not compiled or runtime-tested.
```

For partial implementations, explicitly list the omitted behavior or known
differences. Static analysis, compilation, regression tests, and game probes
are separate kinds of verification. Update the verification line when code is
integrated and checked; a successful build alone does not establish parity
with the original binary. Keep this distinction in tests and documentation.

Independent analysis and candidate patches currently live in the ignored
`build/ghidra-vphysics-reference/` directory. They are research artifacts, not
applied source changes or a permanent replacement for provenance comments.
When integrating a candidate, retain its marker and include the relevant
findings and limits in tracked documentation. Do not retain a `CANDIDATE`
verification line after claiming that the implementation has been tested.

Find all implementation markers with:

```sh
rg -n 'VPHYSICS_(RECONSTRUCTED|REFERENCE_CHECKED):' vphysics
```

## Integrated TraceBoxAA reconstruction

`TraceBoxAA` now dispatches to the optional AABB cache and preserves the original
return contract. Without a tree it always returns true after the general sweep;
with a tree it returns whether any leaf AABB was accepted. This bool is separate
from `trace.DidHit()`. Rejection of the overall AABB leaves cleared start/end
positions; a query that reaches the solver finalizes them even when no leaf
candidate is accepted.

The compact-surface model owns the cache. `bBuildAABBTree` creates it during
convex conversion; ordinary construction/deserialization starts without one.
Serialization writes geometry rather than a native cache pointer. The cache
keeps left-first terminal-node order and expands each support bound by exactly
1/32 HL unit. Its solver retains that order, the original shortening buffer and
the original `MASK_SOLID` contents value. Leafmap index hints use the existing
node `free_0` byte and are checked against the actual ledge pointer.

The source also separates mesh-intersection success from its output distance;
zero is a valid successful distance. `SweepSingleConvex` retains the imported
GJK/support/clipping code, with this reconstructed decision path. The default
and compact-surface accessors, cache lifecycle, AABB initialization, sweep
wrapper/solver, index hints and changed mesh helper are marked individually.

Native adaptations use typed pointers and allocations instead of i386 byte
offsets. The leaf enumeration grows dynamically instead of overflowing the
original 512-slot scratch array. SIMD broadphase uses the existing
`public/collisionutils.cpp` overload, now included in the VPC project. The
two-triangle support cache and indexed leafmap lookup use the existing native
vertex-cache helpers. These adaptations do not assert bit-identical floating
point behavior of every imported helper.

Debug and Release regressions cover both dispatch paths, compound floors and
holes, asymmetric hull offsets, root rejection, a broadphase false positive,
stationary solid/clear queries, endpoint mesh intersections, 50/70/600 ledges,
the two-triangle cache, serialization and destruction. The previous library
fails the general-miss bool regression. Other provisional physics extensions
remain provisional, and no live differential test against the i386 binary has
been performed. Integration logs and game-probe evidence are kept under ignored
`build/traceboxaa-implementation/`.

A Release game probe on `sp_a1_intro2` activated the map's original portal pair.
All ten stationary positions near the portals were unchanged between two- and
four-second samples. Movement inputs were suppressed during this probe, with
normal collision and gravity still active. A separate forward-movement probe
crossed the linked portals and settled at a stable floor height. Cheats were
used for setup, not noclip; these probes do not certify the full campaign.
