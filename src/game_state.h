#ifndef GAME_STATE_H
#define GAME_STATE_H

#include <jo/jo.h>

#define GAME_GRAPHICS_MAP_ID    (0)
#define GAME_COLLISION_MAP_ID   (1)
#define GAME_PLAYER_WIDTH       (48)
#define LEVEL_MAX_CHECKPOINTS   (16)
#define LEVEL_MAX_ENEMIES       (16)
#define PLAYER_MAX_HEALTH       (100)
#define GAME_MAX_PROJECTILES    (3)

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
    LEVEL_ENEMY_TYPE_2,
    LEVEL_ENEMY_TYPE_COUNT
} level_enemy_type;

typedef enum
{
    ENEMY_ARCHETYPE_NONE,
    ENEMY_ARCHETYPE_TST,
    ENEMY_ARCHETYPE_COUNT
} enemy_archetype_id;

typedef enum
{
    ENEMY_BEHAVIOR_IDLE,
    ENEMY_BEHAVIOR_CHASE,
    ENEMY_BEHAVIOR_ATTACK,
    ENEMY_BEHAVIOR_HURT,
    ENEMY_BEHAVIOR_DEAD
} enemy_behavior_state;

typedef enum
{
    PLAYER_ACTION_IDLE,
    PLAYER_ACTION_RUN,
    PLAYER_ACTION_JUMP,
    PLAYER_ACTION_WALL,
    PLAYER_ACTION_DOWN_MOVE,
    PLAYER_ACTION_ATTACK,
    PLAYER_ACTION_HURT,
    PLAYER_ACTION_DEAD
} player_action_state;

typedef struct
{
    unsigned short id;
    int x;
    int y;
} level_checkpoint;

typedef struct
{
    level_enemy_type type;
    unsigned short id;
    int x;
    int y;
} level_enemy_placement;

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

typedef struct
{
    jo_sidescroller_physics_params physics;
    jo_fixed horizontal_remainder;
    jo_fixed vertical_remainder;
    unsigned char animation_frame_skip;
    unsigned short animation_frame;
    int x;
    int y;
    int active_animation_slot;
    int character_index;
    player_action_state action;
    unsigned short action_timer;
    unsigned short invulnerability;
    unsigned short health;
    unsigned short max_health;
    signed char aim_dx;
    signed char aim_dy;
    bool down_move_active;
    bool attack_has_hit;
    bool facing_left;
    bool can_jump;
    bool wall_collision;
} player_state;

typedef struct
{
    enemy_archetype_id archetype;
    enemy_behavior_state behavior;
    jo_sidescroller_physics_params physics;
    jo_fixed horizontal_remainder;
    jo_fixed vertical_remainder;
    unsigned short animation_frame;
    unsigned short attack_cooldown;
    unsigned char animation_frame_skip;
    int x;
    int y;
    int collision_left;
    int collision_right;
    int collision_top;
    int collision_bottom;
    int active_animation_index;
    int sprite_id;
    unsigned short health;
    unsigned short max_health;
    unsigned short hurt_timer;
    bool facing_left;
    bool attack_animation_finished;
    bool attack_has_hit;
    bool death_animation_finished;
    bool alive;
} enemy_state;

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

typedef struct
{
    level_state level;
    player_state player;
    unsigned short enemy_count;
    enemy_state enemies[LEVEL_MAX_ENEMIES];
    projectile_state projectiles[GAME_MAX_PROJECTILES];
} game_state;

#endif
