#include <jo/jo.h>

#include "game_state.h"
#include "level.h"
#include "player.h"
#include "player_character.h"
#include "utils.h"

#define PLAYER_SCREEN_START_X       (100)
#define PLAYER_SCREEN_START_Y       (250)
#define PLAYER_WIDTH_2              (GAME_PLAYER_WIDTH / 2)
#define PLAYER_COLLISION_LEFT       (14)
#define PLAYER_COLLISION_RIGHT      (35)
#define PLAYER_COLLISION_TOP        (10)
#define PLAYER_COLLISION_BOTTOM     (40)
#define PLAYER_WALL_PROBE_BOTTOM    (PLAYER_COLLISION_BOTTOM - 16)
#define PLAYER_STEP_UP_MAX          (8)
#define PLAYER_STEP_DOWN_MAX        (8)
#define JUMP_PER_PIXEL_TOLERANCE    (20)
#define PLAYER_RAM_FRAME_CAPACITY   (74)
#define PLAYER_ANIMATION_FRAME_SIZE (GAME_PLAYER_WIDTH * GAME_PLAYER_WIDTH)
#define PLAYER_DRAW_DEPTH           (250)
#define PLAYER_MAX_Y                (150)
#define PLAYER_MIN_Y                (50)

typedef struct
{
    const player_character_definition *definition;
    unsigned short frame_offsets[PLAYER_ANIMATION_COUNT];
} player_character_runtime;

static player_character_runtime g_characters[2];
static jo_color g_player_frame_cache[PLAYER_RAM_FRAME_CAPACITY]
                                    [PLAYER_ANIMATION_FRAME_SIZE];
static unsigned short g_player_cached_frame_count;
static int g_player_sprite_id = -1;
static int g_uploaded_animation_slot = -1;
static unsigned short g_uploaded_animation_frame;

static const player_character_definition *current_character(
    const player_state *player)
{
    return g_characters[player->character_index].definition;
}

static player_action_state get_locomotion_action(
    const player_state *player)
{
    if (player->wall_collision && player->physics.is_in_air)
        return PLAYER_ACTION_WALL;
    if (player->physics.is_in_air)
        return PLAYER_ACTION_JUMP;
    if (jo_physics_is_standing(&player->physics))
        return PLAYER_ACTION_IDLE;
    return PLAYER_ACTION_RUN;
}

static player_character_runtime *current_character_runtime(
    const player_state *player)
{
    return &g_characters[player->character_index];
}

static bool load_character_animations(player_character_runtime *character)
{
    jo_img sheet = { 0 };
    unsigned int directory_depth = 0;
    unsigned int i;
    bool success = false;

    if (!jo_fs_cd("CHAR"))
    {
        jo_core_error("Failed to enter character directory: %s",
                      jo_get_last_error());
        return false;
    }
    ++directory_depth;
    if (!jo_fs_cd(character->definition->directory))
    {
        jo_core_error("Failed to enter %s character directory: %s",
                      character->definition->name, jo_get_last_error());
        cd_return_to_root(directory_depth);
        return false;
    }
    ++directory_depth;

    g_player_cached_frame_count = 0;

    for (i = 0; i < character->definition->animation_count; ++i)
    {
        const player_animation_definition *animation =
            &character->definition->animations[i];
        unsigned int frame;
        unsigned int expected_width =
            animation->frame_count * animation->source_frame_width;

        if (animation->frame_width != GAME_PLAYER_WIDTH ||
            animation->frame_height != GAME_PLAYER_WIDTH ||
            animation->source_frame_width < animation->frame_width ||
            animation->crop_x + animation->frame_width >
                animation->source_frame_width)
        {
            jo_core_error("%s animation %s has invalid frame dimensions",
                          character->definition->name,
                          animation->filename);
            break;
        }
        if (g_player_cached_frame_count + animation->frame_count >
            PLAYER_RAM_FRAME_CAPACITY)
        {
            jo_core_error("%s animation cache exceeds its RAM capacity",
                          character->definition->name);
            break;
        }
        if (!jo_bin_loader(&sheet, JO_CURRENT_DIR, animation->filename,
                           JO_COLOR_Green))
        {
            jo_core_error("Failed to load %s animation %s: %s",
                          character->definition->name,
                          animation->filename, jo_get_last_error());
            break;
        }
        if (sheet.width != expected_width ||
            sheet.height != animation->frame_height)
        {
            jo_core_error("%s animation %s has dimensions %dx%d; expected "
                          "%dx%d",
                          character->definition->name,
                          animation->filename,
                          (int)sheet.width, (int)sheet.height,
                          (int)expected_width,
                          (int)animation->frame_height);
            jo_free_img(&sheet);
            break;
        }
        character->frame_offsets[animation->slot] =
            g_player_cached_frame_count;
        for (frame = 0; frame < animation->frame_count; ++frame)
        {
            unsigned int row;
            unsigned int source_x =
                frame * animation->source_frame_width + animation->crop_x;
            jo_color *destination =
                g_player_frame_cache[g_player_cached_frame_count + frame];

            for (row = 0; row < animation->frame_height; ++row)
            {
                const jo_color *source =
                    (const jo_color *)sheet.data +
                    row * sheet.width + source_x;

                jo_memcpy(destination + row * animation->frame_width,
                          source,
                          animation->frame_width * sizeof(jo_color));
            }
        }
        g_player_cached_frame_count += animation->frame_count;
        jo_free_img(&sheet);
    }
    if (i == character->definition->animation_count)
        success = true;

    if (!cd_return_to_root(directory_depth))
        return false;
    if (success)
        g_uploaded_animation_slot = -1;
    return success;
}

