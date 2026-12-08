# Enemy Implementation Plan

## Goal

Add a reusable enemy runtime with type-specific behavior, map and player
collision, and level-driven placement. The first enemy, TST, is a simple
grounded enemy that idles until the player is near, pursues the player, and
plays a jab when close. The implementation status below distinguishes completed
code and build checks from runtime validation that still needs to be performed.

## Implementation status

The shared runtime, TST behavior, TEST roster and placements, converted
animation sheets, and game-loop integration for steps 1-5 are implemented.
The project build and PNG-to-BIN converter tests pass. Step 6 still needs
in-game checks for collision, scrolling, reset/switching, and PAL/NTSC timing.
Step 7, which adds damage and death behavior, is intentionally not implemented.

## Existing foundation

- `src/game_state.h` already defines a bounded enemy placement array and
  `LEVEL_MAX_ENEMIES`.
- `src/utils.c` already parses `ENEMY1_N`, `ENEMY2_N`, and legacy `ENEMY_N`
  placements from OBJMAP files.
- `cd/LVL/TEST/MOD/TEST.OBJMAP` already contains `ENEMY1_1` at `(1440, 384)`.
- The level loader currently stores placements but does not instantiate or
  update enemy entities.
- The `cd/CPU/` asset tree does not exist yet.

## Runtime structure

Add shared enemy lifecycle and behavior in `src/enemy.c` and `src/enemy.h`.
Keep common state there: archetype, world position, facing, movement and
collision state, animation state, health, and alive/attack timing. Add a
separate implementation for each enemy under `src/enemies/`, beginning with
`enemy_tst.c` and `enemy_tst.h`. Keep type-specific AI, animation definitions,
local animation indices and selection, and tuning in that implementation;
keep common level integration and entity management in the base module. Add
new C files to the explicit `SRCS` list in `makefile`.

Store enemy positions in world coordinates. Convert to the same coordinate
space used by the existing player and map collision code for collision tests,
and subtract the level map offsets when drawing. Update enemies and their
animations on the fixed 60 Hz simulation step alongside the player; initialize
and reset them when a level loads or resets.

Use the existing collision-mask approach as the reference for ground, slope,
and wall behavior, but give enemy types explicit collision bounds rather than
assuming the player hitbox fits. Keep movement in fixed-point form and test
against the actual collision map.

## Level roster and placements

Keep OBJMAP responsible for placement coordinates and instance IDs. Define
each level's enemy roster directly in its `level_descriptor` in `src/level.c`,
using `enemy_archetype_id` values instead of a separate roster file or parser.
Resolve `ENEMY1_1` as type slot 1 and instance ID 1, then use that level's
first roster entry to select the enemy implementation. Validate that every
placed type slot has a valid archetype. This keeps placement data in OBJMAP
while making level composition explicit in code.

## TST behavior and assets

Use a small state machine:

1. **Idle:** play the looping idle animation until the player is within the
   detection radius.
2. **Pursue:** face and move toward the player until entering attack range;
   maintain ground and wall collision.
3. **Attack:** play the jab once, with a cooldown before another attack.

The source animation sheets are in
`projFiles/Nov 16th (woodcutting animation added)/`:

| Animation | Source | Dimensions | Frames |
|-----------|--------|------------|--------|
| Idle | `Idle/Player Idle 48x48.png` | 480 x 48 | 10 |
| Run | `Run/player run 48x48.png` | 384 x 48 | 8 |
| Punch jab | `Punch Jab/Player Jab 48x48.png` | 480 x 48 | 10 |

Convert the PNG sheets with `tools/png_to_jo_bin.py` into `IDLE.BIN`,
`RUN.BIN`, and `PUNCH.BIN` under `cd/CPU/TST/`. Verify frame dimensions,
transparency, and playback in-game. Idle and run should loop; punch should be
one-shot. Follow Jo Engine's CD directory rule: enter `CPU`, then `TST`, as
separate directory changes.

## Sprite memory

The player currently uses one replaceable VDP1 sprite slot. TST's 28 animation
frames are loaded as individual VDP1 sprites, shared by every TST instance;
the runtime keeps only their sprite IDs and a small frame-copy buffer in main
RAM. This avoids duplicating frame textures per enemy and avoids a large
additional main-RAM animation cache. The frames require about 129 KiB of VDP1
texture data before engine overhead. Allocation failures are reported during
asset loading. Bound active enemy counts and verify available VDP1 memory
before increasing the current placement cap.

## Health and combat follow-up

Include current and maximum health and a dead/alive state in the shared enemy
state now. Define an attack hit window or hitbox for TST and keep player/enemy
overlap checks available to the runtime. Treat actual damage, knockback,
invulnerability timing, player attacks damaging enemies, and enemy death
handling as the next combat step once the movement and animation loop works.
Do not conflate an attack animation with a confirmed hit.

## Integration and validation order

1. [x] Add the common enemy runtime and TST-specific implementation.
2. [x] Define and validate each level's code-based enemy roster, then
   instantiate parsed OBJMAP placements during level initialization and reset.
3. [x] Convert and load TST's three animation sheets from `cd/CPU/TST/`.
4. [x] Update and draw enemies in the existing game loop, using world position
   and the active level's map offsets.
5. [x] Add the TEST-level placement at `(1440, 384)` and implement grounded
   movement, detection, pursuit, facing, attack range, jab playback, and
   cooldown.
6. [ ] Verify in-game camera scrolling, simultaneous player/enemy animation,
   level reset and switching, asset-load errors, and PAL/NTSC timing. The
   build passes, but runtime checks remain outstanding.
7. [ ] Add and test player/enemy damage, hit reactions, and death behavior as a
   separate combat increment. Not part of the current implementation.
