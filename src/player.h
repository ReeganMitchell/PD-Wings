#ifndef PLAYER_H
#define PLAYER_H

#include "game_state.h"

typedef struct
{
    bool left_held;
    bool right_held;
    bool up_held;
    bool down_held;
    bool jump_pressed;
    bool attack_pressed;
} player_input_state;

bool player_load_assets(player_state *player);
void player_reset(player_state *player, level_state *level);
bool player_select_next_character(player_state *player);
void player_update_input(player_state *player, player_input_state input);
void player_update_action_state(
    player_state *player,
    bool attack_requested);
const char *player_get_character_name(const player_state *player);
int player_get_max_speed(const player_state *player);
void player_update(game_state *game);
void player_update_animation(player_state *player);
void player_draw(const player_state *player);
void player_get_world_bounds(
    const player_state *player,
    const level_state *level,
    int *left,
    int *top,
    int *right,
    int *bottom);

#endif
