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

Independent analysis and the original candidate patches live in the ignored
`build/ghidra-vphysics-reference/` directory. They are research artifacts;
integrated implementations are identified below and by source comments.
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

## Integrated object state, player contacts and simulation timing

Three further functions are reconstructed from the same reference binary:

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
  to float after subtraction. Signed tick input is not clamped. Native Release
  assembly retains double subtraction followed by float conversion, multiplication
  and addition; it does not subtract the public, already-rounded float getters.

Debug and Release tests load the actual module and IVP solver. They exercise
all 256 source/destination state pairs, matching/self synchronization and
preservation of unrelated properties; real static/dynamic friction contacts,
independent result bits, masks, player-controlled and pinned objects, and
disabled collision detection; and PSI/intermediate times, signed tick counts,
float rounding and clock reset. Each corresponding test fails with the prior
stub library. Existing gravity, floor-contact and TraceBoxAA regressions also
pass. This is native behavior verification, not a live numerical differential
test against the original i386 library. Evidence remains under ignored
`build/physics-reconstruction/`; local tests remain outside version control.

A Release replay loads a copied `sp_a1_intro6` autosave, remains stable, fires
and places portals at the security camera, detaches cameras, and transitions
to `sp_a1_intro7`. All stage markers pass and the scripted quit returns the
engine's expected status 3. The three reconstructed methods no longer issue
bringup warnings in that run. Other provisional extensions remain unsupported.

## Batch sleep for client ragdolls

`CPhysicsEnvironment::ForceObjectsToSleep` (0x00016290) converts up to 1024
objects at a time. The native wrapper ignores nonpositive counts. The client
packs only present ragdoll elements into the list to avoid uninitialized slots.

`IVP_Real_Object::disable_simulation_list` (0x00083660) skips immovable cores,
cancels queued wakes and silently unlinks contacts for simulated cores. It
copies the next PSI orientation and last PSI position into calm reference 0.
The reference time is current time minus 20 seconds, rounded to float.
The double at 0x000e6078 in the reference binary confirms the offset.
Up to 256 distinct simulation units are evaluated in encounter order after
preparing their cores. Additional units are evaluated immediately. Each
evaluation rebuilds connectivity before calculating the unit's movement state.

Debug and Release solver tests cover 1025 awake objects and an untouched
neighbor, pending wakes, duplicate entries, static and sleeping objects,
a ball-socket pair sleeping and waking together, and removal of live friction
contacts. The previous Release stub fails the batch sleep check. No live i386 comparison was performed.

An isolated Release client on `sp_a1_intro2` explicitly created a ballbot
ragdoll with `ragdoll_sleepaftertime 0`. The unmodified physics module put
all 15 awake parts to sleep in one call. All three later checks still saw
15 asleep. The previous module left all 15 awake at each check.
The probe supplied temporary client-side cache storage because the
`VCollideAllocUserData` stub returns null and `CreateRagdollCache` otherwise
crashes before sleep can run. This verifies batch sleep only. The follow-up below removes
that workaround. Local evidence is under
`build/force-sleep/` (crash-sample.txt, six-console.log, seven-console.log).

## Collision model user data

`CPhysicsCollision::VCollideAllocUserData` (0x0000b700) frees the existing
block first. A zero size leaves the pointer null. Otherwise the returned
block is also stored in `vcollide_t::pUserData`. The reference Mach-O import
at 0x00119028 identifies the allocator as `g_pMemAlloc`.
`VCollideFreeUserData` (0x0000b760) frees non-null storage and clears the
pointer. `VCollideUnload` (0x0000b670) calls it before deleting solids and text.
This change covers user data only. The native loader still uses unpacked text.

Debug and Release tests exercise 1000 load, replacement and unload cycles,
zero size, repeated frees and isolation between two models. In a Release
game on `sp_a1_intro2`, a test command triggered client ragdoll creation with
the original shared cache code and no substitute buffer. The Atlas model
received a non-null cache. With the sleep delay set to zero, all 15 parts
went from awake to asleep in one call and remained asleep for three checks.
The game completed scripted shutdown. This probe bypasses the server input
that did not trigger a client ragdoll in the earlier run. Local evidence is
under `build/vcollide-userdata/`.

