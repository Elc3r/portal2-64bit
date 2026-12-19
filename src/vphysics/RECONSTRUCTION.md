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
with the original binary. Do not retain a `CANDIDATE` verification line after
claiming that the implementation has been tested.

Find all implementation markers with:

```sh
rg -n 'VPHYSICS_(RECONSTRUCTED|REFERENCE_CHECKED):' vphysics
```

## TraceBoxAA

`TraceBoxAA` dispatches to the optional AABB cache and preserves the original
return contract: without a tree it always returns `true` after the general
sweep; with a tree it returns whether any leaf AABB was accepted. This bool is
separate from `trace.DidHit()`. Rejection of the overall AABB leaves cleared
start/end positions; a query that reaches the solver finalizes them even when
no leaf candidate is accepted.

The compact-surface model owns the cache. `bBuildAABBTree` creates it during
convex conversion; ordinary construction/deserialization starts without one.
Serialization writes geometry rather than a native cache pointer. The cache
keeps left-first terminal-node order and expands each support bound by exactly
1/32 HL unit. Its solver retains that order, the original shortening buffer and
the original `MASK_SOLID` contents value. Leafmap index hints use the existing
node `free_0` byte and are checked against the actual ledge pointer.

Mesh-intersection success is separated from its output distance (zero is a
valid successful distance). `SweepSingleConvex` retains the imported
GJK/support/clipping code with this reconstructed decision path. The default
and compact-surface accessors, cache lifecycle, AABB initialization, sweep
wrapper/solver, index hints and changed mesh helper are marked individually.

Caveats: native adaptations use typed pointers and allocations instead of i386
byte offsets. Leaf enumeration grows dynamically instead of overflowing the
original 512-slot scratch array. SIMD broadphase uses the existing
`public/collisionutils.cpp` overload. The two-triangle support cache and
indexed leafmap lookup use the existing native vertex-cache helpers. These
adaptations do not assert bit-identical floating-point behavior of every
imported helper, and other provisional physics extensions remain provisional.

## Object state, player contacts and simulation timing

- `CPhysicsObject::SyncWith` (`0x00023800`) reads collision, gravity, drag and
  motion states from the source and destination, then calls all four setters
  in that order if any state differs. Matching objects cause no setter calls.
  Position, velocity, mass, game flags and other object properties are not copied.
- `CPlayerController::GetContactState` (`0x0002b580`) walks friction contacts,
  excludes collision-disabled, static and pinned counterparts, and independently
  accumulates physical and game-flag contact bits. A game-controlled object can
  contribute the game-flag bit without contributing the physical bit.
- `CPhysicsEnvironment::GetDeltaFrameTime` (`0x00015610`) adds the float tick
  term to the difference of the internal double next/current times, converted
  to float after subtraction. Signed tick input is not clamped. It does not
  subtract the public, already-rounded float getters.

## Batch sleep for client ragdolls

`CPhysicsEnvironment::ForceObjectsToSleep` (`0x00016290`) converts up to 1024
objects at a time; the native wrapper ignores nonpositive counts. The client
packs only present ragdoll elements into the list to avoid uninitialized slots.

`IVP_Real_Object::disable_simulation_list` (`0x00083660`) skips immovable cores,
cancels queued wakes and silently unlinks contacts for simulated cores. It
copies the next PSI orientation and last PSI position into calm reference 0.
The reference time is current time minus 20 seconds, rounded to float (the
double at `0x000e6078` confirms the offset). Up to 256 distinct simulation
units are evaluated in encounter order after preparing their cores; additional
units are evaluated immediately. Each evaluation rebuilds connectivity before
calculating the unit's movement state.

## Collision model user data

`CPhysicsCollision::VCollideAllocUserData` (`0x0000b700`) frees the existing
block first. A zero size leaves the pointer null; otherwise the returned block
is stored in `vcollide_t::pUserData`. The Mach-O import at `0x00119028`
identifies the allocator as `g_pMemAlloc`. `VCollideFreeUserData` (`0x0000b760`)
frees non-null storage and clears the pointer. `VCollideUnload` (`0x0000b670`)
calls it before deleting solids and text.

Caveat: this covers user data only. The native loader still uses unpacked text.

## Model radius, collision hints and deferred destruction

- `CollideGetRadius` (`0x0000b190`) dispatches to the model's virtual
  `GetSphereRadius`. Compact surfaces (`0x0000bfe0`) convert the stored upper
  radius from IVP to game units. The existing virtual mesh method (`0x00035550`)
  measures from the bounds midpoint to the maximum.
- `SetCollisionHints` (`0x00023430`) replaces the two object flags returned by
  `GetCollisionHints` (`0x00023480`). In `recheck_ov_element` (`0x0004e640`),
  after movement and core exclusions, two debris objects are rejected, and a
  debris/static-solid pair bypasses the game filter in either order. Other pairs
  still use the filter. Setting hints does not wake the object or force an
  immediate collision recheck.
