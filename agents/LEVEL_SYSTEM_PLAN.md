# Level System Implementation Plan

This document describes the level runtime and Tiled asset-export
implementation. Collectibles remain intentionally deferred.

## Goals

The level implementation must:

- Switch dynamically between all programmed levels.
- Use a central list/registry of level definitions.
- Load level-specific maps, textures, 3D models, and gameplay objects.
- Derive gameplay start and checkpoint positions from Tiled object data.
- Export separate MOD and OBJ object layers.
- Keep source PNG files in `projFiles/cd/` and generated TGA files in `cd/`.
- Defer collectible implementation.

## Planned level list

Use a fixed C enum so every level switch can be validated at compile time:

```c
typedef enum
{
    LEVEL_TEST,
    LEVEL_Z1A1,
    LEVEL_Z1A2,
    LEVEL_Z2A1,
    LEVEL_Z2A2,
    LEVEL_Z3A1,
    LEVEL_Z3A2,
    LEVEL_Z4A1,
    LEVEL_Z4A2,
    LEVEL_FINAL
} level_id;
```

The list is only an example of the initial levels requested by the project.
Additional act or zone levels can be inserted before `LEVEL_FINAL` and added to
the level descriptor table. The level enum and descriptor table should be kept
in one level-system source file rather than duplicated in input, game, and
player code.

The current runtime registers TEST through FINAL. Only TEST and Z1A1 currently
have complete runtime assets; preflight rejects unavailable later levels
without clearing the active level.

Each level descriptor should contain:

- Level ID.
- CD zone directory, such as `TEST`, `ZONE1`, or `ZONE2`.
- Level prefix, such as `TEST`, `Z1A1`, or `Z1A2`.
- Graphics texture pack filename.
- Graphics `.MAP` filename.
- Collision texture pack filename.
- Collision `.MAP` filename.
- `.MODMAP` filename.
- `.OBJMAP` filename.
- Optional 3D camera and sky settings.

The first implementation may use a static table of descriptors in
[src/level.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/level.c).
String lookups should not be used during normal gameplay. A valid level ID
should resolve through a direct table index.

## Level runtime API

Recommended public APIs:

```c
bool level_load_assets(level_id id, level_state *level);
bool level_switch(level_id id, level_state *level);
void level_reset(level_state *level);
void level_draw(const level_state *level);
```

The exact API can be reduced after implementation review, but the runtime should
separate asset switching from ordinary frame/reset behavior:

- `level_load_assets(level_id, level_state *)` loads the descriptor's assets
  and parsed placements into the supplied state.
- `level_switch(level_id, level_state *)` preflights the target assets, then
  clears and loads the selected level.
- `level_reset(level_state *)` restores the level's runtime state.
- `level_draw(const level_state *)` draws the active level.

[src/game.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/game.c)
should coordinate level switches with player reset and CD audio. It should not
contain hard-coded zone directories or map filenames.

## Dynamic level-switch sequence

A level switch should follow this order:

1. Pause CD audio if it is currently playing.
2. Validate the requested level ID and preflight its required files while
   preserving the active level if a target is unavailable.
3. Exit the CD directory stack to the root.
4. Clear active models and gameplay object arrays.
5. Enter `LVL`, then the selected level's zone directory.
6. Load the graphics texture pack.
7. Load the graphics map.
8. Load the collision texture pack.
9. Load the collision map.
10. Load and parse the level's `.MODMAP`.
11. Load and parse the level's `.OBJMAP`.
12. Set the level's camera and background settings.
13. Reset the level state and player from the `Start` position.
14. Restore CD audio if it was paused for asset loading.

The implementation must restore the CD directory stack even when an asset load
fails. Directory cleanup and error reporting should be centralized rather than
dependent on the current hard-coded path sequence.

The temporary debug level-switch trigger will be controller input. The input
module should expose a level-switch request while [src/game.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/game.c)
performs the actual switch. The permanent campaign-transition logic can call
the same level API later.

## Runtime level state

[src/game_state.h](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/game_state.h)
should gain level identity and parsed gameplay placement data:

```c
typedef enum
{
    LEVEL_OBJECT_START,
    LEVEL_OBJECT_END,
    LEVEL_OBJECT_CHECKPOINT,
    LEVEL_OBJECT_ENEMY
} level_object_type;

typedef enum
{
    LEVEL_ENEMY_TYPE_1,
    LEVEL_ENEMY_TYPE_2
} level_enemy_type;
```

