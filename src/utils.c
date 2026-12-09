#include "utils.h"
#include <jo/jo.h>
#include "level.h"

static bool level_parse_coordinate(const char *text, int *value)
{
    const char *cursor = text;
    int negative = 0;
    int magnitude = 0;
    int digit_count = 0;
    int limit;

    while (*cursor == ' ' || *cursor == '\t')
        ++cursor;

    if (*cursor == '-' || *cursor == '+')
    {
        negative = *cursor == '-';
        ++cursor;
    }

    limit = negative ? 32768 : 32767;

    while (*cursor >= '0' && *cursor <= '9')
    {
        int digit = *cursor - '0';

        if (magnitude > (limit - digit) / 10)
            return false;
        magnitude = magnitude * 10 + digit;
        ++digit_count;
        ++cursor;
    }

    if (digit_count == 0)
        return false;

    while (*cursor == ' ' || *cursor == '\t')
        ++cursor;

    if (*cursor != '\0')
        return false;
        
    *value = negative ? -magnitude : magnitude;
    return true;
}

static bool level_parse_positive_id(const char *text, unsigned short *id)
{
    const char *cursor = text;
    unsigned int value = 0;

    if (*cursor == '\0')
        return false;
    while (*cursor >= '0' && *cursor <= '9')
    {
        unsigned int digit = (unsigned int)(*cursor - '0');

        if (value > (65535u - digit) / 10u)
            return false;
        value = value * 10u + digit;
        ++cursor;
    }
    if (*cursor != '\0' || value == 0)
        return false;
    *id = (unsigned short)value;
    return true;
}

static bool level_string_starts_with(const char *text, const char *prefix)
{
    while (*prefix != '\0')
    {
        if (*text++ != *prefix++)
            return false;
    }
    return true;
}

static bool level_parse_objmap_line(
    char *line,
    level_state *level,
    bool *has_start)
{
    char *first_tab = line;
    char *second_tab;
    char *name;
    char *x_text;
    char *y_text;
    int x;
    int y;
    unsigned short id;
    level_object_type object_type;
    level_enemy_type enemy_type = LEVEL_ENEMY_TYPE_1;
    int name_length;

    while (*first_tab != '\0' && *first_tab != '\t')
        ++first_tab;
    if (*first_tab == '\0')
        return false;
    *first_tab++ = '\0';
    second_tab = first_tab;
    while (*second_tab != '\0' && *second_tab != '\t')
        ++second_tab;
    if (*second_tab == '\0')
        return false;
    *second_tab++ = '\0';
    y_text = second_tab;
    while (*second_tab != '\0')
    {
        if (*second_tab == '\t')
            return false;
        ++second_tab;
    }
    name = line;
    x_text = first_tab;
    name_length = 0;
    while (name[name_length] != '\0')
        ++name_length;
    if (name_length == 0 || name_length >= 32 ||
        !level_parse_coordinate(x_text, &x) ||
        !level_parse_coordinate(y_text, &y))
        return false;

    if (jo_strcmp(name, "START") == 0)
    {
        if (*has_start)
            return false;
        *has_start = true;
        object_type = LEVEL_OBJECT_START;
        level->start_x = x;
        level->start_y = y;
    }
    else if (jo_strcmp(name, "END") == 0)
    {
        if (level->has_end)
            return false;
        level->has_end = true;
        object_type = LEVEL_OBJECT_END;
        level->end_x = x;
        level->end_y = y;
    }
    else if (level_string_starts_with(name, "CHECKPOINT_") ||
             level_string_starts_with(name, "CHECK_"))
    {
        const char *id_text = name +
                              (level_string_starts_with(name, "CHECKPOINT_") ? 11 : 6);
        unsigned int i;

        if (!level_parse_positive_id(id_text, &id) ||
            level->checkpoint_count >= LEVEL_MAX_CHECKPOINTS)
            return false;
        for (i = 0; i < level->checkpoint_count; ++i)
        {
            if (level->checkpoints[i].id == id)
                return false;
        }
        object_type = LEVEL_OBJECT_CHECKPOINT;
        level->checkpoints[level->checkpoint_count].id = id;
        level->checkpoints[level->checkpoint_count].x = x;
        level->checkpoints[level->checkpoint_count].y = y;
        ++level->checkpoint_count;
    }
    else if (level_string_starts_with(name, "ENEMY1_") ||
             level_string_starts_with(name, "ENEMY2_") ||
             level_string_starts_with(name, "ENEMY_"))
    {
        const char *id_text;
        unsigned int i;

        if (level_string_starts_with(name, "ENEMY1_"))
        {
            enemy_type = LEVEL_ENEMY_TYPE_1;
            id_text = name + 7;
        }
        else if (level_string_starts_with(name, "ENEMY2_"))
        {
            enemy_type = LEVEL_ENEMY_TYPE_2;
            id_text = name + 7;
        }
        else
            id_text = name + 6;
        if (!level_parse_positive_id(id_text, &id) ||
            level->enemy_count >= LEVEL_MAX_ENEMIES)
            return false;
        for (i = 0; i < level->enemy_count; ++i)
        {
            if (level->enemies[i].type == enemy_type &&
                level->enemies[i].id == id)
                return false;
        }
        object_type = LEVEL_OBJECT_ENEMY;
        level->enemies[level->enemy_count].type = enemy_type;
        level->enemies[level->enemy_count].id = id;
        level->enemies[level->enemy_count].x = x;
        level->enemies[level->enemy_count].y = y;
        ++level->enemy_count;
    }
    else
        return false;

    (void)object_type;
    return true;
}

