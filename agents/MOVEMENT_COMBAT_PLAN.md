All research is done. Here is the complete plan, ready to save to a file (e.g. `agents/MOVEMENT_COMBAT_PLAN.md`).

---

# Movement & Enemy Interaction Completion Plan

**Goal:** Implement player/enemy action states, health & damage, per-character attacks (SAM: melee + air spin + slide, REI: 8-directional bow-style projectiles + roll), remove the wall-like body collision between player and enemies, and finish the remaining steps (6 & 7) of `agents/ENEMY_IMPLEMENTATION_PLAN.md`.

**How to use this plan (for the implementing agent):**

1. **Create a todo list first** — use the exact todo list in the final section, in that order, tracking one at a time.
2. Work step by step; after each step run `make` (via `compile.sh`) and confirm the build passes before moving on.
3. **Style rules** (apply to all changes):
   - 4-space indentation, descriptive names, small single-purpose functions.
   - State transitions must be readable: one function per state transition, brief comment at each transition (e.g. `// HURT: enter hurt state, gain invulnerability`).
   - No magic numbers: every tunable gets a named `#define` near the top of its file, in a "tuning" group.
   - Keep shared logic in base files (`player.c`, `enemy.c`, `utils.c`, `game_state.h`); character-specific values live in `player_rei.c`/`player_sam.c`, enemy-specific AI in `src/enemies/`.
   - New helper functions go in `src/utils.c`/`utils.h` — **check `utils.c` first for an existing equivalent before adding** (verified: `utils.c` currently contains only `cd_return_to_root` at L423 and `level_load_assets` at L527; there are **no** existing rect/circle overlap helpers, so new ones are not duplicates).

## 1. Verified current state (references for token savings)

| Fact | Where |
|---|---|
| Player state fields (`attack_animation_active`, `down_move_active`, `can_jump`, `wall_collision`) | `src/game_state.h` (`player_state`) |
| Enemy state already has `health`, `max_health`, `alive`, `attack_cooldown`, collision bounds | `src/game_state.h` (`enemy_state`) |
| `enemy_behavior_state` = `IDLE`, `CHASE`, `ATTACK` | `src/game_state.h` |
| Player physics/movement + **enemy wall-blocking** (to remove) | `src/player.c` `player_update()` L440; blocker call at L479 (`enemy_blocks_player_at_map_x`) |
| Enemy movement + **player-blocking** (to remove) | `src/enemy.c` `move_horizontally()` L418 (`overlaps_player_at_x`, defined L333); public `enemy_blocks_player_at_map_x()` L354, declared in `enemy.h` L43 |
| Flag-based (not stateful) animation selection | `src/player.c` `player_update_animation()` L516 |
| Character definitions: `down_move_animation`, `grounded_attack`, `aerial_attack` already exist | `src/player_character.h`; `player_rei.c`, `player_sam.c` |
| REI animations: IDLE 15f/6, RUN 8f/4, JUMP 6f/4, WALL 6f/4, ROLL 7f/3 (loops), SHOOT 10f/3 (one-shot), RSHOOT 8f/3 (one-shot) | `src/player_rei.c` |
| SAM animations: IDLE 10f/6, RUN 8f/4, JUMP 6f/4, WALL 6f/4, SLIDE 8f/3 (loops), STAB 7f/3 (one-shot, 96px source frames, crop_x 24), SPIN 6f/3 (one-shot) | `src/player_sam.c` |
| Enemy base runtime: VDP1 sprite-per-frame, `ENEMY_FRAME_CAPACITY` = **40** (TST uses 38: 10 idle + 8 run + 10 punch + 10 death) | `src/enemy.c` |
| Player frame cache: `PLAYER_RAM_FRAME_CAPACITY` = **74** (REI uses all 74: 15+8+6+6+7+10+8+4+10) | `src/player.c` |
| Game loop order: input snapshot → player input → player physics → action state → enemies → player animation; sim at 60 Hz fixed steps | `src/game.c` `game_update_simulation()` |
| Buttons: **C = jump, B = attack, X = character switch, START = reset, START+L/R = level switch**; `g_left_held/g_right_held/g_down_held`, press-edge flags for C/B | `src/input.c` |
| TST AI: idle/chase/attack with detection 160, attack range 36, cooldown 45; `max_health` 3 | `src/enemies/enemy_tst.c` |
| Checkpoint respawn already wired: `level_update_checkpoint` tracks `active_checkpoint`, sets `level->respawn_x/y`; `player_reset` uses them | `src/level.c` L188, `src/player.c` `player_reset()` L355 |
| Engine collision APIs | `jo_engine/jo/map.h`: `jo_map_per_pixel_vertical_collision()` L66, `jo_map_hitbox_detection_custom_boundaries(layer, x, y, w, h)` L69 (returns tile attribute or `JO_MAP_NO_COLLISION`) |
| Engine physics sign convention: **`speed_y` is "y down: < 0 going up"**, `jump_speed_y = -7` | `jo_engine/jo/physics.h` L55, L76–79, L190 |
| **Coordinate convention (critical):** all collision queries are done in **world/map coordinates**; screen position = world − `(level->map_x, level->map_y)`. Player stores screen-relative x/y (probes at `map_x + player->x`); enemies store world x/y (probe directly at `enemy->x`, draw at `enemy->x - map_x`). | `src/player.c`, `src/enemy.c` |
| Makefile has an explicit `SRCS=` list — every new `.c` must be added to it | `makefile` |
| PNG→BIN converter: `tools/png_to_jo_bin.py <input> [-o out | --output-dir dir] [--alpha-threshold N] [--overwrite]` | `tools/png_to_jo_bin.py` |
| Existing plan to finish: steps **6** (in-game verification) and **7** (damage/death — implemented by this plan) | `agents/ENEMY_IMPLEMENTATION_PLAN.md` |

