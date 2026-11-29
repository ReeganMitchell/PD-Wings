#include <jo/jo.h>

#include "game_state.h"
#include "level.h"

#define LEVEL_MAP_DEPTH (300)
#define LEVEL_SKY_COLOR JO_COLOR_RGB(135, 206, 235)
#define LEVEL_MAX_MODELS (32)
#define LEVEL_MODEL_VIEW_DEPTH (301)
#define LEVEL_MODEL_SCALE (3)

#define LEVEL_LEVEL_COUNT (LEVEL_FINAL + 1)
#define LEVEL_ZONE_DIR_LENGTH (16)
#define LEVEL_FILENAME_LENGTH (16)

typedef struct
{
    level_id id;
    char zone_dir[LEVEL_ZONE_DIR_LENGTH];
    char prefix[LEVEL_FILENAME_LENGTH];
    char graphics_tex[LEVEL_FILENAME_LENGTH];
    char graphics_map[LEVEL_FILENAME_LENGTH];
    char collision_tex[LEVEL_FILENAME_LENGTH];
    char collision_map[LEVEL_FILENAME_LENGTH];
    char modmap[LEVEL_FILENAME_LENGTH];
    char objmap[LEVEL_FILENAME_LENGTH];
} level_descriptor;

typedef struct
{
    jo_3d_model *model;
    int x;
    int y;
} level_model;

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
    },
    {
        LEVEL_FINAL,
        "FINAL",
        "FIN",
        "FIN.TEX",
        "FIN.G.MAP",
        "FCC.TEX",
        "FIN.C.MAP",
        "FIN.MODMAP",
        "FIN.OBJMAP",
    },
};

static const level_descriptor *level_get_descriptor(level_id id)
{
    if ((int)id < 0 || (int)id >= LEVEL_LEVEL_COUNT)
        return JO_NULL;
    return &g_level_descriptors[(int)id];
}

const char *level_get_prefix(level_id id)
{
    const level_descriptor *descriptor = level_get_descriptor(id);

    return descriptor == JO_NULL ? "UNKNOWN" : descriptor->prefix;
}

static level_model g_level_models[LEVEL_MAX_MODELS];
static int g_level_model_count;
static jo_camera g_level_camera;

static void level_clear_models(void)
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

static void level_clear_maps(void)
{
    jo_map_free(GAME_GRAPHICS_MAP_ID);
    jo_map_free(GAME_COLLISION_MAP_ID);
}

static bool level_load_models(const level_descriptor *descriptor)
{
    char *data;
    char *line;
    int length;
    int i;

    g_level_model_count = 0;
    if (!jo_fs_cd("MOD"))
    {
        jo_core_error("Failed to enter %s MOD directory: %s",
                      descriptor->zone_dir, jo_get_last_error());
        return false;
    }
    data = jo_fs_read_file(descriptor->modmap, &length);
    if (data == JO_NULL)
    {
        jo_core_error("Failed to load %s: %s", descriptor->modmap,
                      jo_get_last_error());
        jo_fs_cd(JO_PARENT_DIR);
        return false;
    }
    data[length] = '\0';

    line = data;
    for (i = 0; i < LEVEL_MAX_MODELS && *line != '\0'; ++i)
    {
        char filename[13];
        int x;
        int y;
        char *cursor = line;
        char *tab;
        int filename_length;
        char *newline;
        int sign;

        while (*cursor == ' ' || *cursor == '\t')
            ++cursor;
        tab = cursor;
        while (*tab != '\0' && *tab != '\t')
            ++tab;
        filename_length = tab - cursor;
        if (filename_length > 0 && filename_length < (int)sizeof(filename)
            && *tab == '\t')
        {
            jo_memcpy(filename, cursor, (unsigned int)filename_length);
            filename[filename_length] = '\0';
            cursor = tab + 1;
            x = 0;
            sign = 1;
            if (*cursor == '-')
            {
                sign = -1;
                ++cursor;
            }
            while (*cursor >= '0' && *cursor <= '9')
            {
                x = x * 10 + (*cursor - '0');
                ++cursor;
            }
            x *= sign;
            while (*cursor == ' ' || *cursor == '\t')
                ++cursor;
            y = 0;
            sign = 1;
            if (*cursor == '-')
            {
                sign = -1;
                ++cursor;
            }
            while (*cursor >= '0' && *cursor <= '9')
            {
                y = y * 10 + (*cursor - '0');
                ++cursor;
            }
            y *= sign;

            if (g_level_model_count < LEVEL_MAX_MODELS)
            {
                jo_3d_model *model = jo_3d_load_model(filename);
                if (model == JO_NULL)
                {
                    jo_core_error("Failed to load 3D model %s: %s",
                                  filename, jo_get_last_error());
                    jo_free(data);
                    jo_fs_cd(JO_PARENT_DIR);
                    return false;
                }
                g_level_models[g_level_model_count].model = model;
                g_level_models[g_level_model_count].x = x;
                g_level_models[g_level_model_count].y = y;
                ++g_level_model_count;
            }
        }
        newline = line;
        while (*newline != '\0' && *newline != '\n')
            ++newline;
        if (*newline == '\0')
            break;
        line = newline + 1;
    }

    jo_free(data);
    if (!jo_fs_cd(JO_PARENT_DIR))
    {
        jo_core_error("Failed to return from %s MOD directory: %s",
                      descriptor->zone_dir, jo_get_last_error());
        return false;
    }
    return true;
}