static bool level_parse_objmap(
    char *data,
    int length,
    level_state *level,
    const char *filename)
{
    char *line = data;
    char *limit = data + length;
    bool has_start = false;

    while (line < limit)
    {
        char *end = line;
        int line_length;

        while (end < limit && *end != '\n')
            ++end;
        line_length = (int)(end - line);
        if (line_length > 0 && line[line_length - 1] == '\r')
            --line_length;
        if (line_length >= LEVEL_OBJMAP_LINE_LENGTH)
        {
            jo_core_error("%s contains an overlong line", filename);
            return false;
        }
        line[line_length] = '\0';
        if (line_length > 0 &&
            !level_parse_objmap_line(line, level, &has_start))
        {
            jo_core_error("%s contains an invalid placement", filename);
            return false;
        }
        line = end < limit ? end + 1 : limit;
    }
    if (!has_start)
    {
        jo_core_error("%s must contain exactly one START", filename);
        return false;
    }
    return true;
}

static bool level_parse_model_line(char *line, int *x, int *y)
{
    char *first_tab = line;
    char *second_tab;
    int filename_length;
    int basename_length;
    int i;

    while (*first_tab != '\0' && *first_tab != '\t')
        ++first_tab;
    if (*first_tab == '\0')
        return false;
    *first_tab++ = '\0';
    second_tab = first_tab;
    while (*second_tab != '\0' && *second_tab != '\t')
        ++second_tab;
    if (*second_tab == '\0')
        return false;
    *second_tab++ = '\0';
    {
        char *cursor = second_tab;

        while (*cursor != '\0')
        {
            if (*cursor++ == '\t')
                return false;
        }
    }

    filename_length = jo_strlen(line);
    if (filename_length < 5 || filename_length > 12 ||
        jo_strcmp(line + filename_length - 4, ".JOM") != 0)
        return false;
    basename_length = filename_length - 4;
    if (basename_length > 8)
        return false;
    for (i = 0; i < basename_length; ++i)
    {
        char character = line[i];

        if (!((character >= 'A' && character <= 'Z') ||
              (character >= '0' && character <= '9') ||
              character == '_'))
            return false;
    }
    if (!level_parse_coordinate(first_tab, x) ||
        !level_parse_coordinate(second_tab, y))
        return false;
    return true;
}