## 2. Confirmed design decisions (asked user, 15 Dec 2026)

- Health/damage: **player 100, TST 30, contact damage 10, melee 20, ranged 15** (defaults kept).
- Player death: **respawn at checkpoint** (play a short death animation first).
- Enemy death: **placeholder death animation for TST**, then removal.
- REI projectile: speed 8 px/step, despawns on wall contact, max 3 on screen, lifetime 90 frames.
- Roll/slide input: **existing down-move** (D-pad down + left/right held).
- Touching an enemy **always damages the player** (including when landing on top of it).
- **No HUD changes** (health is internal state only).

## 3. Asset conversion (do this first, it gates everything)

Source sheets (verified dimensions):

| Asset | Source | Size | Frames |
|---|---|---|---|
| HURT.BIN | `projFiles/Nov 16th (woodcutting animation added)/Hurt-Damaged/Player Hurt 48x48.png` | 192×48 | 4 of 48×48 |
| DEATH.BIN | `projFiles/Nov 16th (woodcutting animation added)/Death/Player Death 64x64.png` | 480×48 | 10 of 48×48 |
| BOOKS.BIN (arrow placeholder) | `projFiles/Pack 01 (Pixel Art)/PNG/books.png` | 18×8 | single sprite |

Commands (run from repo root):

```bash
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Nov 16th (woodcutting animation added)/Hurt-Damaged/Player Hurt 48x48.png" \
  -o cd/CHAR/REI/HURT.BIN
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Nov 16th (woodcutting animation added)/Death/Player Death 64x64.png" \
  -o cd/CHAR/REI/DEATH.BIN
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Nov 16th (woodcutting animation added)/Hurt-Damaged/Player Hurt 48x48.png" \
  -o cd/CHAR/SAM/HURT.BIN
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Nov 16th (woodcutting animation added)/Death/Player Death 64x64.png" \
  -o cd/CHAR/SAM/DEATH.BIN
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Nov 16th (woodcutting animation added)/Death/Player Death 64x64.png" \
  -o cd/CPU/TST/DEATH.BIN
./image-tools/bin/python3 tools/png_to_jo_bin.py \
  "projFiles/Pack 01 (Pixel Art)/PNG/books.png" \
  -o cd/CHAR/REI/BOOKS.BIN
```

