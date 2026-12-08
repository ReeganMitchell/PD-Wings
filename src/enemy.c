#include <jo/jo.h>

#include "enemy.h"
#include "enemies/enemy_tst.h"
#include "level.h"
#include "player.h"
#include "utils.h"

#define ENEMY_FRAME_WIDTH          (GAME_PLAYER_WIDTH)
#define ENEMY_FRAME_HEIGHT         (GAME_PLAYER_WIDTH)
#define ENEMY_FRAME_CAPACITY       (28)
#define ENEMY_STEP_UP_MAX          (8)
#define ENEMY_STEP_DOWN_MAX        (8)
#define ENEMY_WALL_PROBE_BOTTOM    (16)
#define ENEMY_DRAW_DEPTH           (250)

typedef struct
{
    const enemy_definition *definition;
    unsigned short frame_offsets[ENEMY_FRAME_CAPACITY];
} enemy_runtime;

static enemy_runtime g_enemy_runtimes[ENEMY_ARCHETYPE_COUNT];
static int g_enemy_frame_sprite_ids[ENEMY_FRAME_CAPACITY];
static jo_color g_enemy_frame_scratch[ENEMY_FRAME_WIDTH * ENEMY_FRAME_HEIGHT];
static unsigned short g_enemy_cached_frame_count;
static int g_first_enemy_sprite_id = -1;
static bool g_enemy_assets_loaded;

static const enemy_definition *get_enemy_definition(
    enemy_archetype_id archetype)
{
    switch (archetype)
    {
        case ENEMY_ARCHETYPE_TST:
            return enemy_tst_definition();
        default:
            return JO_NULL;
    }
}

static bool load_enemy_animations(
    enemy_runtime *runtime)
{
    unsigned int i;

    if (runtime->definition->animation_count == 0 ||
        runtime->definition->animation_count > ENEMY_FRAME_CAPACITY ||
        runtime->definition->animation_index_for_state == 0)
    {
        jo_core_error("%s has an invalid animation definition",
                      runtime->definition->code);
        return false;
    }

    for (i = 0; i < runtime->definition->animation_count; ++i)
    {
        const enemy_animation_definition *animation =
            &runtime->definition->animations[i];
        jo_img sheet = { 0 };
        unsigned int frame;
        unsigned int expected_width =
            animation->frame_count * ENEMY_FRAME_WIDTH;

        if (animation->frame_count == 0 ||
            animation->frame_rate == 0 ||
            g_enemy_cached_frame_count + animation->frame_count >
                ENEMY_FRAME_CAPACITY)
        {
            jo_core_error("%s animation %s has invalid frame configuration",
                          runtime->definition->code, animation->filename);
            return false;
        }
        if (!jo_bin_loader(
                &sheet, JO_CURRENT_DIR, animation->filename,
                JO_COLOR_Transparent))
        {
            jo_core_error("Failed to load %s animation %s: %s",
                          runtime->definition->code, animation->filename,
                          jo_get_last_error());
            return false;
        }
        if (sheet.width != expected_width ||
            sheet.height != ENEMY_FRAME_HEIGHT)
        {
            jo_core_error("%s animation %s has dimensions %dx%d; expected "
                          "%dx%d",
                          runtime->definition->code, animation->filename,
                          (int)sheet.width, (int)sheet.height,
                          (int)expected_width, ENEMY_FRAME_HEIGHT);
            jo_free_img(&sheet);
            return false;
        }
        runtime->frame_offsets[i] = g_enemy_cached_frame_count;
        for (frame = 0; frame < animation->frame_count; ++frame)
        {
            unsigned int row;
            jo_img frame_image;
            int sprite_id;

            for (row = 0; row < ENEMY_FRAME_HEIGHT; ++row)
            {
                const jo_color *source =
                    (const jo_color *)sheet.data +
                    row * sheet.width + frame * ENEMY_FRAME_WIDTH;

                jo_memcpy(
                    g_enemy_frame_scratch + row * ENEMY_FRAME_WIDTH,
                    source,
                    ENEMY_FRAME_WIDTH * sizeof(jo_color));
            }
            frame_image.width = ENEMY_FRAME_WIDTH;
            frame_image.height = ENEMY_FRAME_HEIGHT;
            frame_image.data = g_enemy_frame_scratch;
            sprite_id = jo_sprite_add(&frame_image);
            if (sprite_id < 0)
            {
                jo_core_error("Failed to allocate %s animation frame: %s",
                              runtime->definition->code,
                              jo_get_last_error());
                jo_free_img(&sheet);
                return false;
            }
            if (g_first_enemy_sprite_id < 0)
                g_first_enemy_sprite_id = sprite_id;
            g_enemy_frame_sprite_ids[
                g_enemy_cached_frame_count + frame] = sprite_id;
        }
        g_enemy_cached_frame_count += animation->frame_count;
        jo_free_img(&sheet);
    }
    return true;
}

