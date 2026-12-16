#ifndef INPUT_H
#define INPUT_H

#include "player.h"

void input_capture_frame(void);
void input_end_simulation_step(void);
player_input_state input_get_player_input(void);
bool input_character_switch_requested(void);
bool input_reset_requested(void);
bool input_level_previous_requested(void);
bool input_level_next_requested(void);

#endif
