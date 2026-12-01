#ifndef GAME_STATE_H
#define GAME_STATE_H

#include <jo/jo.h>

#define GAME_GRAPHICS_MAP_ID    (0)
#define GAME_COLLISION_MAP_ID   (1)
#define GAME_PLAYER_WIDTH       (48)
#define LEVEL_MAX_CHECKPOINTS   (16)
#define LEVEL_MAX_ENEMIES       (16)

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
    LEVEL_ENEMY_TYPE_2
} level_enemy_type;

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
    bool down_move_active;
    bool attack_animation_active;
    bool facing_left;
    bool can_jump;
    bool wall_collision;
} player_state;

typedef struct
{
    level_state level;
    player_state player;
} game_state;

#endif
