#include <jo/jo.h>

#include "game_state.h"
#include "level.h"
#include "utils.h"

#define LEVEL_LEVEL_COUNT (LEVEL_FINAL + 1)
#define LEVEL_ZONE_DIR_LENGTH (16)
#define LEVEL_FILENAME_LENGTH (16)

static const level_descriptor g_level_descriptors[LEVEL_LEVEL_COUNT] = {
    {
        LEVEL_TEST,
        "TEST",
        "TEST",
        "TEST.TEX",
        "TESTG.MAP",
        "TESTC.TEX",
        "TESTC.MAP",
        "TEST.MODMAP",
        "TEST.OBJMAP",
        { ENEMY_ARCHETYPE_TST, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z1A1,
        "ZONE1",
        "Z1A1",
        "Z1A1.TEX",
        "Z1A1G.MAP",
        "Z1C.TEX",
        "Z1A1C.MAP",
        "Z1A1.MODMAP",
        "Z1A1.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z1A2,
        "ZONE1",
        "Z1A2",
        "Z1A2.TEX",
        "Z1A2G.MAP",
        "Z1C.TEX",
        "Z1A2C.MAP",
        "Z1A2.MODMAP",
        "Z1A2.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z2A1,
        "ZONE2",
        "Z2A1",
        "Z2A1.TEX",
        "Z2A1G.MAP",
        "Z2C.TEX",
        "Z2A1C.MAP",
        "Z2A1.MODMAP",
        "Z2A1.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z2A2,
        "ZONE2",
        "Z2A2",
        "Z2A2.TEX",
        "Z2A2G.MAP",
        "Z2C.TEX",
        "Z2A2C.MAP",
        "Z2A2.MODMAP",
        "Z2A2.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z3A1,
        "ZONE3",
        "Z3A1",
        "Z3A1.TEX",
        "Z3A1G.MAP",
        "Z3C.TEX",
        "Z3A1C.MAP",
        "Z3A1.MODMAP",
        "Z3A1.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z3A2,
        "ZONE3",
        "Z3A2",
        "Z3A2.TEX",
        "Z3A2G.MAP",
        "Z3C.TEX",
        "Z3A2C.MAP",
        "Z3A2.MODMAP",
        "Z3A2.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z4A1,
        "ZONE4",
        "Z4A1",
        "Z4A1.TEX",
        "Z4A1G.MAP",
        "Z4C.TEX",
        "Z4A1C.MAP",
        "Z4A1.MODMAP",
        "Z4A1.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_Z4A2,
        "ZONE4",
        "Z4A2",
        "Z4A2.TEX",
        "Z4A2G.MAP",
        "Z4C.TEX",
        "Z4A2C.MAP",
        "Z4A2.MODMAP",
        "Z4A2.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
    {
        LEVEL_FINAL,
        "FINAL",
        "FIN",
        "FIN.TEX",
        "FING.MAP",
        "FINC.TEX",
        "FINC.MAP",
        "FIN.MODMAP",
        "FIN.OBJMAP",
        { ENEMY_ARCHETYPE_NONE, ENEMY_ARCHETYPE_NONE },
    },
};

level_model g_level_models[LEVEL_MAX_MODELS];
int g_level_model_count;
jo_camera g_level_camera;

const level_descriptor *level_get_descriptor(level_id id)
{
    if ((int)id < 0 || (int)id >= LEVEL_LEVEL_COUNT)
        return JO_NULL;
    if (g_level_descriptors[(int)id].id != id)
        return JO_NULL;
    return &g_level_descriptors[(int)id];
}

const char *level_get_prefix(level_id id)
{
    const level_descriptor *descriptor = level_get_descriptor(id);

    return descriptor == JO_NULL ? "UNKNOWN" : descriptor->prefix;
}

void level_clear_models(void)
{
    int i;

    for (i = 0; i < g_level_model_count; ++i)
    {
        jo_3d_free_model(g_level_models[i].model);
        g_level_models[i].model = JO_NULL;
        g_level_models[i].x = 0;
        g_level_models[i].y = 0;
    }
    g_level_model_count = 0;
}

void level_clear_maps(void)
{
    jo_map_free(GAME_GRAPHICS_MAP_ID);
    jo_map_free(GAME_COLLISION_MAP_ID);
}

bool level_switch(level_id id, level_state *level)
{
    return level_load_assets(id, level);
}

void level_reset(level_state *level)
{
    level->map_x = 0;
    level->map_y = 0;
    level->active_checkpoint = 0;
    level->respawn_x = level->start_x;
    level->respawn_y = level->start_y;
}

void level_update_checkpoint(
    level_state *level,
    int player_left,
    int player_top,
    int player_right,
    int player_bottom)
{
    unsigned int i;

    for (i = 0; i < level->checkpoint_count; ++i)
    {
        const level_checkpoint *checkpoint = &level->checkpoints[i];

        if (checkpoint->id == level->active_checkpoint)
            continue;
        if (checkpoint->x >= player_left &&
            checkpoint->x <= player_right &&
            checkpoint->y >= player_top &&
            checkpoint->y <= player_bottom)
        {
            level->active_checkpoint = checkpoint->id;
            level->respawn_x = checkpoint->x;
            level->respawn_y = checkpoint->y;
            return;
        }
    }
}

void level_draw(const level_state *level)
{
    int i;

    jo_map_draw(GAME_GRAPHICS_MAP_ID, level->map_x, level->map_y);
    jo_3d_camera_look_at(&g_level_camera);
    jo_3d_push_matrix();
    {
        for (i = 0; i < g_level_model_count; ++i)
        {
            jo_fixed projection;
            jo_fixed required_x;
            jo_fixed required_y;
            int screen_x;
            int screen_y;
            int depth;

            jo_3d_push_matrix();
            {
                projection = jo_3d_get_projection_distance();
                depth = LEVEL_MODEL_VIEW_DEPTH;

                screen_x = g_level_models[i].x - level->map_x -
                           (jo_core_get_screen_width() / 2);
                screen_y = g_level_models[i].y - level->map_y -
                           (jo_core_get_screen_height() / 2);
                required_x = jo_fixed_mult(
                    jo_int2fixed(screen_x),
                    jo_fixed_div(jo_int2fixed(depth), projection));
                required_y = jo_fixed_mult(
                    jo_int2fixed(screen_y),
                    jo_fixed_div(jo_int2fixed(depth), projection));
                jo_3d_translate_matrix_fixed(
                    required_x,
                    required_y,
                    jo_int2fixed(depth - LEVEL_MODEL_CAMERA_DISTANCE));
                jo_3d_set_scale_fixed(
                    JO_FIXED_1,
                    JO_FIXED_1,
                    LEVEL_MODEL_DEPTH_SCALE);
                jo_3d_model_draw(g_level_models[i].model);
            }
            jo_3d_pop_matrix();
        }
    }
    jo_3d_pop_matrix();
}
