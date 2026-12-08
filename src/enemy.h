#ifndef ENEMY_H
#define ENEMY_H

#include "game_state.h"

typedef struct
{
    const char *filename;
    unsigned short frame_count;
    unsigned char frame_rate;
    bool loops;
} enemy_animation_definition;

struct enemy_definition;
typedef unsigned int (*enemy_animation_index_fn)(
    const enemy_state *enemy);
typedef void (*enemy_ai_update_fn)(
    const struct enemy_definition *definition,
    game_state *game,
    enemy_state *enemy);

typedef struct enemy_definition
{
    enemy_archetype_id archetype;
    const char *code;
    const enemy_animation_definition *animations;
    unsigned int animation_count;
    enemy_animation_index_fn animation_index_for_state;
    enemy_ai_update_fn update_ai;
    jo_fixed movement_speed;
    int collision_left;
    int collision_right;
    int collision_top;
    int collision_bottom;
    int detection_range;
    int attack_range;
    int attack_vertical_range;
    unsigned short max_health;
} enemy_definition;

bool enemy_load_assets(void);
bool enemy_initialize_for_level(game_state *game);
bool enemy_blocks_player_at_map_x(const game_state *game, int map_x);
void enemy_update(game_state *game);
void enemy_draw(const game_state *game);

#endif