bool level_load_assets(level_id id)
{
    const level_descriptor *descriptor = level_get_descriptor(id);

    if (descriptor == JO_NULL)
    {
        jo_core_error("Invalid level id %d", (int)id);
        return false;
    }
    level_clear_maps();
    level_clear_models();
    jo_set_default_background_color(LEVEL_SKY_COLOR);
    jo_3d_camera_init(&g_level_camera);
    jo_3d_camera_set_viewpoint(&g_level_camera, 0, 0, -150);
    jo_3d_camera_set_target(&g_level_camera, 0, 0, 0);
    if (!jo_fs_cd("LVL"))
    {
        jo_core_error("Failed to enter LVL directory: %s",
                      jo_get_last_error());
        return false;
    }
    if (!jo_fs_cd(descriptor->zone_dir))
    {
        jo_core_error("Failed to enter %s directory: %s",
                      descriptor->zone_dir, jo_get_last_error());
        return false;
    }
    if (jo_sprite_add_image_pack("TEX", descriptor->graphics_tex,
                                JO_COLOR_Green) < 0)
    {
        jo_core_error("Failed to load %s texture pack: %s",
                      descriptor->graphics_tex, jo_get_last_error());
        return false;
    }
    if (!jo_map_load_from_file(
            GAME_GRAPHICS_MAP_ID, LEVEL_MAP_DEPTH, "MAP",
            descriptor->graphics_map))
    {
        jo_core_error("Failed to load %s graphics map: %s",
                      descriptor->graphics_map, jo_get_last_error());
        return false;
    }
    if (jo_sprite_add_image_pack("TEX", descriptor->collision_tex,
                                JO_COLOR_Green) < 0)
    {
        jo_core_error("Failed to load %s collision texture pack: %s",
                      descriptor->collision_tex, jo_get_last_error());
        return false;
    }
    if (!jo_map_load_from_file(
            GAME_COLLISION_MAP_ID, 0, "MAP", descriptor->collision_map))
    {
        jo_core_error("Failed to load %s collision map: %s",
                      descriptor->collision_map, jo_get_last_error());
        return false;
    }
    if (!level_load_models(descriptor))
        return false;
    if (!jo_fs_cd(JO_PARENT_DIR) ||
        !jo_fs_cd(JO_PARENT_DIR))
    {
        jo_core_error("Failed to return to CD root: %s",
                      jo_get_last_error());
        return false;
    }
    return true;
}

bool level_switch(level_id id)
{
    if (level_get_descriptor(id) == JO_NULL)
    {
        jo_core_error("Invalid level id %d", (int)id);
        return false;
    }
    level_clear_maps();
    level_clear_models();
    return level_load_assets(id);
}

void level_reset(level_state *level)
{
    level->map_x = 0;
    level->map_y = 0;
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
                jo_3d_set_scale(
                    LEVEL_MODEL_SCALE,
                    LEVEL_MODEL_SCALE,
                    LEVEL_MODEL_SCALE);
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
                    jo_int2fixed(depth));
                jo_3d_model_draw(g_level_models[i].model);
            }
            jo_3d_pop_matrix();
        }
    }
    jo_3d_pop_matrix();
}