- `DestroyCollideOnDeadObjectFlush` (`0x00015950`) destroys a model immediately
  unless a queued dead object references it. `ClearDeadObjects` (`0x000142b0`)
  disposes of objects and queued constraints before releasing deferred models
  in insertion order. The i386 duplicate scan steps by two at `0x000159a6`; the
  port checks every entry so interleaved requests cannot double-delete.

## Alternate gravity

The environment starts with a zero alternate vector (constructor `0x00013a40`),
initialized on the gravity controller. `SetGravity` (`0x00014590`) also sets
the alternate vector when its previous fast length in IVP units is below
`1e-6f` (constant at `0x000e46b0`). `SetAlternateGravity` (`0x00014720`) and
`GetAlternateGravity` (`0x00014790`) use the existing coordinate conversion;
the second vector belongs to the standard controller (setter `0x000880a0`).

`SetUseAlternateGravity` (`0x00023700`) selects gravity on the physical core
without waking the object or attaching the controller. The controller
(`0x000880d0`) skips pinned cores and applies the selected acceleration after
damping and pending pushes. Objects sharing a core share the selection.

Core initialization (`0x00071940`) clears the flag. The object template paths
(`0x00027140`, `0x000273d0`) and transfer (`0x00014a70`) do not copy this
selector, so recreated cores start with standard gravity. The serialized layout
is unchanged.

## Contact rechecks

`CPhysicsObject::RecheckContactPoints` (`0x000234d0`) calls the existing IVP
`force_grow_friction_system` (`0x000842e0`) only when discovery is requested.
The helper temporarily changes movement state for the overlap search, restores
it and grows the friction system (`0x00077ef0`). Both paths then filter the
snapshot and wake the partners of removed contacts.

## Command history and predicted physics

The environment owns command numbers, step durations, ordered controller calls
and motion targets (`0x00016370` through `0x000169d0`). Only new command maxima
append history. Replaying a command uses its recorded duration and never
advances IVP time. Acknowledgement discards older commands when a retained
entry exists. The initial object/player entry is `-1`.

Objects expose `IPredictedPhysicsObject` only in predicted environments, using
optional history on the existing object so transfer can reconstruct it in
place. Creation and buffer restore seed history after initialization
(`0x00025d60`, `0x00026c40`, `0x00028c80`). Transfer starts a new history in
the destination. Object and controller removal invalidate pending references.
No command history enters save data.

The five states per command retain orientation, position, angular and linear
velocity, and sleep state across command start, pre-simulation, first
controller entry, last controller exit and post-simulation. Corrections
propagate across consecutive commands and into the next live step. Copies of
the last error vectors are omitted because replay arithmetic consumes the
corrected state directly.

Motion replay uses the recorded object list for each invocation, applying only
`SIM_GLOBAL_ACCELERATION` (`0x00021f50`). Player replay (`0x0002c100`) uses the
existing controller math, recorded gravity, contact planes and speed limit; it
uses the replay target for teleport permission and avoids waking the live core
on replay input. Stale reads before the retained window use the oldest start
state and skip completion.

Caveats: moving ground, teleport vetoes, multiple IVP substeps and network
correction timing still need comparison against the original client. Client
prediction still requires remote multiplayer and `cl_predictphysics 1`.

## Ragdoll text metadata

The text parser is used by both native parser entry points, with `isPacked` set
to `false` by the VCollide loader. The separate i386 packed parser (`0x00043de0`,
`0x00043e40`) is outside the scope of these two functions.

`ParseCollisionRules` (`0x00042e00`) preserves caller defaults. A
`selfcollisions` key disables subsequent `collisionpair` entries regardless of
its value; previously enabled pairs remain enabled. The native parser skips
missing sets and rejects missing indices and indices outside the 32-row bitset.
`ParseRagdollAnimatedFriction` (`0x00043020`) uses handler defaults or zeroes
before reading the friction limits and three time fields. Both forward unknown
keys to the handler and advance to the next block.

## Sphere resize and collision model diagnostics

- `SetSphereRadius` (`0x00025450`) checks for `COLLIDE_BALL`, converts the
  requested distance to IVP units and delegates to `set_extra_radius`. The
  backend updates the bounding radius on growth and recalculates the core
  bounds on shrink. No other shape is changed.
- `VCollideCheck` (`0x0000b7a0`) diagnoses fast-tracing eligibility. The
  original counts leaves matching mask `0x06`; this port uses
  `leafmap_t::HasSpans()` and stops on the first failure per solid. A missing
  map or null solid also triggers the warning. This check does not alter
  geometry; `mod_check_vcollide` defaults to off.

Caveat: optional `OBJECT_WELDING` methods remain stubbed outside this
configuration.