## 4. Step-by-step implementation

### Step 1 — `src/game_state.h`: new states, health, projectile pool

Add a player action-state enum and extend `player_state`:

```c
typedef enum
{
    PLAYER_ACTION_IDLE,
    PLAYER_ACTION_RUN,
    PLAYER_ACTION_JUMP,
    PLAYER_ACTION_WALL,
    PLAYER_ACTION_DOWN_MOVE,  /* REI roll / SAM slide */
    PLAYER_ACTION_ATTACK,
    PLAYER_ACTION_HURT,
    PLAYER_ACTION_DEAD
} player_action_state;
```

`player_state` additions:

```c
player_action_state action;          /* replaces flag-based selection */
unsigned short action_timer;         /* frames remaining in HURT/DEAD */
unsigned short invulnerability;      /* frames of immunity left */
unsigned short health;
unsigned short max_health;
bool attack_has_hit;                 /* melee hit already landed this attack */
signed char aim_dx;                  /* -1..1, REI shot direction */
signed char aim_dy;
```

- Add `#define PLAYER_MAX_HEALTH (100)` and `#define GAME_MAX_PROJECTILES (3)`.
- Projectile pool (world coordinates, integer velocity):

```c
typedef struct
{
    bool active;
    int x;
    int y;
    int vx;
    int vy;
    unsigned short life;
    unsigned short damage;
} projectile_state;
```

- Add `projectile_state projectiles[GAME_MAX_PROJECTILES];` to `game_state`.
- Extend `enemy_behavior_state` with `ENEMY_BEHAVIOR_HURT` and `ENEMY_BEHAVIOR_DEAD`.
- Add to `enemy_state`: `bool attack_has_hit;` and `bool death_animation_finished;`.

### Step 2 — `src/player_character.h`: character attack configuration

Add an attack-type enum and per-character hitbox/damage config so the base state machine in `player.c` stays generic:

```c
typedef enum
{
    PLAYER_ATTACK_PROJECTILE,  /* REI: spawns a projectile */
    PLAYER_ATTACK_MELEE_FRONT, /* SAM stab: rect in front */
    PLAYER_ATTACK_MELEE_SPIN   /* SAM air spin: circle around body */
} player_attack_type;
```

`player_character_definition` additions:

```c
player_attack_type grounded_attack_type;
player_attack_type aerial_attack_type;
unsigned short attack_damage;
int melee_box_left;      /* offsets relative to the character's 48x48 origin */
int melee_box_top;
int melee_box_right;
int melee_box_bottom;
unsigned char melee_active_first_frame;  /* inclusive frame index */
unsigned char melee_active_last_frame;
int spin_radius;
```

### Step 3 — `src/player_rei.c` / `src/player_sam.c`: fill the config + new animations

Add `PLAYER_ANIMATION_HURT` and `PLAYER_ANIMATION_DEAD` to the `player_animation_slot` enum in `player_character.h` (after `PLAYER_ANIMATION_ATTACK_AIR`, before `PLAYER_ANIMATION_COUNT`).

- **REI** (`player_rei.c`): both attack types = `PLAYER_ATTACK_PROJECTILE`, damage 15. Add to `g_animations`:
  - `{ PLAYER_ANIMATION_HURT, "HURT.BIN", 4, 48, 48, 48, 0, 4, false }`
  - `{ PLAYER_ANIMATION_DEAD, "DEATH.BIN", 10, 48, 48, 48, 0, 3, false }`
- **SAM** (`player_sam.c`): grounded = `MELEE_FRONT` (box `35, 10, 75, 40`, active frames `2..5`, damage 20), aerial = `MELEE_SPIN` (radius 30, active frames `1..4`, damage 20). Add the same two HURT/DEATH animation entries.
- **Frame-capacity bumps (required, verified above):**
  - `src/player.c`: `PLAYER_RAM_FRAME_CAPACITY` 60 → **74** (REI total becomes 15+8+6+6+7+10+8+4+10 = 74).
  - `src/enemy.c`: `ENEMY_FRAME_CAPACITY` 28 → **40** (TST becomes 10+8+10+10 = 38). VDP1 texture data rises to ~176 KiB across enemy frames; verify available VDP1 memory and bump further if allocation fails at runtime.
  - Set `JO_GLOBAL_MEMORY_SIZE_FOR_MALLOC` to **360448** in `makefile` and IntelliSense settings to fit the program and engine work area while preserving Jo's high-work-RAM allocator zone.
  - `compile.sh` must propagate `make` failures; remove any unconditional successful exit.

