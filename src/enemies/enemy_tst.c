#include <jo/jo.h>

#include "enemy.h"
#include "player.h"

#define TST_MAX_SPEED              (JO_INT_TO_FIXED(2))
#define TST_COLLISION_LEFT         (14)
#define TST_COLLISION_RIGHT        (35)
#define TST_COLLISION_TOP          (10)
#define TST_COLLISION_BOTTOM       (40)
#define TST_DETECTION_RANGE        (160)
#define TST_DETECTION_Y_RANGE      (48)
#define TST_ATTACK_RANGE           (36)
#define TST_ATTACK_VERTICAL_RANGE  (40)
#define TST_ATTACK_COOLDOWN        (45)

typedef enum
{
    TST_ANIMATION_IDLE,
    TST_ANIMATION_RUN,
    TST_ANIMATION_ATTACK,
    TST_ANIMATION_COUNT
} tst_animation_index;

static unsigned int select_tst_animation_index(const enemy_state *enemy)
{
    if (enemy->behavior == ENEMY_BEHAVIOR_ATTACK)
        return TST_ANIMATION_ATTACK;
    if (enemy->physics.speed != JO_FIXED_0)
        return TST_ANIMATION_RUN;
    return TST_ANIMATION_IDLE;
}

static void update_tst_ai(
    const enemy_definition *definition,
    game_state *game,
    enemy_state *enemy)
{
    int player_left;
    int player_top;
    int player_right;
    int player_bottom;
    int player_center_x;
    int player_center_y;
    int enemy_center_x = enemy->x + GAME_PLAYER_WIDTH / 2;
    int enemy_center_y = enemy->y + GAME_PLAYER_WIDTH / 2;
    int delta_x;
    int delta_y;

    player_get_world_bounds(
        &game->player, &game->level,
        &player_left, &player_top, &player_right, &player_bottom);
    player_center_x = (player_left + player_right) / 2;
    player_center_y = (player_top + player_bottom) / 2;
    delta_x = player_center_x - enemy_center_x;
    delta_y = player_center_y - enemy_center_y;
    enemy->facing_left = delta_x < 0;

    if (enemy->behavior == ENEMY_BEHAVIOR_ATTACK)
    {
        enemy->physics.speed = JO_FIXED_0;
        if (enemy->attack_animation_finished)
        {
            enemy->behavior = ENEMY_BEHAVIOR_CHASE;
            enemy->attack_cooldown = TST_ATTACK_COOLDOWN;
            enemy->attack_animation_finished = false;
        }
        return;
    }

    if (enemy->attack_cooldown > 0)
        --enemy->attack_cooldown;

    if (JO_ABS(delta_x) > definition->detection_range ||
        JO_ABS(delta_y) > TST_DETECTION_Y_RANGE)
    {
        enemy->behavior = ENEMY_BEHAVIOR_IDLE;
        enemy->physics.speed = JO_FIXED_0;
        return;
    }

    if (JO_ABS(delta_x) <= definition->attack_range &&
        JO_ABS(delta_y) <= definition->attack_vertical_range)
    {
        enemy->physics.speed = JO_FIXED_0;
        if (enemy->attack_cooldown == 0)
        {
            enemy->behavior = ENEMY_BEHAVIOR_ATTACK;
            enemy->attack_animation_finished = false;
        }
        else
            enemy->behavior = ENEMY_BEHAVIOR_IDLE;
        return;
    }

    enemy->behavior = ENEMY_BEHAVIOR_CHASE;
    if (delta_x == 0)
        enemy->physics.speed = JO_FIXED_0;
    else if (delta_x < 0)
        enemy->physics.speed = -definition->movement_speed;
    else
        enemy->physics.speed = definition->movement_speed;
}

static const enemy_animation_definition
    g_tst_animations[TST_ANIMATION_COUNT] = {
    { "IDLE.BIN", 10, 6, true },
    { "RUN.BIN", 8, 4, true },
    { "PUNCH.BIN", 10, 3, false },
};

static const enemy_definition g_tst_definition = {
    ENEMY_ARCHETYPE_TST,
    "TST",
    g_tst_animations,
    TST_ANIMATION_COUNT,
    select_tst_animation_index,
    update_tst_ai,
    TST_MAX_SPEED,
    TST_COLLISION_LEFT,
    TST_COLLISION_RIGHT,
    TST_COLLISION_TOP,
    TST_COLLISION_BOTTOM,
    TST_DETECTION_RANGE,
    TST_ATTACK_RANGE,
    TST_ATTACK_VERTICAL_RANGE,
    3,
};

const enemy_definition *enemy_tst_definition(void)
{
    return &g_tst_definition;
}
