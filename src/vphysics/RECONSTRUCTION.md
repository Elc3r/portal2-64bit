# Reconstructed Portal 2 physics functions

Parts of Portal 2's `vphysics` were missing from the original source tree and
reconstructed by inspecting the original 32-bit Mac binary in Ghidra and
checking the assembly.

## Reference binary

Reference ID: `portal2-osx32-vphysics`.

- Steam Portal 2: `bin/osx32/vphysics.dylib`, Mach-O i386, 1,950,784 bytes.
- SHA-256: `5d2ead0cb66de0adb6c42b6569eb97fb9e570c8225ab8f712bfda0e5395a229e`.
- Mach-O UUID: `DB1FEF1C-1634-36EB-944C-D120631122F1`.

Addresses in comments refer to this i386 binary as reference locations, not
64-bit offsets or layout constants.

## Source markers

Functions derived from the reference binary are marked with
`VPHYSICS_RECONSTRUCTED`, and existing implementations compared against it are
marked with `VPHYSICS_REFERENCE_CHECKED`. Each marker notes the original symbol,
address, scope, and any known differences.

Find all marked functions from the repository root with:

```sh
rg -n 'VPHYSICS_(RECONSTRUCTED|REFERENCE_CHECKED):' src/vphysics src/ivp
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
adaptations do not guarantee bit-identical floating-point results for every
imported helper.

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

Caveat: this covers user data only. Packed keyvalues are covered below.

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

## Ragdoll text metadata and packed vcollide keyvalues

`VCollideLoad` (`0x0000b570`) packs model keyvalues text via `PackVCollideText`
(`0x000440b0`), storing the compact binary buffer in `vcollide_t::pKeyValues`
with `isPacked = true` and `descSize` set to the packed byte size.
`VPhysicsKeyParserCreate(const char *)` (`0x0000ba20`) and
`VPhysicsKeyParserCreate(vcollide_t *)` (`0x0000ba40`) dispatch through
`CreateVPhysicsKeyParser(const char *, bool)` (`0x00043ee0`) to either the text
parser (`CVPhysicsParse`) or the packed parser (`CVPhysicsPackedParser`,
`0x00043450`–`0x00043eda`).

The packed format uses a 12-byte header (version `0x100`, entry count, string
count, data size, 4-byte-aligned data offset), 8-byte `kventry_t` records, a
lowercased deduplicated string table (`CStringTable::AddString`, `0x00043330`),
and a 4-byte-aligned binary data block with 32-bit value deduplication. Known
blocks (`_g_ParseBlocks` at `0x00120b84`: `solid`, `fluid`,
`ragdollconstraint`, `animatedfriction`, `collisionrules`, `staticsolid`) encode
typed fields (`int`, `float`, `Vector`, `string`, `short[2]`, `Vector4D`) using
their static `parsefield_t` tables (`0x0012c630`–`0x0012c990`, initialized in
`0x000453d0`) and post-parse callbacks (`SetMassCenterPointer` `0x000432b0`,
`SetSelfCollisions` `0x000432d0`, `SetCollisionPair` `0x000432f0`).

Caveats: native field tables use `offsetof` for 64-bit struct layouts.
`PackVCollideText` handles non-null-terminated slices safely and returns null
if any 16-bit header offset or `descSize` would overflow, allowing
`VCollideLoad` to fall back to unpacked text instead of truncating offsets.
`SetCollisionPair` checks for a null collision set and 32-row bounds,
`ParseCollisionRules` tolerates unknown keys with a null handler, and
`CVPhysicsPackedParser::SkipBlock` delegates to `ParseCustom(NULL, NULL)` so
nested custom sub-blocks are skipped cleanly.

In the text parser (`CVPhysicsParse`), `ParseCollisionRules` (`0x00042e00`)
preserves caller defaults; a `selfcollisions` key disables subsequent
`collisionpair` entries regardless of its value while previously enabled pairs
remain enabled, skipping missing sets and out-of-range indices.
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

## Convex polyhedron conversion

`CPhysicsCollision::ConvexFromConvexPolyhedron` (`0x00008740`) checks the
`fast_poly_convert` ConVar (`0x0012c134`, default `1`, initialized in
`0x0000c360`) and dispatches to
`CVPhysicsVirtualMeshWriter::ConvertPolyhedronToLedge` (`0x00002940`), which
builds an `IVP_Compact_Ledge` directly in a single 16-byte-aligned allocation:
pairing each face with its most antiparallel opposite face for `pierce_index`,
fan-triangulating each polygon from its last edge endpoint, and wiring both
exterior `CPolyhedron` edge opposites and interior fan diagonals without
entering Ipion's 2D ear-clipper.

When `fast_poly_convert` is `0`, `ConvexFromConvexPolyhedron` pre-triangulates
polygons with more than 3 edges into a zig-zag triangle strip inside
`IVP_Template_Polygon` so `P_Sur_2D::calc_triangle_representation` (`0x000aa830`)
never receives N-gons, and falls back to `ConvexFromPlanes` (warning when
`developer >= 2`) if `convert_template_to_ledge` returns null. In the native
port, `ConvertPolyhedronToLedge` also guards degenerate inputs and
`P_Sur_2D::calc_triangle_representation` returns an error string instead of
trapping via `CORE` if an unmatched baseline occurs.

## Linear and angular drag scaling

`CPhysicsObject::GetDragInDirection` (`0x000251c0`) and
`CPhysicsObject::GetAngularDragInDirection` (`0x00025240`) both multiply the
sum of all three projected axis drag terms by `m_dragCoefficient` and
`m_angDragCoefficient`, respectively. The older Source SDK tree lacked
parentheses around the three-axis sum, applying the drag coefficient only to
the local X term and leaving Y/Z drag unscaled (e.g. causing 10x excess drag on
`prop_paint_bomb` / `futbol.mdl` with `drag = 0.1` in `sp_a3_crazy_box`).

## Phantom trigger teardown and sleeping-core tracking

`IVP_Controller_Phantom` inherits `IVP_Listener_Object` and allocates
`set_of_sleeping_cores` (`IVP_U_Set<IVP_Core>`) when both
`manage_intruding_cores` and `manage_sleeping_cores` are set (`0x0006eee0`,
initializing it to null otherwise).

- `~IVP_Controller_Phantom` (`0x0006e590`) notifies all phantom listeners with
  `core_left_volume` for every core in `set_of_cores` and
  `set_of_sleeping_cores` before firing `phantom_is_going_to_be_deleted_event`
  and detaching itself as an object listener from remaining sleeping cores.
  Without this, `CPhysicsObject::RemoveTrigger()` (used by
  `CTrigger_TractorBeam::UpdateBeam()` and `CBaseTrigger::UpdateOnRemove()`)
  dropped triggers without firing `EndTouch`, leaking player tractor-beam
  reference counts (`m_nTractorBeamCount`) and zero gravity (`FLT_MIN`).
- `mindist_left_volume` (`0x0006ec50`) retains cores whose object transitioned
  to `IVP_MT_NOT_SIM` in `set_of_sleeping_cores` with an object listener instead
  of firing `core_left_volume`; `mindist_entered_volume` (`0x0006e9b0`) clears
  re-entering sleeping cores without duplicating `core_entered_volume`.
- `event_object_revived` (`0x0006e8c0`) and `event_object_deleted`
  (`0x0006e9a0`, delegating to `event_object_revived`) detach the object
  listener, remove the core from `set_of_sleeping_cores`, and fire
  `core_left_volume` if the core is no longer intruding.
- `wake_all_sleeping_objects` (`0x0006e840`) calls `ensure_in_simulation()` on
  every core in `set_of_sleeping_cores` and `set_of_cores`.

## Invalid mindist backside piercing and loop-check list

- `IVP_Mindist::recalc_invalid_mindist` (`0x00058600`) tracks `pierce_counter`
  and retries `recalc_mindist_sub()` after `mms.pierce_mindist()` while
  `++pierce_counter < IVP_MAX_PIERCINGS` (`2`), matching `recalc_mindist`
  (`0x00058800`). Without this retry loop, any newly created phantom mindist
  whose initial synapse triangle faced away from the intruding body returned
  `IVP_MDRR_INTRUSION` immediately after piercing, causing
  `insert_and_recalc_phantom_mindist` (`0x0004d3d0`) to fire a spurious
  `mindist_entered_phantom` / `StartTouch` (followed by `EndTouch` on the next
  step) hundreds of units away from long thin triggers such as
  `trigger_tractorbeam` (e.g. killing catapult launch speed in
  `sp_a4_tb_wall_button`).
- `IVP_Mindist_Minimize_Solver::check_loop_hash` (`0x00058420`) uses the
  stack-allocated `IVP_LOOP_LIST_SIZE 256` array instead of heap-allocating an
  `IVP_Hash`, searching indices `loop_hash_size - 1` down to `0` (avoiding the
  off-by-one read of `loop_hash[loop_hash_size]` in the older tree) and storing
  `intp` entries so 64-bit `IVP_Compact_Edge` pointers are not truncated.