### Step 4 — `src/player.c`: state machine, damage, death

Replace the flag-based flow with an explicit state machine. Keep `player_update` (physics/movement) and `player_update_animation` (slot selection) separate; add a new `player_update_action_state(player_state *player)` called at the start of the sim step (from `game.c`, see Step 8).

State transitions (implement each as a small block in one function, comment each transition):

- **IDLE/RUN/JUMP/WALL** (normal):
  - Down-move held (`down_move_active`) and grounded and moving → `DOWN_MOVE` (REI roll / SAM slide). While in `DOWN_MOVE`: keep current speed (skip friction/brake for the move), set invulnerability only for REI (`action == DOWN_MOVE && character_index == 0` → invulnerable for the whole roll; SAM slide is *not* invulnerable, but is pass-through — see combat rules).
  - `attack` requested → `ATTACK`. Set `attack_has_hit = false`, store `aim_dx/aim_dy`. If attack type is `PROJECTILE`, spawn a projectile immediately (see Step 6) from the player center; if aerial and `aim_dy > 0`, apply the **air shot boost**: `player->physics.speed_y = -JO_INT_TO_FIXED(6)` (negative = up, per `physics.h` L55) once per shot. REI may attack **regardless of speed**: grounded → SHOOT, in air → RSHOOT (drop the old `speed == JO_FIXED_0` constraint in `player_update_animation`).
  - Attack ends when its one-shot animation completes (`animation->loops == false` and last frame reached) → back to IDLE/RUN/JUMP by physics.
- **HURT** (entered by combat damage, not by input): zero horizontal speed (`speed = 0`, `horizontal_remainder = 0`), play HURT (4 frames, one-shot), set `invulnerability = 60`. When the HURT animation finishes → IDLE/RUN (invulnerability may continue beyond the animation).
- **DEAD** (entered when `health <= 0`): play DEAD (10 frames, one-shot, 30 sim frames), `action_timer = 30`. When the animation finishes → **respawn**: call `player_reset(player, level)` (it already respawns at `level->respawn_x/respawn_y`, i.e. the active checkpoint) and restore `health = PLAYER_MAX_HEALTH`.
- `player_reset()` must also reset: `action = PLAYER_ACTION_IDLE`, `action_timer = 0`, `invulnerability = 0`, `health = max_health = PLAYER_MAX_HEALTH`, `attack_has_hit = false`.
- **Remove** the `enemy_blocks_player_at_map_x` call in `player_update` (L479) — bodies no longer block.
- Replace `player_update_animation()`'s top-level attack/down-move selection with the new `player_action_state` value.
- Animations map to states:
  - `PLAYER_ACTION_IDLE` → `PLAYER_ANIMATION_IDLE`
  - `PLAYER_ACTION_RUN` → `PLAYER_ANIMATION_RUN`
  - `PLAYER_ACTION_JUMP` → `PLAYER_ANIMATION_JUMP`
  - `PLAYER_ACTION_WALL` → `PLAYER_ANIMATION_WALL`
  - `PLAYER_ACTION_DOWN_MOVE` → the character's `down_move_animation`
  - `PLAYER_ACTION_ATTACK` → character-specific `grounded_attack` or `aerial_attack`
  - `PLAYER_ACTION_HURT` → `PLAYER_ANIMATION_HURT`
  - `PLAYER_ACTION_DEAD` → `PLAYER_ANIMATION_DEAD`