static const player_animation_definition *find_animation_definition(
    const player_character_definition *character,
    player_animation_slot slot)
{
    unsigned int i;

    for (i = 0; i < character->animation_count; ++i)
    {
        if (character->animations[i].slot == slot)
            return &character->animations[i];
    }
    return JO_NULL;
}

static int find_step_up_correction(const game_state *game)
{
    const player_state *player = &game->player;
    int foot_y = game->level.map_y + player->y +
                 PLAYER_COLLISION_BOTTOM;
    int movement_delta = JO_FIXED_TO_INT(
        player->horizontal_remainder + player->physics.speed);
    int probe_x;
    int probe_y;

    if (movement_delta == 0)
        return 0;
    probe_x = game->level.map_x + player->x + PLAYER_WIDTH_2 +
              movement_delta;

    for (probe_y = foot_y - 1;
         probe_y >= foot_y - PLAYER_STEP_UP_MAX;
         --probe_y)
    {
        int distance = jo_map_per_pixel_vertical_collision(
            GAME_COLLISION_MAP_ID, probe_x, probe_y, JO_NULL);
        int correction;

        if (distance == JO_MAP_NO_COLLISION)
            continue;
        correction = probe_y + distance - foot_y;
        if (correction < 0 &&
            correction >= -PLAYER_STEP_UP_MAX)
            return correction;
    }

    return 0;
}

static int find_step_down_correction(const game_state *game)
{
    const player_state *player = &game->player;
    int foot_y = game->level.map_y + player->y +
                 PLAYER_COLLISION_BOTTOM;
    int movement_delta = JO_FIXED_TO_INT(
        player->horizontal_remainder + player->physics.speed);
    int probe_x;
    int probe_y;

    if (movement_delta == 0)
        return 0;
    probe_x = game->level.map_x + player->x + PLAYER_WIDTH_2 +
              movement_delta;

    for (probe_y = foot_y;
         probe_y <= foot_y + PLAYER_STEP_DOWN_MAX;
         ++probe_y)
    {
        int distance = jo_map_per_pixel_vertical_collision(
            GAME_COLLISION_MAP_ID, probe_x, probe_y, JO_NULL);
        int correction;

        if (distance == JO_MAP_NO_COLLISION)
            continue;
        correction = probe_y + distance - foot_y;
        if (correction > 0 &&
            correction <= PLAYER_STEP_DOWN_MAX)
            return correction;
    }

    return 0;
}

