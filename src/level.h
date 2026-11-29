#ifndef LEVEL_H
#define LEVEL_H

#include "game_state.h"

bool level_load_assets(level_id id);
bool level_switch(level_id id);
const char *level_get_prefix(level_id id);
void level_reset(level_state *level);
void level_draw(const level_state *level);

#endif