## Model radius, collision hints and deferred destruction

- `CollideGetRadius` (0x0000b190) dispatches to the model's virtual
  `GetSphereRadius`. Compact surfaces (0x0000bfe0) convert the stored
  upper radius from IVP to game units. The existing virtual mesh method
  (0x00035550) already measures from the bounds midpoint to the maximum.
- `SetCollisionHints` (0x00023430) replaces the two object flags returned by
  `GetCollisionHints` (0x00023480). In `recheck_ov_element` (0x0004e640),
  after movement and core exclusions, two debris objects are rejected.
  A debris and static-solid pair bypasses the game filter in either order.
  Other pairs still use the filter. Setting hints does not wake the object
  or force an immediate collision recheck.
- `DestroyCollideOnDeadObjectFlush` (0x00015950) destroys a model immediately
  unless a queued dead object references it. `ClearDeadObjects` (0x000142b0)
  disposes of objects and queued constraints before releasing deferred models
  in insertion order. The i386 duplicate scan steps by two at 0x000159a6.
  The port checks every entry so interleaved requests cannot double-delete.

Debug and Release tests cover translated compact and virtual bounds, all 16
hint pairs with a rejecting game filter, and model destructor counts and order
during explicit cleanup, simulation and environment shutdown. The previous
library failed each group. A Release probe on `sp_a1_intro2` used the instrumented
client to create Atlas, observed all 15 parts asleep and cycled both portals.
This did not test a high-speed portal exit or live i386 equivalence.
Local evidence is under `build/physics-models/`.

## Alternate gravity

The environment starts with a zero alternate vector (constructor 0x00013a40).
The port initializes it on the gravity controller. `SetGravity` (0x00014590)
also sets the alternate vector when its previous fast length in IVP units
is below 1e-6f (constant at 0x000e46b0). `SetAlternateGravity` (0x00014720)
and `GetAlternateGravity` (0x00014790) use the existing coordinate conversion.
The second vector belongs to the standard controller (setter 0x000880a0).

`SetUseAlternateGravity` (0x00023700) selects gravity on the physical core.
It does not wake the object or attach the controller. The controller
(0x000880d0) skips pinned cores and applies the selected acceleration after
damping and pending pushes. Objects sharing a core share the selection.

Core initialization (0x00071940) clears the flag. The object template paths
(0x00027140, 0x000273d0) and transfer (0x00014a70) do not copy this selector.
Recreated cores start with standard gravity. The serialized layout is unchanged.

Debug and Release tests exercise the threshold, three-axis acceleration,
simultaneous standard and alternate gravity, switching, disabled and sleeping
objects, pinning, object buffer restore and transfer across environments.
The previous module failed the initial gravity check. A Release client probe
on `sp_a1_intro2` logged world and ragdoll settings of 600 and 386, created
Atlas, observed all 15 parts asleep and cycled the portals. Acceleration was
measured in solver tests. The game probe did not measure free fall, exercise
welding or verify a full save round trip. Local evidence is under
`build/alternate-gravity/`.

## Contact rechecks

`CPhysicsObject::RecheckContactPoints` (0x000234d0) calls the existing IVP
`force_grow_friction_system` (0x000842e0) only when discovery is requested.
The helper temporarily changes movement state for the overlap search, restores
it and grows the friction system (0x00077ef0). Both paths then filter the
snapshot and wake the partners of removed contacts.

In Debug and Release, an initially sleeping sphere next to a static surface
gained a contact before the first simulation step only with discovery enabled.
Repeated searches kept a single contact. Tests also cover filter rejection,
wake on removal, rediscovery and disabled collisions. The previous module
failed the discovery check. A Release run on `sp_a2_bridge_intro` toggled
`projector1` off and on twice, then completed scripted shutdown. The same map script
reported the missing search branch only on the previous build. Contact counts were measured in the solver tests.
Local evidence is under `build/contact-recheck/`.

## Command history and predicted physics

The environment owns command numbers, step durations, ordered controller
calls and motion targets (0x00016370 through 0x000169d0). Only new command
maxima append history. Replaying a command uses its recorded duration and
never advances IVP time. Acknowledgement discards older commands when a
retained entry exists. The initial object/player entry is -1.