static bool check_vertical_collision(game_state *game)
{
    player_state *player = &game->player;
    int distance;
    int step_up;
    int step_down;
    bool was_grounded = !player->physics.is_in_air;

    player->can_jump = false;
    if (player->physics.speed_y < JO_FIXED_0)
    {
        player->physics.is_in_air = true;
        return false;
    }
    if (was_grounded && player->physics.speed != JO_FIXED_0)
    {
        step_up = find_step_up_correction(game);
        if (step_up < 0)
        {
            player->y += step_up;
            player->can_jump = true;
            player->physics.is_in_air = false;
            player->vertical_remainder = JO_FIXED_0;
            return true;
        }
        step_down = find_step_down_correction(game);
        if (step_down > 0)
        {
            player->y += step_down;
            player->can_jump = true;
            player->physics.is_in_air = false;
            return true;
        }
    }
    distance = jo_map_per_pixel_vertical_collision(
        GAME_COLLISION_MAP_ID,
        game->level.map_x + player->x + PLAYER_WIDTH_2,
        game->level.map_y + player->y + PLAYER_COLLISION_BOTTOM,
        JO_NULL);
    if (distance == JO_MAP_NO_COLLISION || distance > 0)
    {
        if (distance != JO_MAP_NO_COLLISION &&
            distance < JUMP_PER_PIXEL_TOLERANCE)
            player->can_jump = true;
        player->physics.is_in_air = true;
        return false;
    }
    if (distance < 0 && player->physics.speed_y == JO_FIXED_0)
        player->y += distance;
    player->can_jump = true;
    player->physics.is_in_air = false;
    return true;
}

static bool has_wall_at_map_x(const game_state *game,
                              int map_x,
                              int direction)
{
    const player_state *player = &game->player;
    int wall_x = map_x + player->x +
        (direction > 0 ? PLAYER_COLLISION_RIGHT - 1 :
         PLAYER_COLLISION_LEFT);
    int y;

    for (y = game->level.map_y + player->y + PLAYER_COLLISION_TOP;
         y < game->level.map_y + player->y +
                 PLAYER_WALL_PROBE_BOTTOM;
         ++y)
    {
        int distance = jo_map_per_pixel_vertical_collision(
            GAME_COLLISION_MAP_ID, wall_x, y, JO_NULL);

        if (distance != JO_MAP_NO_COLLISION && distance <= 0)
            return true;
    }
    return false;
}

bool player_load_assets(player_state *player)
{
    unsigned int i;
    jo_img initial_frame;

    g_characters[0].definition = player_rei_definition();
    g_characters[1].definition = player_sam_definition();
    for (i = 0; i < sizeof(g_characters) / sizeof(g_characters[0]); ++i)
    {
        unsigned int animation;

        for (animation = 0; animation < PLAYER_ANIMATION_COUNT; ++animation)
            g_characters[i].frame_offsets[animation] = 0;
    }
    player->character_index = 0;
    if (!load_character_animations(&g_characters[player->character_index]))
        return false;
    initial_frame.width = GAME_PLAYER_WIDTH;
    initial_frame.height = GAME_PLAYER_WIDTH;
    initial_frame.data = g_player_frame_cache[0];
    g_player_sprite_id = jo_sprite_add(&initial_frame);
    if (g_player_sprite_id < 0)
    {
        jo_core_error("Failed to allocate player sprite: %s",
                      jo_get_last_error());
        return false;
    }
    player->active_animation_slot = -1;
    player->animation_frame = 0;
    player->animation_frame_skip = 0;
    g_uploaded_animation_slot = -1;
    player->down_move_active = false;
    player->action = PLAYER_ACTION_IDLE;
    player->attack_has_hit = false;
    return true;
}