static bool level_load_model_map(const level_descriptor *descriptor)
{
    char *data;
    char *line;
    int length;
    char *limit;

    if (!jo_fs_file_exists(descriptor->modmap))
        return true;
    data = jo_fs_read_file(descriptor->modmap, &length);
    if (data == JO_NULL)
    {
        jo_core_error("Failed to load %s: %s", descriptor->modmap,
                      jo_get_last_error());
        return false;
    }
    line = data;
    limit = data + length;
    while (line < limit)
    {
        char *end = line;
        int line_length;
        int x;
        int y;

        while (end < limit && *end != '\n')
            ++end;
        line_length = (int)(end - line);
        if (line_length > 0 && line[line_length - 1] == '\r')
            --line_length;
        if (line_length >= LEVEL_MODEL_LINE_LENGTH)
        {
            jo_core_error("%s contains an overlong line", descriptor->modmap);
            jo_free(data);
            return false;
        }
        line[line_length] = '\0';
        if (line_length > 0)
        {
            jo_3d_model *model;

            if (g_level_model_count >= LEVEL_MAX_MODELS ||
                !level_parse_model_line(line, &x, &y))
            {
                jo_core_error("%s contains an invalid model placement",
                              descriptor->modmap);
                jo_free(data);
                return false;
            }
            model = jo_3d_load_model(line);
            if (model == JO_NULL)
            {
                jo_core_error("Failed to load 3D model %s: %s",
                              line, jo_get_last_error());
                jo_free(data);
                return false;
            }
            g_level_models[g_level_model_count].model = model;
            g_level_models[g_level_model_count].x = x;
            g_level_models[g_level_model_count].y = y;
            ++g_level_model_count;
        }
        line = end < limit ? end + 1 : limit;
    }
    jo_free(data);
    return true;
}

static bool level_load_objmap(
    const level_descriptor *descriptor,
    level_state *level)
{
    char *data;
    int length;
    bool success;

    if (!jo_fs_file_exists(descriptor->objmap))
    {
        jo_core_error("Missing required gameplay placement file %s",
                      descriptor->objmap);
        return false;
    }
    data = jo_fs_read_file(descriptor->objmap, &length);
    if (data == JO_NULL)
    {
        jo_core_error("Failed to load %s: %s", descriptor->objmap,
                      jo_get_last_error());
        return false;
    }
    success = level_parse_objmap(data, length, level, descriptor->objmap);
    jo_free(data);
    return success;
}

static bool level_validate_enemy_placements(
    const level_descriptor *descriptor,
    const level_state *level)
{
    unsigned int i;

    for (i = 0; i < level->enemy_count; ++i)
    {
        const level_enemy_placement *placement = &level->enemies[i];
        enemy_archetype_id archetype;

        if (placement->type >= LEVEL_ENEMY_TYPE_COUNT)
        {
            jo_core_error("Level %s has an invalid enemy type slot",
                          descriptor->prefix);
            return false;
        }
        archetype = descriptor->enemy_roster[placement->type];
        if (archetype <= ENEMY_ARCHETYPE_NONE ||
            archetype >= ENEMY_ARCHETYPE_COUNT)
        {
            jo_core_error(
                "Level %s does not define an enemy for placement %u",
                descriptor->prefix, (unsigned int)placement->id);
            return false;
        }
    }
    return true;
}

bool cd_return_to_root(unsigned int directory_depth)
{
    bool success = true;

    while (directory_depth > 0)
    {
        if (!jo_fs_cd(JO_PARENT_DIR))
        {
            jo_core_error("Failed to return to CD root: %s",
                          jo_get_last_error());
            success = false;
        }
        --directory_depth;
    }
    return success;
}