Objects expose IPredictedPhysicsObject only in predicted environments.
The native implementation uses optional history on the existing object so
that transfer can reconstruct it in place. Creation and buffer restore seed
history after initialization (0x00025d60, 0x00026c40, 0x00028c80). Transfer
starts a new history in the destination. Object and controller removal
invalidate pending references. No command history enters save data.

The five states per command retain the fields used for replay (orientation,
position, angular and linear velocity, sleep state). Their phases are command
start, pre-simulation, first controller entry, last controller exit and
post-simulation. Corrections propagate across consecutive commands and into
the next live step. The original copies of the last error vectors are omitted
because the replay arithmetic consumes the corrected state directly.

Motion replay uses the recorded object list for each invocation, applying
only SIM_GLOBAL_ACCELERATION (0x00021f50). Player replay (0x0002c100) uses
the existing controller math, recorded gravity, contact planes and speed
limit. It uses the replay target for teleport permission and avoids waking
the live core on replay input. Stale reads before the retained window use
the oldest start state and skip completion. These are native safety choices.
Moving ground, teleport vetoes, multiple IVP substeps and network correction
timing still need comparison against the original client.

Local x86_64 Debug and Release tests cover 1,000 commands with pruning,
repeated replay, position and velocity corrections, unchanged IVP time,
player step-up, multiple motion targets, deletion, serialization and transfer.
Evidence is under `build/prediction/`. The client still requires remote
multiplayer and `cl_predictphysics 1`. Single-player exercises ordinary physics.
A Release smoke run on `sp_a2_bridge_intro` reached `BRIDGE_DONE` after two
disable/enable cycles. This checks ordinary simulation only.

## Ragdoll text metadata

The text parser is used by both native parser entry points. The local
VCollide loader sets isPacked to false. The separate i386 packed parser
(0x00043de0, 0x00043e40) is outside the scope of these two functions.

ParseCollisionRules (0x00042e00) preserves caller defaults. A selfcollisions
key disables subsequent collisionpair entries regardless of its value.
Previously enabled pairs remain enabled. The native parser skips missing
sets and rejects missing indices and indices outside the 32-row bitset.
ParseRagdollAnimatedFriction (0x00043020) uses handler defaults or zeroes
before reading the friction limits and three time fields. Both forward
unknown keys to the handler and advance to the next block.

Debug and Release tests verified pair order, bounds, defaults, unknown
keys and the five values. The previous Release failed the pair check.
A scan of 1,077 .phy entries in the local base and two DLC pak01 archives
found neither block. A local Atlas fixture adds both blocks to a copy of
the model. The module test loaded it through VCollideLoad, checked the
parsed data and traversed all 15 solids. A separate Release game run with
the instrumented client created and slept all 15 parts on sp_a1_intro2
and completed the portal cycle. It did not measure joint friction over
time or compare with a running i386 client. Logs are in build/ragdoll-parse/.

## Sphere resize and collision model diagnostics

`SetSphereRadius` (0x00025450) checks for COLLIDE_BALL, converts the requested
distance to IVP units and delegates to the existing set_extra_radius method.
The backend updates the bounding radius on growth and recalculates the core
bounds on shrink. No other shape is changed.

`VCollideCheck` (0x0000b7a0) diagnoses fast tracing eligibility. The original
counts leaves matching mask 0x06. This port uses leafmap_t::HasSpans() and
stops on the first failure per solid. A missing map also triggers the warning.
A null solid is treated as a missing map. This check does not alter geometry.

Local x86_64 Debug and Release tests covered growth, shrink, unchanged radius,
a non-ball object, serialization and a simulation step. The previous Release
failed the first resize. Diagnostics covered an empty set, single and RLE
spans, a cubemap-only last leaf, a 65-ledge model without a map and multiple
failing solids. Both builds emitted one warning per failing solid.
The optional OBJECT_WELDING methods remain stubbed outside this configuration.
Local evidence is under `build/physics-check/`.
An isolated Release run with mod_check_vcollide enabled on sp_a2_bridge_intro
reported fast-trace warnings and completed both bridge cycles (BRIDGE_DONE).
The default remains off.
