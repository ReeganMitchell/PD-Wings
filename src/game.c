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

static void game_switch_level(level_id id)
{
    bool resume_cd = jo_audio_is_cd_playing() &&
                     !jo_audio_is_cd_paused();

    if (resume_cd)
        jo_audio_pause_cd();
    if (level_switch(id, &g_game.level))
    {
        player_reset(&g_game.player, &g_game.level);
        if (!enemy_initialize_for_level(&g_game))
            jo_core_error("Failed to initialize enemies for level %s",
                          level_get_prefix(g_game.level.id));
    }
    if (resume_cd)
        jo_audio_resume_cd();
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
        jo_profile_begin(JO_PROFILE_USER(0));
        if (input_character_switch_requested())
        {
            bool resume_cd = jo_audio_is_cd_playing() &&
                             !jo_audio_is_cd_paused();

            if (resume_cd)
                jo_audio_pause_cd();
            input_update_character_selection(&g_game);
            if (resume_cd)
                jo_audio_resume_cd();
        }
        if (input_level_previous_requested())
            game_switch_relative_level(true);
        else if (input_level_next_requested())
            game_switch_relative_level(false);
        if (input_reset_requested())
            game_reset();
        input_update_movement(&g_game);
        input_update_actions(&g_game);
        player_update(&g_game);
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
    jo_audio_play_cd_track(2, 2, true);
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