void player_reset(player_state *player, level_state *level)
{
    player->x = PLAYER_SCREEN_START_X;
    player->y = PLAYER_SCREEN_START_Y;
    level->map_x = level->respawn_x - player->x;
    level->map_y = level->respawn_y - player->y -
                   PLAYER_COLLISION_BOTTOM;
    player->facing_left = false;
    player->can_jump = true;
    player->wall_collision = false;
    player->horizontal_remainder = JO_FIXED_0;
    player->vertical_remainder = JO_FIXED_0;
    player->animation_frame_skip = 0;
    player->animation_frame = 0;
    player->down_move_active = false;
    player->action = PLAYER_ACTION_IDLE;
    player->action_timer = 0;
    player->invulnerability = 0;
    player->health = PLAYER_MAX_HEALTH;
    player->max_health = PLAYER_MAX_HEALTH;
    player->aim_dx = 1;
    player->aim_dy = 0;
    player->attack_has_hit = false;
    player->active_animation_slot = -1;
    jo_physics_init_for_sonic(&player->physics);
    player->physics.max_speed =
        JO_INT_TO_FIXED(current_character(player)->max_speed);
    player->physics.acceleration_strength =
        current_character(player)->ground_acceleration;
    player->physics.air_acceleration_strength =
        current_character(player)->air_acceleration;
    player->physics.friction = current_character(player)->friction;
}

bool player_select_next_character(player_state *player)
{
    const player_character_definition *previous_character =
        current_character(player);
    int previous_character_index = player->character_index;
    unsigned int character_count =
        sizeof(g_characters) / sizeof(g_characters[0]);

    player->character_index = (player->character_index + 1) %
        character_count;
    if (!load_character_animations(current_character_runtime(player)))
    {
        player->character_index = previous_character_index;
        if (!load_character_animations(current_character_runtime(player)))
            jo_core_error("Failed to restore %s animation data",
                          previous_character->name);
        return false;
    }
    player->active_animation_slot = -1;
    player->animation_frame = 0;
    player->animation_frame_skip = 0;
    player->y += previous_character->sprite_height -
        current_character(player)->sprite_height;
    player->physics.max_speed =
        JO_INT_TO_FIXED(current_character(player)->max_speed);
    player->physics.acceleration_strength =
        current_character(player)->ground_acceleration;
    player->physics.air_acceleration_strength =
        current_character(player)->air_acceleration;
    player->physics.friction = current_character(player)->friction;
    if (player->physics.speed > player->physics.max_speed)
        player->physics.speed = player->physics.max_speed;
    else if (player->physics.speed < -player->physics.max_speed)
        player->physics.speed = -player->physics.max_speed;
    if (player->action == PLAYER_ACTION_ATTACK)
        player->action = get_locomotion_action(player);
    player->attack_has_hit = false;
    return true;
}

void player_update_input(player_state *player, player_input_state input)
{
    int aim_dx = (int)input.right_held - (int)input.left_held;
    int aim_dy = (int)input.down_held - (int)input.up_held;
    bool maintain_down_move_speed;

    player->down_move_active =
        input.down_held && (input.left_held || input.right_held);
    if (!input.left_held && !input.right_held &&
        !input.up_held && !input.down_held)
        aim_dx = player->facing_left ? -1 : 1;
    player->aim_dx = (signed char)aim_dx;
    player->aim_dy = (signed char)aim_dy;

    if (player->action == PLAYER_ACTION_HURT ||
        player->action == PLAYER_ACTION_DEAD)
        return;

    if (input.left_held)
        player->facing_left = true;
    else if (input.right_held)
        player->facing_left = false;
    maintain_down_move_speed =
        player->down_move_active &&
        !player->physics.is_in_air &&
        player->physics.speed != JO_FIXED_0;

    if (!maintain_down_move_speed && input.left_held)
    {
        if (!player->physics.is_in_air &&
            (jo_physics_is_going_on_the_right(&player->physics) ||
             jo_physics_should_brake(&player->physics)))
            jo_physics_decelerate_left(&player->physics);
        else
            jo_physics_accelerate_left(&player->physics);
    }
    else if (!maintain_down_move_speed && input.right_held)
    {
        if (!player->physics.is_in_air &&
            (jo_physics_is_going_on_the_left(&player->physics) ||
             jo_physics_should_brake(&player->physics)))
            jo_physics_decelerate_right(&player->physics);
        else
            jo_physics_accelerate_right(&player->physics);
    }
    else if (!maintain_down_move_speed && !player->physics.is_in_air)
        jo_physics_apply_friction(&player->physics);

    if (player->can_jump && input.jump_pressed)
    {
        player->can_jump = false;
        player->vertical_remainder = JO_FIXED_0;
        jo_physics_jump(&player->physics);
    }

}

