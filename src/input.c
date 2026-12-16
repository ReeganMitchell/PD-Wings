#include <jo/jo.h>

#include "input.h"

static bool g_left_held;
static bool g_right_held;
static bool g_up_held;
static bool g_down_held;
static bool g_jump_pressed;
static bool g_attack_pressed;
static bool g_character_switch_pressed;
static bool g_reset_pressed;
static bool g_level_previous_pressed;
static bool g_level_next_pressed;

void input_capture_frame(void)
{
    bool start_held;

    if (!jo_is_pad1_available())
    {
        g_left_held = false;
        g_right_held = false;
        g_up_held = false;
        g_down_held = false;
        g_jump_pressed = false;
        g_attack_pressed = false;
        g_character_switch_pressed = false;
        g_reset_pressed = false;
        g_level_previous_pressed = false;
        g_level_next_pressed = false;
        return;
    }

    start_held = jo_is_pad1_key_pressed(JO_KEY_START);
    g_left_held = jo_is_pad1_key_pressed(JO_KEY_LEFT);
    g_right_held = jo_is_pad1_key_pressed(JO_KEY_RIGHT);
    g_up_held = jo_is_pad1_key_pressed(JO_KEY_UP);
    g_down_held = jo_is_pad1_key_pressed(JO_KEY_DOWN);
    g_jump_pressed |= jo_is_pad1_key_down(JO_KEY_C);
    g_attack_pressed |= jo_is_pad1_key_down(JO_KEY_B);
    g_character_switch_pressed |= jo_is_pad1_key_down(JO_KEY_X);
    g_reset_pressed |= jo_is_pad1_key_down(JO_KEY_START) &&
                       !jo_is_pad1_key_pressed(JO_KEY_L) &&
                       !jo_is_pad1_key_pressed(JO_KEY_R);
    if (start_held)
    {
        g_level_previous_pressed |= jo_is_pad1_key_down(JO_KEY_L);
        g_level_next_pressed |= jo_is_pad1_key_down(JO_KEY_R);
    }
}

void input_end_simulation_step(void)
{
    g_jump_pressed = false;
    g_attack_pressed = false;
    g_character_switch_pressed = false;
    g_reset_pressed = false;
    g_level_previous_pressed = false;
    g_level_next_pressed = false;
}

bool input_character_switch_requested(void)
{
    return g_character_switch_pressed;
}

player_input_state input_get_player_input(void)
{
    player_input_state input;

    input.left_held = g_left_held;
    input.right_held = g_right_held;
    input.up_held = g_up_held;
    input.down_held = g_down_held;
    input.jump_pressed = g_jump_pressed;
    input.attack_pressed = g_attack_pressed;
    return input;
}

bool input_reset_requested(void)
{
    return g_reset_pressed;
}

bool input_level_previous_requested(void)
{
    return g_level_previous_pressed;
}

bool input_level_next_requested(void)
{
    return g_level_next_pressed;
}
