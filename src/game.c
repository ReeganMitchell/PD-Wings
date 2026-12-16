#include <jo/jo.h>

#include "game.h"
#include "game_state.h"
#include "enemy.h"
#include "input.h"
#include "level.h"
#include "utils.h"
#include "player.h"
#include "profiler.h"
#include "hud.h"

#define SIMULATION_RATE_HZ 60u
#define MAX_SIMULATION_STEPS_PER_FRAME 4u

static game_state g_game;
static unsigned int g_simulation_last_vblank;
static unsigned int g_simulation_accumulator;

static void game_play_level_music(level_id id)
{
    const level_descriptor *descriptor = level_get_descriptor(id);
    char filename[16];

    jo_audio_stop_music();
    if (descriptor == JO_NULL)
        return;

    if (!jo_fs_cd("LVL"))
    {
        jo_core_error("Failed to enter music directory for level %s",
                      descriptor->prefix);
        return;
    }
    if (!jo_fs_cd(descriptor->zone_dir))
    {
        jo_fs_cd(JO_PARENT_DIR);
        jo_core_error("Failed to enter music directory for level %s",
                      descriptor->prefix);
        return;
    }

    jo_snprintf(filename, sizeof(filename), "%s.WAV", descriptor->prefix);
    if (jo_fs_file_exists(filename))
    {
        if (!jo_audio_play_music(filename, true))
            jo_core_error("Failed to stream %s", filename);
    }
    jo_fs_cd(JO_PARENT_DIR);
    jo_fs_cd(JO_PARENT_DIR);
}

static void game_switch_level(level_id id)
{
    if (level_switch(id, &g_game.level))
    {
        player_reset(&g_game.player, &g_game.level);
        if (!enemy_initialize_for_level(&g_game))
            jo_core_error("Failed to initialize enemies for level %s",
                          level_get_prefix(g_game.level.id));
        game_play_level_music(id);
    }
}

static void game_switch_relative_level(bool previous)
{
    int id = (int)g_game.level.id;

    if (previous)
        id = id > LEVEL_TEST ? id - 1 : LEVEL_FINAL;
    else
        id = id < LEVEL_FINAL ? id + 1 : LEVEL_TEST;
    game_switch_level((level_id)id);
}

static void game_update_simulation(void)
{
    unsigned int vblank_count = jo_core_get_vblank_count();
    unsigned int elapsed_vblanks = vblank_count - g_simulation_last_vblank;
    unsigned int refresh_rate = (unsigned int)jo_core_get_refresh_rate();
    unsigned int steps = 0;

    g_simulation_last_vblank = vblank_count;
    if (elapsed_vblanks > MAX_SIMULATION_STEPS_PER_FRAME)
        elapsed_vblanks = MAX_SIMULATION_STEPS_PER_FRAME;
    g_simulation_accumulator += elapsed_vblanks * SIMULATION_RATE_HZ;

    while (g_simulation_accumulator >= refresh_rate &&
           steps < MAX_SIMULATION_STEPS_PER_FRAME)
    {
        player_input_state player_input = input_get_player_input();

        jo_profile_begin(JO_PROFILE_USER(0));
        if (input_character_switch_requested())
        {
            player_select_next_character(&g_game.player);
        }
        if (input_level_previous_requested())
            game_switch_relative_level(true);
        else if (input_level_next_requested())
            game_switch_relative_level(false);
        if (input_reset_requested())
            game_reset();
        player_update_input(&g_game.player, player_input);
        player_update(&g_game);
        player_update_action_state(
            &g_game.player, player_input.attack_pressed);
        enemy_update(&g_game);
        player_update_animation(&g_game.player);
        jo_profile_end(JO_PROFILE_USER(0));

        input_end_simulation_step();
        g_simulation_accumulator -= refresh_rate;
        ++steps;
    }

    if (g_simulation_accumulator >= refresh_rate)
        g_simulation_accumulator %= refresh_rate;
}

bool game_init(void)
{
    g_game.level.id = LEVEL_TEST;
    if (!level_load_assets(LEVEL_TEST, &g_game.level) ||
        !player_load_assets(&g_game.player) ||
        !enemy_load_assets())
        return false;
    game_reset();
    profiler_init();
    g_simulation_last_vblank = jo_core_get_vblank_count();
    g_simulation_accumulator = 0;
    game_play_level_music(LEVEL_TEST);
    return true;
}

void game_reset(void)
{
    level_reset(&g_game.level);
    player_reset(&g_game.player, &g_game.level);
    if (!enemy_initialize_for_level(&g_game))
        jo_core_error("Failed to initialize enemies for level %s",
                      level_get_prefix(g_game.level.id));
}

void game_loop(void)
{
    profiler_update();
    input_capture_frame();
    game_update_simulation();

    jo_profile_begin(JO_PROFILE_USER(1));
    level_draw(&g_game.level);
    player_draw(&g_game.player);
    enemy_draw(&g_game);
    hud_draw(&g_game);
    jo_profile_end(JO_PROFILE_USER(1));

    profiler_draw();
}
