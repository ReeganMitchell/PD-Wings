#include <jo/jo.h>

#include "hud.h"
#include "level.h"
#include "player.h"
#include "game_state.h"

void hud_draw(game_state *g_game)
{
    jo_printf(0, 0, "LEVEL - %-12s | CHAR - %-12s",
              level_get_prefix(g_game->level.id), player_get_character_name(&g_game->player));
    jo_printf(0, 1, "C:jump B:atk X:char Y:prof START:reset");
    jo_printf(0, 2, "MAX SPD:%-2d SPRITE VRAM:%d%%",
              player_get_max_speed(&g_game->player),
              jo_sprite_usage_percent());
    jo_printf(0, 3, "PAD:%-3s UP:%-8s RAW:%04X",
              jo_is_pad1_available() ? "yes" : "no",
              jo_is_pad1_key_pressed(JO_KEY_UP) ? "PRESSED" : "RELEASED",
              jo_get_raw_input_key_pressed(JO_INPUT_PORT1_FIRST_DEVICE));
}