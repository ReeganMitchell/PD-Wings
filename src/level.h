#ifndef LEVEL_H
#define LEVEL_H

#include "game_state.h"

#define LEVEL_MAP_DEPTH (300)
#define LEVEL_SKY_COLOR JO_COLOR_RGB(135, 206, 235)
#define LEVEL_MAX_MODELS (32)
#define LEVEL_MODEL_CAMERA_DISTANCE (150)
#define LEVEL_MODEL_VIEW_DEPTH (LEVEL_MAP_DEPTH + 1)
#define LEVEL_MODEL_DEPTH_SCALE (JO_FIXED_1_DIV_2)
#define LEVEL_OBJMAP_LINE_LENGTH (48)
#define LEVEL_MODEL_LINE_LENGTH (48)

typedef struct
{
    level_id id;
    char zone_dir[16];
    char prefix[16];
    char graphics_tex[16];
    char graphics_map[16];
    char collision_tex[16];
    char collision_map[16];
    char modmap[16];
    char objmap[16];
    enemy_archetype_id enemy_roster[LEVEL_ENEMY_TYPE_COUNT];
} level_descriptor;

typedef struct
{
    jo_3d_model *model;
    int x;
    int y;
} level_model;

extern level_model g_level_models[LEVEL_MAX_MODELS];
extern int g_level_model_count;
extern jo_camera g_level_camera;

const level_descriptor *level_get_descriptor(level_id id);
void level_clear_models(void);
void level_clear_maps(void);
bool level_switch(level_id id, level_state *level);
const char *level_get_prefix(level_id id);
void level_reset(level_state *level);
void level_update_checkpoint(
    level_state *level,
    int player_left,
    int player_top,
    int player_right,
    int player_bottom);
void level_draw(const level_state *level);

#endif
