#ifndef UTILS_H
#define UTILS_H

#include "game_state.h"

bool cd_return_to_root(unsigned int directory_depth);
bool level_load_assets(level_id id, level_state *level);

#endif