- Preserve the existing sprite-cache replacement logic.
- Keep attack and damage state updates in `player.c`, but keep character-specific animation names and tuning in `player_rei.c` and `player_sam.c`.
- Put shared functions in `utils.c` only when both player and enemies need them, such as:
  - `utils_rectangles_overlap()`
  - `utils_circle_rectangle_overlap()`
  - `utils_world_rectangle_overlap()`
  - `utils_take_damage()` only if it remains generic enough to support both player and enemies
- Search `utils.c` first for duplicate helpers. Do not create separate duplicate implementations in `player.c` and `enemy.c`.

### Step 5 — `src/input.c`: 8-direction aiming and action requests

Capture or derive REI's aim direction from held D-pad inputs.

- Use only held D-pad directions for aim calculation:
  - left/right determine `aim_dx`
  - up/down determine `aim_dy`
  - `JO_KEY_UP`, `JO_KEY_DOWN`, `JO_KEY_LEFT`, and `JO_KEY_RIGHT` are the pad constants.
- Normalize diagonal directions into one of eight directions:
  - `(1, 0)`, `(-1, 0)`, `(0, 1)`, `(0, -1)`
  - `(1, 1)`, `(1, -1)`, `(-1, 1)`, `(-1, -1)`
- If no direction is held, default REI's horizontal aim to facing direction and vertical aim to `0`.
- Keep press-edge behavior for B attacks.
- Do not run multiple attacks while an attack or hurt/dead state is active.
- For SAM:
  - `down + left/right` activates slide through `PLAYER_ACTION_DOWN_MOVE`.
  - B while in `DOWN_MOVE` must not start a second attack state.
  - B while grounded starts the grounded melee attack regardless of speed.
  - B while airborne starts the aerial circular attack.
- For REI:
  - B starts the ranged action.
  - Shooting while grounded uses `SHOOT`.
  - Shooting while airborne uses `RSHOOT`.
  - A downward diagonal in the air triggers the double-jump-style boost exactly once for that projectile.

### Step 6 — `src/player.c` / `game_state.h`: REI projectile pool

Implement shared projectile storage in `game_state`.

Suggested constants:

```c
#define REI_PROJECTILE_SPEED         (8)
#define REI_PROJECTILE_DAMAGE        (15)
#define REI_PROJECTILE_LIFETIME      (90)
#define REI_PROJECTILE_MAX_POOL      (3)
```

Projectile behavior:

- Store projectiles in world coordinates.
- One projectile is available per pool entry.
- A shot does not use a pool entry if all 3 entries are active.
- Projectiles travel in both X and Y at 8 pixels per simulation step.
- Default horizontal direction comes from facing.
- Up/down D-pad input determines vertical velocity.
- Use eight normalized velocity combinations. For diagonal shots, scale both components to avoid diagonal shots being faster than cardinal shots.
- For an 8-pixel cardinal speed, use either `(8, 0)` or `(0, 8)`. For a diagonal, use `(6, 6)` or `(6, -6)`.
- Projectile origin:
  - approximately the player body center
  - slightly in front of the player along the aim direction
- Lifetime is 90 fixed simulation frames.
- Projectile collision:
  - despawn on collision with `GAME_COLLISION_MAP_ID`
  - despawn after lifetime expiration
  - despawn after it damages an enemy
- Use `jo_map_hitbox_detection_custom_boundaries()` or the existing per-pixel collision API with screen/world conversion as appropriate.
- Collision-to-screen conversion must use `level->map_x` and `level->map_y`.
- Load `cd/CHAR/REI/BOOKS.BIN` as the placeholder projectile image.
- Projectile asset loading should be in `player_load_assets()` or a dedicated `player_load_projectile_assets()` called by it.
- Draw projectiles relative to the current level camera:
  - `screen_x = world_x - level.map_x`
  - `screen_y = world_y - level.map_y`
- Add no player-specific projectile implementation file unless it becomes character-specific. The pool belongs in `game_state.h`; spawning/damage belongs in `player.c` or `utils.c`.

### Step 7 — `src/player.c`: SAM melee and spin hitboxes

Implement hitbox activation from the character animation frame rather than from a timer alone.

For SAM grounded melee:

- Activate hitbox during the configured active frames.
- Suggested timing: animation frames 2 through 5.
- Construct a rectangle in front of the player:
  - facing right: player world X + 35 through player world X + 75
  - facing left: player world X - 27 through player world X + 13
  - vertical: player world Y + 10 through player world Y + 40
- Use player world coordinates:
  - `world_left = level.map_x + player.x`
  - `world_right = world_left + 48`
- A hitbox should damage each enemy only once per attack.
- Do not allow repeated damage while the SAM attack animation continues.
- Reset `attack_has_hit` only when a new attack begins.

For SAM aerial spin:

- Use an approximate circular hitbox centered on the player body.
- Suggested radius: 30 pixels.
- Suggested active frames: 1 through 4.
- Damage each overlapping enemy once per attack.
- Remove the current assumption that an aerial attack is only selected for no horizontal speed.
- Keep the spin active for the configured animation frames even if horizontal speed changes.

### Step 8 — `src/enemy.c`: remove player body blocking

Remove both directions of player/enemy physical blocking:

- Remove `enemy_blocks_player_at_map_x()` checks from `src/player.c`.
- Remove `overlaps_player_at_x()` checks from `src/enemy.c` horizontal movement.
- Remove or stop calling the public `enemy_blocks_player_at_map_x()` helper.
- It may remain as an unused compatibility function temporarily, but should be removed once no callers remain.
- Enemies must continue to use the collision mask for walls, slopes, and floor geometry.
- Enemy movement must not treat player overlap as wall collision.

Body overlap must now be handled only by the dedicated combat pass:

- When a living enemy overlaps the player's body:
  - player is damaged with 10 points
  - player enters `PLAYER_ACTION_HURT`
  - player becomes invulnerable for 60 frames
  - enemy is not moved by the collision
- Slide and REI roll pass through enemies; they bypass touch damage.
- SAM slide does not dodge dedicated enemy attack hitboxes.
- REI roll:
  - pass through enemy bodies
  - complete invulnerability for the roll's duration
  - can dodge both enemy touch damage and dedicated enemy attack hitboxes
- None of these states should alter map collision physics.

### Step 9 — `src/enemy.c`: enemy damage, hurt, death, and hitboxes

Extend enemy runtime behavior:

- TST maximum health: 30.
- TST touch damage: 10 to the player.
- TST attack damage: add a shared tuning constant in `src/enemies/enemy_tst.c`, initially 10.
- TST attack hitbox:
  - active only during the punch animation's hurt frames
  - suggested active frames: 5 through 8
  - facing-left/right-aware rectangular hitbox
  - in front of the enemy and roughly matching the TST collision height
- Do not add an enemy hitbox merely because the attack animation has begun. The hitbox must have a dedicated active window.
- Add `ENEMY_BEHAVIOR_HURT` and `ENEMY_BEHAVIOR_DEAD`.
- Player attacks call the shared `enemy_take_damage(enemy, damage)` function.
- On damage:
  - decrement `enemy.health`
  - enter `ENEMY_BEHAVIOR_HURT`
  - stop horizontal speed
  - play a hurt animation if one exists; TST has no hurt sheet, so use idle/pause only as a placeholder
  - set a short `hurt_timer`, recommended 15 frames
  - if health reaches 0, enter `ENEMY_BEHAVIOR_DEAD`
- TST death:
  - play `cd/CPU/TST/DEATH.BIN`
  - if no valid death sheet is available, use the existing punch/idle sheet for a short temporary fallback
  - `death_animation_finished` becomes true after the configured one-shot animation completes
  - set `alive = false` only after death animation completion
- The 10-frame `Player Death 64x64.png` can be used as a placeholder TST death sheet unless a dedicated TST asset is added first.
- Enemy AI must pause in hurt/death states.
- Enemy AI must not attack a dead enemy.

### Step 10 — `src/player.c`: player damage, hurt, death, and respawn

Implement shared player damage handling:

```c
void player_take_damage(player_state *player, unsigned short damage);
bool player_is_invulnerable(const player_state *player);
```

Expose declarations in `src/player.h`.

Rules:

- Ignore damage if `invulnerability > 0`.
- Ignore damage if `action == PLAYER_ACTION_DEAD`.
- SAM slide: reduce or avoid damage from body touches, but not dedicated enemy attack hitboxes.
- REI roll: complete invulnerability for the full roll duration.
- Enemy touch:
  - damage 10
  - enter hurt state
  - set invulnerability to 60
- Dedicated TST hitbox:
  - use the same damage rules
  - 10 damage
  - set hurt state
- If health reaches zero:
  - enter `PLAYER_ACTION_DEAD`
  - set `action_timer = 30`
  - play the death animation
  - restore the player at the active checkpoint through `player_reset()`
  - restore health to 100
  - reset action state, projectile state, invulnerability, and attack hit flags
- No HUD change is needed for now.

### Step 11 — centralized combat pass

Add a combat pass to `src/game.c` or `src/player.c`:

- Run after both player and enemy updates.
- Suggested order:
  1. decrement shared timers
  2. apply player/enemy body-touch damage
  3. apply active enemy attack hitboxes
  4. apply active SAM melee/spin hitboxes
  5. apply REI projectiles
  6. process death states
- Keep hitbox/overlap logic in reusable helper functions in `utils.c`.
- Keep state transitions in `player.c` and `enemy.c`.
- Character-specific hitbox details can remain in character definitions, not character-specific combat pass files.

### Step 12 — `src/utils.c`: reusable collision helpers

Before adding a helper, inspect `utils.c` and confirm no equivalent exists.

Add only shared, generally useful functions:

```c
bool utils_rectangles_overlap(int left_a, int top_a, int right_a, int bottom_a,
                              int left_b, int top_b, int right_b, int bottom_b);

bool utils_circle_rectangle_overlap(int cx, int cy, int radius,
                                    int left, int top, int right, int bottom);

bool utils_point_in_rectangle(int x, int y,
                              int left, int top, int right, int bottom);
```

Implementation requirements:

- Use inclusive or exclusive boundaries consistently and document it.
- Add `utils_world_rectangles_overlap()` only if world/screen conversion cannot be isolated cleanly.
- Do not include physics or Jo Engine sprite loading in these helpers.

### Step 13 — `src/game.c`: fixed-step integration

In `game_update_simulation()`:

1. process input
2. update movement
3. update player action state
4. update enemies
5. resolve combat
6. update player/enemy/projectile animations
7. clear edge-triggered inputs
8. decrement timers and invulnerability counters once per 60 Hz simulation step

Do not run combat twice during a catch-up simulation step.

Keep `MAX_SIMULATION_STEPS_PER_FRAME = 4` behavior consistent.

### Step 14 — asset-loading and memory verification

- Load all player HURT/DEATH animations through the existing player animation loader.
- Add TST DEATH.BIN to `enemy_load_assets()`.
- Load `BOOKS.BIN` through the player loader.
- Player frame cache size:
  - REI: 74 frames; minimum capacity 74
  - SAM: 10+8+6+6+8+7+6+4+10 = 65
  - set capacity to 74 (the exact REI maximum) to avoid unused static RAM
  - keep the makefile and IntelliSense `JO_GLOBAL_MEMORY_SIZE_FOR_MALLOC` value aligned at 360448
- Enemy frame cache size:
  - TST: 38 frames
  - set capacity to at least 40
- On any allocation failure:
  - log the specific asset name
  - return `false`
  - let game initialization fail cleanly
- Do not duplicate player/enemy sprite IDs across reset or level switch.
- Level reset and level switch must preserve no stale timers or hit flags.

### Step 15 — final validation and runtime tests

Finish existing `ENEMY_IMPLEMENTATION_PLAN.md` step 6 and implement step 7:

- Build and test at 60 Hz:
  - PAL/NTSC timing remains stable
  - no missed hitboxes during 60 Hz catch-up steps
- Player/enemy bodies:
  - no wall-stop
  - no stuck-on-overlap state
  - player and enemy can cross through each other
- Touch damage:
  - damage occurs once
  - invulnerability prevents repeat damage
  - hurt state restores control after the animation