void player_update_action_state(
    player_state *player,
    bool attack_requested)
{
    if (player->action == PLAYER_ACTION_ATTACK ||
        player->action == PLAYER_ACTION_HURT ||
        player->action == PLAYER_ACTION_DEAD)
        return;

    if (player->down_move_active &&
        !player->physics.is_in_air &&
        player->physics.speed != JO_FIXED_0)
    {
        /* DOWN_MOVE: keep the current grounded move while it has momentum. */
        player->action = PLAYER_ACTION_DOWN_MOVE;
        return;
    }

    if (attack_requested)
    {
        /* ATTACK: begin a fresh one-shot attack. */
        player->action = PLAYER_ACTION_ATTACK;
        player->attack_has_hit = false;
        return;
    }

    /* LOCOMOTION: derive the action from the current movement state. */
    player->action = get_locomotion_action(player);
}

const char *player_get_character_name(const player_state *player)
{
    return current_character(player)->name;
}

int player_get_max_speed(const player_state *player)
{
    return current_character(player)->max_speed;
}

void player_update(game_state *game)
{
    player_state *player = &game->player;
    int horizontal_delta;
    int vertical_delta;
    int direction;
    int step;

    if (check_vertical_collision(game))
    {
        player->physics.speed_y = JO_FIXED_0;
        player->vertical_remainder = JO_FIXED_0;
    }
    else
    {
        jo_physics_apply_gravity(&player->physics);
        player->vertical_remainder += player->physics.speed_y;
        vertical_delta = JO_FIXED_TO_INT(player->vertical_remainder);
        player->vertical_remainder -= JO_INT_TO_FIXED(vertical_delta);
        player->y += vertical_delta;
    }

    player->horizontal_remainder += player->physics.speed;
    horizontal_delta = JO_FIXED_TO_INT(player->horizontal_remainder);
    player->horizontal_remainder -= JO_INT_TO_FIXED(horizontal_delta);
    direction = horizontal_delta > 0 ? 1 :
        horizontal_delta < 0 ? -1 : 0;
    player->wall_collision = false;
    for (step = 0; step < JO_ABS(horizontal_delta); ++step)
    {
        int next_map_x = game->level.map_x + direction;

        if (has_wall_at_map_x(game, next_map_x, direction))
        {
            player->wall_collision = true;
            player->physics.speed = JO_FIXED_0;
            player->horizontal_remainder = JO_FIXED_0;
            break;
        }
        game->level.map_x = next_map_x;
    }

    if (!player->wall_collision)
    {
        direction = player->physics.speed > JO_FIXED_0 ? 1 :
            player->physics.speed < JO_FIXED_0 ? -1 :
            player->facing_left ? -1 : 1;
        if (has_wall_at_map_x(
                game, game->level.map_x + direction, direction))
            player->wall_collision = true;
    }

    if (player->y > PLAYER_MAX_Y)
    {
        game->level.map_y += player->y - PLAYER_MAX_Y;
        player->y = PLAYER_MAX_Y;
    }
    else if (player->y < PLAYER_MIN_Y)
    {
        game->level.map_y -= PLAYER_MIN_Y - player->y;
        player->y = PLAYER_MIN_Y;
    }
    level_update_checkpoint(
        &game->level,
        game->level.map_x + player->x + PLAYER_COLLISION_LEFT,
        game->level.map_y + player->y + PLAYER_COLLISION_TOP,
        game->level.map_x + player->x + PLAYER_COLLISION_RIGHT,
        game->level.map_y + player->y + PLAYER_COLLISION_BOTTOM);
}