static bool level_assets_available(
    const level_descriptor *descriptor,
    level_state *level)
{
    unsigned int directory_depth = 0;
    bool success = false;

    if (!jo_fs_cd("LVL"))
    {
        jo_core_error("Failed to enter LVL directory: %s",
                      jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_cd(descriptor->zone_dir))
    {
        jo_core_error("Level directory %s is unavailable: %s",
                      descriptor->zone_dir, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_cd("TEX"))
    {
        jo_core_error("Level %s has no TEX directory: %s",
                      descriptor->prefix, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_file_exists(descriptor->graphics_tex) ||
        !jo_fs_file_exists(descriptor->collision_tex))
    {
        jo_core_error("Level %s is missing a required texture pack",
                      descriptor->prefix);
        goto cleanup;
    }
    if (!jo_fs_cd(JO_PARENT_DIR))
    {
        jo_core_error("Failed to leave %s TEX directory: %s",
                      descriptor->prefix, jo_get_last_error());
        goto cleanup;
    }
    --directory_depth;
    if (!jo_fs_cd("MAP"))
    {
        jo_core_error("Level %s has no MAP directory: %s",
                      descriptor->prefix, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_file_exists(descriptor->graphics_map) ||
        !jo_fs_file_exists(descriptor->collision_map))
    {
        jo_core_error("Level %s is missing a required tile map",
                      descriptor->prefix);
        goto cleanup;
    }
    if (!jo_fs_cd(JO_PARENT_DIR))
    {
        jo_core_error("Failed to leave %s MAP directory: %s",
                      descriptor->prefix, jo_get_last_error());
        goto cleanup;
    }
    --directory_depth;
    if (!jo_fs_cd("MOD"))
    {
        jo_core_error("Level %s has no MOD directory: %s",
                      descriptor->prefix, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_file_exists(descriptor->objmap))
    {
        jo_core_error("Level %s is missing required %s",
                      descriptor->prefix, descriptor->objmap);
        goto cleanup;
    }
    if (!level_load_objmap(descriptor, level) ||
        !level_validate_enemy_placements(descriptor, level))
        goto cleanup;
    success = true;

cleanup:
    if (!cd_return_to_root(directory_depth))
        success = false;
    return success;
}

bool level_load_assets(level_id id, level_state *level)
{
    const level_descriptor *descriptor = level_get_descriptor(id);
    level_state loaded_level = {0};
    unsigned int directory_depth = 0;
    bool success = false;

    if (descriptor == JO_NULL)
    {
        jo_core_error("Invalid level id %d", (int)id);
        return false;
    }
    loaded_level.id = id;
    if (!level_assets_available(descriptor, &loaded_level))
        return false;
    level_clear_maps();
    level_clear_models();

    if (!jo_fs_cd("LVL"))
    {
        jo_core_error("Failed to enter LVL directory: %s",
                      jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!jo_fs_cd(descriptor->zone_dir))
    {
        jo_core_error("Failed to enter %s directory: %s",
                      descriptor->zone_dir, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (jo_sprite_add_image_pack(
            "TEX", descriptor->graphics_tex, JO_COLOR_Green) < 0)
    {
        jo_core_error("Failed to load %s texture pack: %s",
                      descriptor->graphics_tex, jo_get_last_error());
        goto cleanup;
    }
    if (!jo_map_load_from_file(
            GAME_GRAPHICS_MAP_ID, LEVEL_MAP_DEPTH, "MAP",
            descriptor->graphics_map))
    {
        jo_core_error("Failed to load %s graphics map: %s",
                      descriptor->graphics_map, jo_get_last_error());
        goto cleanup;
    }
    if (jo_sprite_add_image_pack(
            "TEX", descriptor->collision_tex, JO_COLOR_Green) < 0)
    {
        jo_core_error("Failed to load %s collision texture pack: %s",
                      descriptor->collision_tex, jo_get_last_error());
        goto cleanup;
    }
    if (!jo_map_load_from_file(
            GAME_COLLISION_MAP_ID, 0, "MAP", descriptor->collision_map))
    {
        jo_core_error("Failed to load %s collision map: %s",
                      descriptor->collision_map, jo_get_last_error());
        goto cleanup;
    }
    if (!jo_fs_cd("MOD"))
    {
        jo_core_error("Failed to enter %s MOD directory: %s",
                      descriptor->zone_dir, jo_get_last_error());
        goto cleanup;
    }
    ++directory_depth;
    if (!level_load_model_map(descriptor))
        goto cleanup;
    success = true;

cleanup:
    if (!cd_return_to_root(directory_depth))
        success = false;
    if (!success)
    {
        level_clear_maps();
        level_clear_models();
        return false;
    }
    jo_set_default_background_color(LEVEL_SKY_COLOR);
    jo_3d_camera_init(&g_level_camera);
    jo_3d_camera_set_viewpoint(
        &g_level_camera, 0, 0, -LEVEL_MODEL_CAMERA_DISTANCE);
    jo_3d_camera_set_target(&g_level_camera, 0, 0, 0);
    *level = loaded_level;
    level_reset(level);
    return true;
}