- Player and enemy health:
  - health never becomes negative
  - enemy health is reset on level reset
  - player health is reset on respawn
- SAM:
  - grounded melee works while standing and while moving
  - grounded melee animation/hitbox are aligned
  - aerial spin overlaps enemies within its circle
  - slide passes through enemies
  - slide takes damage from dedicated TST hitboxes
- REI:
  - all eight aim directions are correct
  - roll passes through enemies
  - roll has complete invulnerability
  - projectile travels at the expected speed
  - projectile despawns on walls
  - projectile despawns after lifetime
  - no more than 3 projectiles exist
  - downward in-air shot applies the boost exactly once
  - downward shot can be fired after a normal shot
- TST:
  - attack animation does not damage outside its active hit window
  - facing affects hitbox direction
  - hurt/death states prevent duplicate AI
  - death animation finishes before removal
- Respawn:
  - active checkpoint is used
  - health restores to 100
  - enemies reset
  - projectiles reset
  - stale invulnerability/timers do not survive respawn
- Level switching/reset:
  - no stale enemy hurt/dead state
  - no stale player projectiles
  - no stale action state
  - animation cache remains valid
- Runtime memory:
  - no VDP1 allocation failures
  - no out-of-bounds frame indexes
  - no stale sprite IDs after character switching

## 5. Todo list for implementation

Create these todos first, in this order:

1. `[ ] 01_assets: Convert HURT, DEATH, and BOOKS placeholder assets`
2. `[ ] 02_structs_states: Add player/enemy states, health, projectiles, and hit state fields`
3. `[ ] 03_character_config: Extend character definitions and tune REI/SAM`
4. `[ ] 04_input_aim: Implement 8-direction aim and SAM/REI action requests`
5. `[ ] 05_player_state_machine: Implement idle/run/jump/roll/attack/hurt/dead behavior`
6. `[ ] 06_remove_body_blocking: Remove player/enemy wall-like overlap movement blocks`
7. `[ ] 07_rei_projectiles: Add projectile pool, spawning, movement, collision, and drawing`
8. `[ ] 08_sam_hitboxes: Add SAM grounded melee and aerial circular hitboxes`
9. `[ ] 09_enemy_combat: Add enemy damage, hurt, attack hitboxes, and death`
10. `[ ] 10_player_damage: Add player damage, invulnerability, hurt, death, and checkpoint respawn`
11. `[ ] 11_combat_pass: Centralize overlap and damage resolution`
12. `[ ] 12_utils: Add and test shared collision helpers`
13. `[ ] 13_game_loop: Integrate fixed-step state/combat/animation updates`
14. `[ ] 14_validation: Run build and in-game player/enemy interaction tests`
15. `[ ] 15_enemy_plan: Update `agents/ENEMY_IMPLEMENTATION_PLAN.md` steps 6 and 7`

## 6. Implementation constraints

- Do not edit `main.c` unless an initialization/cleanup issue requires it.
- Do not change existing level formats.
- Do not add a new enemy subclass for TST combat. Add TST-specific tuning/AI only in `enemy_tst.c`.
- Keep shared combat in `player.c`, `enemy.c`, `game.c`, `utils.c`, and `game_state.h`.
- Keep character-specific tuning in `player_rei.c` and `player_sam.c`.
- Every new `.c` file must be added to the explicit `SRCS` list in `makefile`.
- After every implementation step, run the smallest relevant build/test command and record failures before continuing.
- Prefer named constants and enum states over local magic values.
- Prefer one readable state-transition function and one shared overlap helper over scattered conditionals.
- Do not silently swallow asset, sprite allocation, or invalid-animation failures.

## 7. Primary references

- `JOENGINE_REFERENCE.md`
- `ENEMY_IMPLEMENTATION_PLAN.md`
- `player.c`
- `player.h`
- `player_character.h`
- `player_rei.c`
- `player_sam.c`
- `enemy.c`
- `enemy.h`
- `enemy_tst.c`
- `input.c`
- `game.c`
- `game_state.h`
- `utils.c`
- `utils.h`
- `png_to_jo_bin.py`