void player_update_animation(player_state *player)
{
    const player_character_definition *character = current_character(player);
    player_character_runtime *runtime = current_character_runtime(player);
    const player_animation_definition *animation;
    player_animation_slot slot;
    bool is_one_shot_action = false;
    unsigned char frame_rate;
    unsigned short next_frame;

    switch (player->action)
    {
        case PLAYER_ACTION_IDLE:
            slot = PLAYER_ANIMATION_IDLE;
            break;
        case PLAYER_ACTION_RUN:
            slot = PLAYER_ANIMATION_RUN;
            break;
        case PLAYER_ACTION_JUMP:
            slot = PLAYER_ANIMATION_JUMP;
            break;
        case PLAYER_ACTION_WALL:
            slot = PLAYER_ANIMATION_WALL;
            break;
        case PLAYER_ACTION_DOWN_MOVE:
            slot = character->down_move_animation;
            break;
        case PLAYER_ACTION_ATTACK:
            if (!player->physics.is_in_air)
                slot = character->grounded_attack;
            else
                slot = character->aerial_attack;
            is_one_shot_action = true;
            break;
        case PLAYER_ACTION_HURT:
            slot = PLAYER_ANIMATION_HURT;
            is_one_shot_action = true;
            break;
        case PLAYER_ACTION_DEAD:
            slot = PLAYER_ANIMATION_DEAD;
            is_one_shot_action = true;
            break;
        default:
            slot = get_locomotion_action(player) == PLAYER_ACTION_IDLE ?
                PLAYER_ANIMATION_IDLE : PLAYER_ANIMATION_RUN;
            break;
    }

    animation = find_animation_definition(character, slot);
    if (animation == JO_NULL)
    {
        player->action = get_locomotion_action(player);
        slot = player->action == PLAYER_ACTION_IDLE ?
            PLAYER_ANIMATION_IDLE : PLAYER_ANIMATION_RUN;
        animation = find_animation_definition(character, slot);
        is_one_shot_action = false;
    }
    if (animation == JO_NULL)
        return;

    if ((int)slot != player->active_animation_slot)
    {
        player->active_animation_slot = slot;
        player->animation_frame = 0;
        player->animation_frame_skip = 0;
    }
    frame_rate = animation->frame_rate;
    if (slot == PLAYER_ANIMATION_RUN)
    {
        int speed_step = JO_FIXED_TO_INT(JO_ABS(player->physics.speed));

        frame_rate = (unsigned char)(9 - JO_MIN(speed_step, 6));
    }
    if (player->animation_frame_skip >= frame_rate)
    {
        player->animation_frame_skip = 0;
        next_frame = player->animation_frame + 1;
        if (next_frame >= animation->frame_count)
        {
            if (animation->loops)
                next_frame = 0;
            else
            {
                next_frame = animation->frame_count - 1;
                if (is_one_shot_action &&
                    player->action != PLAYER_ACTION_DEAD)
                    player->action = get_locomotion_action(player);
            }
        }
        player->animation_frame = next_frame;
    }
    else
        ++player->animation_frame_skip;

    if (g_uploaded_animation_slot != (int)slot ||
        g_uploaded_animation_frame != player->animation_frame)
    {
        unsigned int cache_index =
            runtime->frame_offsets[slot] + player->animation_frame;
        jo_img frame_image;

        if (cache_index >= g_player_cached_frame_count)
        {
            jo_core_error("%s animation frame is outside cached RAM data",
                          character->name);
            return;
        }
        frame_image.width = GAME_PLAYER_WIDTH;
        frame_image.height = GAME_PLAYER_WIDTH;
        frame_image.data = g_player_frame_cache[cache_index];
        if (jo_sprite_replace(&frame_image, g_player_sprite_id) < 0)
        {
            jo_core_error("Failed to upload %s animation frame",
                          character->name);
            return;
        }
        g_uploaded_animation_slot = slot;
        g_uploaded_animation_frame = player->animation_frame;
    }
}

void player_draw(const player_state *player)
{
    if (g_player_sprite_id < 0)
        return;

    if (player->facing_left)
        jo_sprite_enable_horizontal_flip();
    jo_sprite_draw3D2(g_player_sprite_id, player->x, player->y,
                      PLAYER_DRAW_DEPTH);
    if (player->facing_left)
        jo_sprite_disable_horizontal_flip();
}

void player_get_world_bounds(
    const player_state *player,
    const level_state *level,
    int *left,
    int *top,
    int *right,
    int *bottom)
{
    *left = level->map_x + player->x + PLAYER_COLLISION_LEFT;
    *top = level->map_y + player->y + PLAYER_COLLISION_TOP;
    *right = level->map_x + player->x + PLAYER_COLLISION_RIGHT;
    *bottom = level->map_y + player->y + PLAYER_COLLISION_BOTTOM;
}
