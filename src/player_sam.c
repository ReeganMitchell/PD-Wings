#include "player_character.h"

#define SAM_MAX_SPEED (4)
#define SAM_GROUND_ACCELERATION (JO_FIXED_1 / 4)
#define SAM_AIR_ACCELERATION (JO_FIXED_1 * 3 / 32)
#define SAM_FRICTION (JO_FIXED_1 * 2 / 25)
#define SAM_ATTACK_DAMAGE (20)
#define SAM_MELEE_BOX_LEFT (35)
#define SAM_MELEE_BOX_TOP (10)
#define SAM_MELEE_BOX_RIGHT (75)
#define SAM_MELEE_BOX_BOTTOM (40)
#define SAM_GROUNDED_ACTIVE_FIRST_FRAME (2)
#define SAM_GROUNDED_ACTIVE_LAST_FRAME (5)
#define SAM_AERIAL_ACTIVE_FIRST_FRAME (1)
#define SAM_AERIAL_ACTIVE_LAST_FRAME (4)
#define SAM_SPIN_RADIUS (30)

static const player_animation_definition g_animations[] =
{
    { PLAYER_ANIMATION_IDLE, "IDLE.BIN", 10, 48, 48, 48, 0, 6, true },
    { PLAYER_ANIMATION_RUN, "RUN.BIN", 8, 48, 48, 48, 0, 4, true },
    { PLAYER_ANIMATION_JUMP, "JUMP.BIN", 6, 48, 48, 48, 0, 4, true },
    { PLAYER_ANIMATION_WALL, "WALL.BIN", 6, 48, 48, 48, 0, 4, true },
    { PLAYER_ANIMATION_SLIDE, "SLIDE.BIN", 8, 48, 48, 48, 0, 3, true },
    { PLAYER_ANIMATION_ATTACK_GROUND, "STAB.BIN", 7, 48, 48, 96, 24, 3, false },
    { PLAYER_ANIMATION_ATTACK_AIR, "SPIN.BIN", 6, 48, 48, 48, 0, 3, false },
    { PLAYER_ANIMATION_HURT, "HURT.BIN", 4, 48, 48, 48, 0, 4, false },
    { PLAYER_ANIMATION_DEAD, "DEATH.BIN", 10, 48, 48, 48, 0, 3, false }
};

static const player_character_definition g_sam =
{
    "SAM",
    "SAM",
    g_animations,
    sizeof(g_animations) / sizeof(g_animations[0]),
    SAM_MAX_SPEED,
    SAM_GROUND_ACCELERATION,
    SAM_AIR_ACCELERATION,
    SAM_FRICTION,
    48,
    PLAYER_ANIMATION_SLIDE,
    PLAYER_ANIMATION_ATTACK_GROUND,
    PLAYER_ANIMATION_ATTACK_AIR,
    PLAYER_ATTACK_MELEE_FRONT,
    PLAYER_ATTACK_MELEE_SPIN,
    SAM_ATTACK_DAMAGE,
    SAM_MELEE_BOX_LEFT,
    SAM_MELEE_BOX_TOP,
    SAM_MELEE_BOX_RIGHT,
    SAM_MELEE_BOX_BOTTOM,
    SAM_GROUNDED_ACTIVE_FIRST_FRAME,
    SAM_GROUNDED_ACTIVE_LAST_FRAME,
    SAM_AERIAL_ACTIVE_FIRST_FRAME,
    SAM_AERIAL_ACTIVE_LAST_FRAME,
    SAM_SPIN_RADIUS
};

const player_character_definition *player_sam_definition(void)
{
    return &g_sam;
}