bool enemy_load_assets(void)
{
    const enemy_definition *definition;
    enemy_runtime *runtime;
    unsigned int directory_depth = 0;
    bool success = false;

    if (g_enemy_assets_loaded)
        return true;
    definition = get_enemy_definition(ENEMY_ARCHETYPE_TST);
    if (definition == JO_NULL)
    {
        jo_core_error("TST enemy definition is unavailable");
        return false;
    }
    runtime = &g_enemy_runtimes[ENEMY_ARCHETYPE_TST];
    runtime->definition = definition;
    g_enemy_cached_frame_count = 0;
    g_first_enemy_sprite_id = -1;

    if (!jo_fs_cd("CPU"))
    {
        jo_core_error("Failed to enter CPU enemy directory: %s",
                      jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_cd(definition->code))
    {
        jo_core_error("Failed to enter %s enemy directory: %s",
                      definition->code, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!load_enemy_animations(runtime))
        goto cleanup;
    success = true;

cleanup:
    if (!cd_return_to_root(directory_depth))
        success = false;
    if (!success)
    {
        if (g_first_enemy_sprite_id >= 0)
            jo_sprite_free_from(g_first_enemy_sprite_id);
        g_first_enemy_sprite_id = -1;
        return false;
    }
    g_enemy_assets_loaded = true;
    return true;
}

bool enemy_initialize_for_level(game_state *game)
{
    const level_descriptor *descriptor =
        level_get_descriptor(game->level.id);
    unsigned int i;

    if (descriptor == JO_NULL)
    {
        jo_core_error("Cannot spawn enemies for an invalid level");
        return false;
    }
    if (!g_enemy_assets_loaded)
    {
        jo_core_error("Enemy assets must be loaded before spawning enemies");
        return false;
    }
    if (game->level.enemy_count > LEVEL_MAX_ENEMIES)
    {
        jo_core_error("Level enemy count exceeds runtime capacity");
        return false;
    }
    game->enemy_count = 0;
    for (i = 0; i < game->level.enemy_count; ++i)
    {
        const level_enemy_placement *placement = &game->level.enemies[i];
        enemy_archetype_id archetype;
        const enemy_definition *definition;
        enemy_state *enemy;
        unsigned int initial_animation_index;

        if (placement->type >= LEVEL_ENEMY_TYPE_COUNT)
        {
            jo_core_error("Level %s has an invalid enemy type slot",
                          level_get_prefix(game->level.id));
            game->enemy_count = 0;
            return false;
        }
        archetype = descriptor->enemy_roster[placement->type];
        definition = get_enemy_definition(archetype);
        if (definition == JO_NULL)
        {
            jo_core_error("Level %s has no implementation for enemy type %d",
                          level_get_prefix(game->level.id),
                          (int)archetype);
            game->enemy_count = 0;
            return false;
        }
        enemy = &game->enemies[game->enemy_count];
        enemy->archetype = archetype;
        enemy->behavior = ENEMY_BEHAVIOR_IDLE;
        enemy->x = placement->x;
        enemy->collision_left = definition->collision_left;
        enemy->collision_right = definition->collision_right;
        enemy->collision_top = definition->collision_top;
        enemy->collision_bottom = definition->collision_bottom;
        enemy->y = placement->y - enemy->collision_bottom;
        enemy->active_animation_index = -1;
        enemy->animation_frame = 0;
        enemy->animation_frame_skip = 0;
        enemy->attack_cooldown = 0;
        enemy->health = definition->max_health;
        enemy->max_health = definition->max_health;
        enemy->facing_left = false;
        enemy->attack_animation_finished = false;
        enemy->alive = true;
        enemy->horizontal_remainder = JO_FIXED_0;
        enemy->vertical_remainder = JO_FIXED_0;
        jo_physics_init_for_sonic(&enemy->physics);
        enemy->physics.speed = JO_FIXED_0;
        enemy->physics.speed_y = JO_FIXED_0;
        enemy->physics.max_speed = definition->movement_speed;
        enemy->physics.is_in_air = true;
        initial_animation_index =
            definition->animation_index_for_state(enemy);
        if (initial_animation_index >= definition->animation_count)
        {
            jo_core_error("%s selected an invalid initial animation",
                          definition->code);
            game->enemy_count = 0;
            return false;
        }
        enemy->sprite_id = g_enemy_frame_sprite_ids[
            g_enemy_runtimes[archetype]
                .frame_offsets[initial_animation_index]];
        ++game->enemy_count;
    }
    return true;
}

static int find_step_correction(
    const enemy_state *enemy,
    int movement_delta,
    bool step_up)
{
    int foot_y = enemy->y + enemy->collision_bottom;
    int probe_x = enemy->x + ENEMY_FRAME_WIDTH / 2 + movement_delta;
    int first_y = step_up ? foot_y - 1 : foot_y;
    int last_y = step_up ? foot_y - ENEMY_STEP_UP_MAX :
        foot_y + ENEMY_STEP_DOWN_MAX;
    int direction = step_up ? -1 : 1;
    int probe_y;

    for (probe_y = first_y;
         step_up ? probe_y >= last_y : probe_y <= last_y;
         probe_y += direction)
    {
        int distance = jo_map_per_pixel_vertical_collision(
            GAME_COLLISION_MAP_ID, probe_x, probe_y, JO_NULL);
        int correction;

        if (distance == JO_MAP_NO_COLLISION)
            continue;
        correction = probe_y + distance - foot_y;
        if ((step_up && correction < 0 &&
             correction >= -ENEMY_STEP_UP_MAX) ||
            (!step_up && correction > 0 &&
             correction <= ENEMY_STEP_DOWN_MAX))
            return correction;
    }
    return 0;
}

static bool has_wall_at_x(
    const enemy_state *enemy,
    int candidate_x,
    int direction)
{
    int wall_x = candidate_x +
        (direction > 0 ? enemy->collision_right - 1 :
         enemy->collision_left);
    int probe_y;

    for (probe_y = enemy->y + enemy->collision_top;
         probe_y < enemy->y + enemy->collision_bottom -
                       ENEMY_WALL_PROBE_BOTTOM;
         ++probe_y)
    {
        int distance = jo_map_per_pixel_vertical_collision(
            GAME_COLLISION_MAP_ID, wall_x, probe_y, JO_NULL);

        if (distance != JO_MAP_NO_COLLISION && distance <= 0)
            return true;
    }
    return false;
}

static bool overlaps_player_at_x(
    const game_state *game,
    const enemy_state *enemy,
    int candidate_x)
{
    int player_left;
    int player_top;
    int player_right;
    int player_bottom;
    int enemy_left = candidate_x + enemy->collision_left;
    int enemy_top = enemy->y + enemy->collision_top;
    int enemy_right = candidate_x + enemy->collision_right;
    int enemy_bottom = enemy->y + enemy->collision_bottom;

    player_get_world_bounds(
        &game->player, &game->level,
        &player_left, &player_top, &player_right, &player_bottom);
    return enemy_left < player_right && enemy_right > player_left &&
           enemy_top < player_bottom && enemy_bottom > player_top;
}

bool enemy_blocks_player_at_map_x(const game_state *game, int map_x)
{
    unsigned int i;
    int player_left;
    int player_top;
    int player_right;
    int player_bottom;
    int map_delta = map_x - game->level.map_x;

    player_get_world_bounds(
        &game->player, &game->level,
        &player_left, &player_top, &player_right, &player_bottom);
    player_left += map_delta;
    player_right += map_delta;

    for (i = 0; i < game->enemy_count; ++i)
    {
        const enemy_state *enemy = &game->enemies[i];

        if (enemy->alive &&
            player_left < enemy->x + enemy->collision_right &&
            player_right > enemy->x + enemy->collision_left &&
            player_top < enemy->y + enemy->collision_bottom &&
            player_bottom > enemy->y + enemy->collision_top)
            return true;
    }
    return false;
}

static void move_horizontally(game_state *game, enemy_state *enemy)
{
    int horizontal_delta;
    int direction;
    int step;
    int movement_delta;
    bool was_grounded = !enemy->physics.is_in_air;

    enemy->horizontal_remainder += enemy->physics.speed;
    movement_delta = JO_FIXED_TO_INT(enemy->horizontal_remainder);
    if (was_grounded && movement_delta != 0)
    {
        int correction = find_step_correction(
            enemy, movement_delta, true);

        if (correction < 0)
            enemy->y += correction;
        else
        {
            correction = find_step_correction(
                enemy, movement_delta, false);
            if (correction > 0)
                enemy->y += correction;
        }
    }

    horizontal_delta = movement_delta;
    enemy->horizontal_remainder -= JO_INT_TO_FIXED(horizontal_delta);
    direction = horizontal_delta > 0 ? 1 :
        horizontal_delta < 0 ? -1 : 0;
    for (step = 0; step < JO_ABS(horizontal_delta); ++step)
    {
        int next_x = enemy->x + direction;

        if (has_wall_at_x(enemy, next_x, direction) ||
            overlaps_player_at_x(game, enemy, next_x))
        {
            enemy->physics.speed = JO_FIXED_0;
            enemy->horizontal_remainder = JO_FIXED_0;
            break;
        }
        enemy->x = next_x;
    }
}

static bool check_vertical_collision(enemy_state *enemy)
{
    int distance = jo_map_per_pixel_vertical_collision(
        GAME_COLLISION_MAP_ID,
        enemy->x + ENEMY_FRAME_WIDTH / 2,
        enemy->y + enemy->collision_bottom,
        JO_NULL);

    if (distance == JO_MAP_NO_COLLISION || distance > 0)
    {
        enemy->physics.is_in_air = true;
        return false;
    }
    if (distance < 0 && enemy->physics.speed_y == JO_FIXED_0)
        enemy->y += distance;
    enemy->physics.speed_y = JO_FIXED_0;
    enemy->vertical_remainder = JO_FIXED_0;
    enemy->physics.is_in_air = false;
    return true;
}

static void apply_vertical_movement(enemy_state *enemy)
{
    int vertical_delta;

    if (check_vertical_collision(enemy))
        return;
    jo_physics_apply_gravity(&enemy->physics);
    enemy->vertical_remainder += enemy->physics.speed_y;
    vertical_delta = JO_FIXED_TO_INT(enemy->vertical_remainder);
    enemy->vertical_remainder -= JO_INT_TO_FIXED(vertical_delta);
    enemy->y += vertical_delta;
    check_vertical_collision(enemy);
}

static void update_animation(
    enemy_state *enemy,
    const enemy_definition *definition)
{
    unsigned int animation_index;
    const enemy_animation_definition *animation;
    unsigned short next_frame;

    animation_index = definition->animation_index_for_state(enemy);
    if (animation_index >= definition->animation_count)
    {
        jo_core_error("%s selected an invalid animation index",
                      definition->code);
        enemy->sprite_id = -1;
        return;
    }
    animation = &definition->animations[animation_index];
    if ((int)animation_index != enemy->active_animation_index)
    {
        enemy->active_animation_index = animation_index;
        enemy->animation_frame = 0;
        enemy->animation_frame_skip = 0;
    }
    if (enemy->animation_frame_skip >= animation->frame_rate)
    {
        enemy->animation_frame_skip = 0;
        next_frame = enemy->animation_frame + 1;
        if (next_frame >= animation->frame_count)
        {
            if (animation->loops)
                next_frame = 0;
            else
            {
                next_frame = animation->frame_count - 1;
                if (enemy->behavior == ENEMY_BEHAVIOR_ATTACK)
                    enemy->attack_animation_finished = true;
            }
        }
        enemy->animation_frame = next_frame;
    }
    else
        ++enemy->animation_frame_skip;

    if (enemy->animation_frame >= animation->frame_count)
        return;
    {
        unsigned int cache_index;

        cache_index = g_enemy_runtimes[enemy->archetype]
                          .frame_offsets[animation_index] +
                      enemy->animation_frame;
        if (cache_index >= g_enemy_cached_frame_count)
        {
            jo_core_error("%s animation frame has no resident sprite",
                          definition->code);
            enemy->sprite_id = -1;
            return;
        }
        enemy->sprite_id = g_enemy_frame_sprite_ids[cache_index];
    }
}

void enemy_update(game_state *game)
{
    unsigned int i;

    for (i = 0; i < game->enemy_count; ++i)
    {
        enemy_state *enemy = &game->enemies[i];
        const enemy_definition *definition =
            get_enemy_definition(enemy->archetype);

        if (definition == JO_NULL || !enemy->alive)
            continue;
        definition->update_ai(definition, game, enemy);
        move_horizontally(game, enemy);
        apply_vertical_movement(enemy);
        update_animation(enemy, definition);
    }
}

void enemy_draw(const game_state *game)
{
    unsigned int i;

    for (i = 0; i < game->enemy_count; ++i)
    {
        const enemy_state *enemy = &game->enemies[i];

        if (!enemy->alive || enemy->sprite_id < 0)
            continue;
        if (enemy->facing_left)
            jo_sprite_enable_horizontal_flip();
        jo_sprite_draw3D2(
            enemy->sprite_id,
            enemy->x - game->level.map_x,
            enemy->y - game->level.map_y,
            ENEMY_DRAW_DEPTH);
        if (enemy->facing_left)
            jo_sprite_disable_horizontal_flip();
    }
}