The runtime state stores start/end coordinates, respawn coordinates, a
checkpoint ID, and fixed-size checkpoint and enemy placement arrays. The
player is positioned at the Tiled start/respawn point while map offsets keep
the player at the existing screen anchor.

```c
typedef struct
{
    int map_x;
    int map_y;
    level_id id;
    int start_x;
    int start_y;
    int end_x;
    int end_y;
    int respawn_x;
    int respawn_y;
    unsigned short checkpoint_count;
    unsigned short enemy_count;
    unsigned short active_checkpoint;
    bool has_end;
    level_checkpoint checkpoints[LEVEL_MAX_CHECKPOINTS];
    level_enemy_placement enemies[LEVEL_MAX_ENEMIES];
} level_state;
```

Checkpoint and enemy arrays should remain fixed-size and bounded for Saturn
memory constraints:

- `level_checkpoint` containing ID, X, and Y.
- `level_enemy_placement` containing enemy type, instance ID, X, and Y.

No dynamic heap growth should be used for placement parsing. Export validation
and runtime capacity constants should make out-of-range placement counts an
explicit error.

Checkpoint activation occurs when the placed point overlaps the player's
collision bounds. It updates `active_checkpoint` and the respawn coordinates.
Collectibles remain deferred.

## Tiled object conventions

Maps may contain at most one object layer named `MOD` and at most one named
`OBJ`. Each is optional for export; a playable level must provide an `OBJ`
layer with exactly one `Start`.

### MOD

`MOD` contains existing 3D model placements.

- The object name is the JOM basename by default.
- Numeric and descriptive suffixes continue to resolve by text before `_`.
- `joengineModel` remains the explicit JOM filename override.
- `MOD` exports to `<prefix>.MODMAP`.
- Point objects only are accepted.

Example:

```text
House_1
```

exports to:

```text
HOUSE.JOM	97	415
```

### OBJ

`OBJ` contains gameplay objects.

Supported names:

- `Start`
- `End`
- `Checkpoint_1`, `Checkpoint_2`, and so on.
- `Enemy1_1`, `Enemy1_2`, and so on.
- `Enemy2_1`, `Enemy2_2`, and so on.
- Legacy `Check_N` and `Enemy_N` names are aliases for `Checkpoint_N` and
  `Enemy1_N`.

Point objects only are accepted. Object coordinates should use the existing
normalized origin and layer/group offset calculations.

Proposed `.OBJMAP` format:

```text
START	100	250
END	950	250
CHECKPOINT_1	400	250
ENEMY1_1	600	240
ENEMY2_1	700	240
```

An alternate binary or compact file format is not recommended for the first
implementation. The existing text parser pattern is simpler to inspect,
modify, and test. The runtime should still validate line length, count, and
coordinate range.

## OBJ parsing rules

### Start

- Exactly one `Start` object should exist.
- Its coordinates initialize `start_x`, `start_y`, and `respawn_x`,
  `respawn_y`.
- The player reset API will use these values instead of
  `PLAYER_START_X`/`PLAYER_START_Y`.

### End

- Zero or one `End` object is allowed.
- If present, its coordinates are stored in level state for later level-completion
  detection.

### Checkpoints

- Names use `Checkpoint_N`; legacy `Check_N` is accepted.
- `N` must be a positive integer.
- Duplicate IDs are invalid.
- Touching the placed point updates the player's respawn coordinates.

### Enemy1 and Enemy2

- Names use `Enemy1_N` or `Enemy2_N`.
- The prefix maps to a future C enemy type:
  `Enemy1` -> `LEVEL_ENEMY_TYPE_1`; `Enemy2` ->
  `LEVEL_ENEMY_TYPE_2`.
- Instances with the same type and ID are invalid.
- Legacy `Enemy_N` is stored as type 1 until the Tiled source assigns an
  explicit enemy type.
- Each level's `level_descriptor` in `src/level.c` maps enemy type slots
  directly to `enemy_archetype_id` values; no separate roster asset is needed.
- The runtime stores placements now but does not add AI or rendering behavior
  in this phase.
- Unknown object categories should fail exporter validation instead of being
  silently ignored.

## Tiled exporter changes

Primary changes belong in
[tools/tiled_to_jo_map.py](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/tools/tiled_to_jo_map.py).

### Required changes

- Select the object layer by exact name `MOD` for model placements.
- Select the object layer by exact name `OBJ` for gameplay placements.
- Permit either object layer to be absent; reject multiple layers of the same
  name. A playable OBJ layer requires exactly one `Start`.
- Keep tile-layer selection independent from object-layer selection.
- Preserve existing support for `Graphics` and `Collision`.
- Export `<prefix>.MODMAP` only when `MOD` has placements.
- Export `<prefix>.OBJMAP` when `OBJ` has placements.
- Preserve normalized coordinates for infinite and finite maps.
- Preserve group offsets, object offsets, and whole-pixel object positions.
- Validate 8.3 JOM filenames.
- Validate positive placement counts and coordinate ranges.
- Limit MOD placements to 32 and checkpoints/enemies to 16 each.
- Reject unsupported shapes and unknown OBJ names.

The current name `ObjectLayer` should not be treated as a standard gameplay
layer. Existing Z1A1 TMX data will need to rename or split it:

- Existing house placements move under `MOD`.
- Gameplay objects move under `OBJ`.

### Recommended internal model

Add separate dataclasses or typed placement structures for:

```text
ModelPlacement
GameplayObjectPlacement
```

Gameplay object placement should retain a parsed object type and parsed
instance/type ID rather than exporting only raw object names.

## PNG and TGA asset staging

### Source location

Editable PNG source files will be stored under:

```text
projFiles/cd/LVL/<ZONE>/TEX/
```

Examples:

```text
projFiles/cd/LVL/ZONE1/TEX/
projFiles/cd/LVL/TEST/TEX/
```

### Runtime location

CD runtime files will be stored under:

```text
cd/LVL/<ZONE>/TEX/
cd/LVL/<ZONE>/MAP/
cd/LVL/<ZONE>/MOD/
```

Only keyed `.TGA` and generated/converted Jo Engine assets belong in runtime
directories. PNG files should not be copied into `cd/LVL/<ZONE>/TEX/`.

### Build tooling

Update
[.github/skills/build-zone-assets/scripts/build_zone_assets.py](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/.github/skills/build-zone-assets/scripts/build_zone_assets.py)
to:

1. Read PNG files from `projFiles/cd/LVL/<ZONE>/TEX/`.
2. Convert keyed TGA files into `cd/LVL/<ZONE>/TEX/`.
3. Discover matching TMX maps by level prefix.
4. Export `.MAP` files to `cd/LVL/<ZONE>/MAP/`.
5. Export `.MODMAP` files to `cd/LVL/<ZONE>/MOD/`.
6. Export `.OBJMAP` files to `cd/LVL/<ZONE>/MOD/`.
7. Apply the existing TMX stem image-name mapping.

Tiled `.TMX` and `.TSX` files remain under [projFiles/](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/projFiles).

Update:

- [.github/skills/build-zone-assets/SKILL.md](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/.github/skills/build-zone-assets/SKILL.md)
- [tools/README.md](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/tools/README.md)

No behavior changes are needed in
[tools/png_to_keyed_tga.py](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/tools/png_to_keyed_tga.py);
it already accepts separate input and output directories.

## Runtime code sections to change

### [src/game_state.h](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/game_state.h)

- `level_state` contains level identity, parsed start/end, respawn, checkpoint,
  and enemy placement state.
- Checkpoint and enemy arrays have fixed capacities.

### [src/level.h](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/level.h)

- Replace the hard-coded level-load API.
- Add level switch/select declarations.
- Optionally expose read-only level object accessors.

### [src/level.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/level.c)

- Add the level descriptor table.
- Remove fixed `Z1A1` and `ZONE1` names from load/reset logic.
- Generalize all texture, map, and model loading by descriptor.
- Add `.OBJMAP` parsing.
- Store parsed Start, End, checkpoints, and enemy placements.
- Reset model counts and runtime object counts on level switch.
- Use selected level paths when entering and exiting CD directories.
- Add robust cleanup on every load failure.
- Keep 3D model drawing and coordinate projection intact.

### [src/game.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/game.c)

- Initialize one default level explicitly.
- Replace direct reset behavior with level-selection orchestration.
- Coordinate level loading with player reset.
- Handle CD pause/resume around level asset loading.

### [src/player.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/player.c)

- Remove `PLAYER_START_X` and `PLAYER_START_Y`.
- Change `player_reset` to use a level start position or full `game_state`.
- Allow checkpoint respawn positions to replace the initial start position.
- Preserve existing character switching and animation behavior.

### [src/player.h](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/player.h)

- Update `player_reset` only if the player function's signature changes.

### [src/input.c](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/input.c)

- Add a temporary edge-triggered level-switch request.
- Preserve existing input-edge clearing between simulation steps.
- Keep level selection separate from movement/actions.

### [src/input.h](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/src/input.h)

- Declare level-switch request helpers if they are added.

### [makefile](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/makefile)

- Add only a separate enemy or level implementation file if implementation
  complexity warrants splitting source files.
- Keep level and enemy modules included in `SRCS` if a new file is introduced.

## Tests

Add or update tests in
[tests/test_tiled_to_jo_map.py](/home/reegan/Dev/Saturn/joengine-2026.6/Projects/PD_wings/tests/test_tiled_to_jo_map.py):

- Model objects export only from `MOD`.
- Gameplay objects export only from `OBJ`.
- Existing `ObjectLayer` fixtures are renamed or split.
- `Start`, `End`, and checkpoint objects export correctly.
- `Enemy1_1` and `Enemy2_1` parse into distinct enemy types.
- Duplicate or malformed checkpoint IDs fail clearly.
- Duplicate or malformed enemy IDs fail clearly.
- Unknown OBJ object names fail clearly.
- Non-point OBJ objects fail clearly.
- Missing MOD/OBJ layers follow a documented policy.
- `.MODMAP` and `.OBJMAP` are generated for the same level prefix.
- Object coordinates preserve tile origin and group/object offsets.
- Runtime filenames remain valid Jo Engine 8.3 names.

No collectible tests are needed in this implementation phase.

## Verification procedure

1. Export Z1A1 and confirm it produces:
   - `Z1A1G.MAP`
   - `Z1A1C.MAP`
   - `Z1A1.MODMAP`
   - `Z1A1.OBJMAP`
2. Confirm `cd/LVL/ZONE1/TEX/` contains keyed TGAs and texture packs, not PNGs.
3. Confirm `projFiles/cd/LVL/ZONE1/TEX/` contains the editable PNG sources.
4. TEST and Z1A1 are built and registered. Later IDs are registered but cannot
   be loaded until their runtime assets and OBJMAPs exist.
5. Level-load paths preflight required files and centralize CD-root cleanup;
   verify CD behavior on hardware/emulator when available.
6. Verify `Start` sets the player initial position.
7. Verify `End` coordinates are stored and available to future completion logic.
8. Checkpoint point overlap updates respawn coordinates; hardware gameplay
   validation remains outstanding.
9. Verify `Enemy1` and `Enemy2` placements are parsed and stored.
10. Verify actual enemy behavior remains deferred and does not crash the level.
11. Run the complete Python test suite.
12. The unified 240-line build completes successfully; runtime validation at
    both PAL and NTSC refresh rates remains outstanding.
13. Level switching with CD audio playing/paused still needs hardware/emulator
   validation.

## Implementation sequence

1. ~~Introduce level IDs and the level descriptor table.~~ [Completed]
2. ~~Change level loading to take a level ID.~~ [Completed]
3. ~~Add the OBJ exporter and `.OBJMAP` format.~~ [Completed]
4. ~~Parse OBJ data in `level.c`.~~ [Completed]
5. ~~Move player start position to the parsed Start object.~~ [Completed]
6. ~~Add temporary controller-driven level switching.~~ [Completed]
7. ~~Split/rename Z1A1's Tiled object layers.~~ [Completed]
8. ~~Update the asset-build tooling and source PNG staging.~~ [Completed]
9. ~~Add exporter tests.~~ [Completed]
10. ~~Add checkpoint state and respawn handling.~~ [Completed]
11. ~~Store enemy placements without implementing enemy behavior.~~ [Completed]
12. Defer collectibles until their behavior and visual assets are defined.
    [Intentionally deferred]
