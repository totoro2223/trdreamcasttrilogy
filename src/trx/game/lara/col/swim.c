#include <trx/config.h>
#include <trx/game/gun/common.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>
#include <trx/game/sound.h>
#include <trx/version.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
    #include <trx/game/camera.h>
#endif

#define M_HEIGHT_SURF 700
#define M_DEFLECT_PITCH (g_TRVersion >= 3 ? 45 * DEG_1 : 35 * DEG_1)

static bool M_TestWaterStepOut(ITEM *const item, const COLL_INFO *const coll)
{
    if (coll->coll_type == COLL_FRONT || coll->side_mid.type == HT_BIG_SLOPE
        || coll->side_mid.type == HT_DIAGONAL || coll->side_mid.floor >= 0) {
        return false;
    }

    if (coll->side_mid.floor < -STEP_L / 2) {
        item->current_anim_state = LS(LS_WATER_OUT);
        item->goal_anim_state = LS(LS_STOP);
        Item_SwitchToAnim(item, LA(LA_ONWATER_TO_WADE), 0);
    } else if (item->goal_anim_state == LS(LS_SURF_LEFT)) {
        item->goal_anim_state = LS(LS_STEP_LEFT);
    } else if (item->goal_anim_state == LS(LS_SURF_RIGHT)) {
        item->goal_anim_state = LS(LS_STEP_RIGHT);
    } else {
        item->current_anim_state = LS(LS_WADE);
        item->goal_anim_state = LS(LS_WADE);
        Item_SwitchToAnim(item, LA(LA_WADE), 0);
    }

    item->pos.y += coll->side_front.floor + M_HEIGHT_SURF - 5;
    Lara_UpdateRoomToHeight(-LARA_HEIGHT / 2);
    item->gravity = false;
    item->rot.x = 0;
    item->rot.z = 0;
    item->speed = 0;
    item->fall_speed = 0;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->water_status = LWS_WADE;
    return true;
}

static bool M_TestWaterClimbOut(ITEM *const item, const COLL_INFO *const coll)
{
    const int32_t coll_hdif =
        ABS(coll->side_left2.floor - coll->side_right2.floor);
    if (coll->coll_type != COLL_FRONT || !g_Input.action
        || coll_hdif >= SLOPE_DIF) {
        return false;
    }

    if (coll->side_front.ceiling > 0
        || coll->side_mid.ceiling > -STEPUP_HEIGHT) {
        return false;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Config.gameplay.fix_water_exit) {
        if (coll->side_front.type == HT_BIG_SLOPE) {
            return false;
        }
    } else if (item->rot.y != lara->move_angle) {
        return false;
    }

    if (lara->gun_status != LGS_ARMLESS
        && (lara->gun_status != LGS_READY
            || !Gun_IsFlareType(lara->gun_type))) {
        return false;
    }

    const int32_t lara_hdif = coll->side_front.floor + M_HEIGHT_SURF;
    if (lara_hdif <= -STEP_L * 2 || lara_hdif > M_HEIGHT_SURF - STEPUP_HEIGHT) {
        return false;
    }

    const DIRECTION dir = Math_GetDirectionCone(item->rot.y, LARA_HANG_ANGLE);
    if (dir == DIR_UNKNOWN) {
        return false;
    }

    item->pos.y += lara_hdif - 5;
    Lara_UpdateRoomToHeight(-LARA_HEIGHT / 2);

    switch (dir) {
    case DIR_NORTH:
        item->pos.z = ROUND_TO_SECTOR(item->pos.z) + WALL_L + LARA_RADIUS;
        break;
    case DIR_EAST:
        item->pos.x = ROUND_TO_SECTOR(item->pos.x) + WALL_L + LARA_RADIUS;
        break;
    case DIR_SOUTH:
        item->pos.z = ROUND_TO_SECTOR(item->pos.z) - LARA_RADIUS;
        break;
    case DIR_WEST:
        item->pos.x = ROUND_TO_SECTOR(item->pos.x) - LARA_RADIUS;
        break;
    case DIR_UNKNOWN:
        return false;
    }

    if (lara_hdif < -STEP_L / 2) {
        Item_SwitchToAnim(item, LA(LA_ONWATER_TO_STAND_HIGH), 0);
    } else if (lara_hdif < STEP_L / 2) {
        Item_SwitchToAnim(item, LA(LA_ONWATER_TO_STAND_MEDIUM), 0);
    } else {
        Item_SwitchToAnim(item, LA(LA_ONWATER_TO_WADE_LOW), 0);
    }

    item->current_anim_state = LS(LS_WATER_OUT);
    item->goal_anim_state = LS(LS_STOP);
    item->rot.y = Math_DirectionToAngle(dir);
    item->rot.x = 0;
    item->rot.z = 0;
    item->gravity = false;
    item->speed = 0;
    item->fall_speed = 0;
    lara->gun_status = LGS_HANDS_BUSY;
    lara->water_status = LWS_ABOVE_WATER;
    return true;
}

static void M_TestWaterDepth(ITEM *const item, const COLL_INFO *const coll)
{
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    const int32_t water_depth = Lara_GetWaterDepth(item->pos, room_num);

    if (g_Config.gameplay.fix_water_exit && water_depth == NO_HEIGHT) {
        item->pos = coll->old_pos;
        item->fall_speed = 0;
        return;
    }

    if (water_depth == NO_HEIGHT || water_depth > STEP_L * 2) {
        return;
    }

    Item_SwitchToAnim(item, LA(LA_UNDERWATER_TO_STAND), 0);
    item->current_anim_state = LS(LS_WATER_OUT);
    item->goal_anim_state = LS(LS_STOP);
    item->rot.x = 0;
    item->rot.z = 0;
    item->gravity = false;
    item->speed = 0;
    item->fall_speed = 0;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->water_status = LWS_WADE;
    item->pos.y = Room_GetHeight(sector, item->pos);
}

static void M_CommonSurface(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    coll->facing = lara->move_angle;

    int32_t obj_height = M_HEIGHT_SURF;
    if (g_Config.gameplay.enable_wading) {
        obj_height += 100;
    }
    XYZ_32 coll_pos = item->pos;
    coll_pos.y += M_HEIGHT_SURF;
    Collide_GetCollisionInfo(coll, coll_pos, item->room_num, obj_height);

    Lara_Col_Shift(coll);

    if (coll->coll_type == COLL_LEFT) {
        item->rot.y += 5 * DEG_1;
    } else if (coll->coll_type == COLL_RIGHT) {
        item->rot.y -= 5 * DEG_1;
    } else if (
        coll->coll_type != COLL_NONE
        || (coll->side_mid.floor < 0
            && (coll->side_mid.type == HT_BIG_SLOPE
                || coll->side_mid.type == HT_DIAGONAL))) {
        item->fall_speed = 0;
        item->pos = coll->old_pos;
    }

    const int32_t water_height = Room_GetWaterHeight(item->pos, item->room_num);
    if (water_height - item->pos.y <= -100) {
        item->current_anim_state = LS(LS_DIVE);
        item->goal_anim_state = LS(LS_SWIM);
        Item_SwitchToAnim(item, LA(LA_ONWATER_DIVE), 0);
        item->rot.x = -45 * DEG_1;
        item->fall_speed = 80;
        lara->water_status = LWS_UNDERWATER;
        return;
    }

    if (g_Config.gameplay.enable_wading) {
        M_TestWaterStepOut(item, coll);
    } else {
        M_TestWaterClimbOut(item, coll);
    }
}

#if defined(__DREAMCAST__)
static void M_SUInfo(ITEM *const item, COLL_INFO *const coll, const int32_t height)
{
    XYZ_32 coll_pos = item->pos;
    coll_pos.y += M_HEIGHT_SURF;
    Collide_GetCollisionInfo(coll, coll_pos, item->room_num, height);
}

static int32_t M_SUWater(const ITEM *const item)
{
    return Room_GetWaterHeight(item->pos, item->room_num);
}

static int32_t M_SUStepOut(ITEM *const item, COLL_INFO *const coll)
{
    return M_TestWaterStepOut(item, coll) ? 1 : 0;
}

static int32_t M_SUClimbOut(ITEM *const item, COLL_INFO *const coll)
{
    return M_TestWaterClimbOut(item, coll) ? 1 : 0;
}
#endif

static void M_ForwardSurfaceC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_neg = -STEPUP_HEIGHT;
    M_CommonSurface(item, coll);
    if (g_Config.gameplay.enable_wading) {
        M_TestWaterClimbOut(item, coll);
    }
}

#if defined(__DREAMCAST__)
_Static_assert(HT_BIG_SLOPE == 2 && HT_DIAGONAL == 3 && M_HEIGHT_SURF == 700 && offsetof(COLL_INFO, side_mid.type) == 8, "dc_lara_col_surf");
// In assembly (creature_sh4.S, dc_lara_col_surf). TRX_DC_ASMOFF6 bit 2 turns
// it off.
extern void dc_lara_col_surf(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_ForwardSurface(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2u) != 0) {
        M_ForwardSurfaceC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = true;
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[30] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&item->rot.y,
        (uint32_t)&lara->move_angle,
        (uint32_t)&coll->bad_neg,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_SURF_BACK),
        (uint32_t)(int32_t)LS(LS_SURF_LEFT),
        (uint32_t)(int32_t)LS(LS_SURF_RIGHT),
        (uint32_t)&coll->facing,
        (uint32_t)&g_Config.gameplay.enable_wading,
        (uint32_t)M_SUInfo,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&coll->coll_type,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->pos,
        (uint32_t)&coll->old_pos,
        (uint32_t)M_SUWater,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ONWATER_DIVE),
        (uint32_t)&item->rot.x,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_UNDERWATER,
        (uint32_t)M_SUStepOut,
        (uint32_t)M_SUClimbOut,
    };
    dc_lara_col_surf(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        static COLL_INFO coll1;
        static CAMERA_INFO camera1;
        item1 = *item;
        lara1 = *lara;
        coll1 = *coll;
        camera1 = g_Camera;
        *item = item0;
        *lara = lara0;
        *coll = coll0;
        g_Camera = camera0;
        M_ForwardSurfaceC(item, coll);
        const int32_t diff =
            (memcmp(&item1, item, sizeof(ITEM)) != 0 ? 1 : 0)
            | (memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0 ? 2 : 0)
            | (memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0 ? 4 : 0)
            | (memcmp(&camera1, &g_Camera, sizeof(CAMERA_INFO)) != 0 ? 8 : 0);
        if (diff != 0 && bad++ < 6) {
            int32_t at = -1;
            for (int32_t i = 0; at < 0 && i < (int32_t)sizeof(ITEM); i++) {
                if (((const uint8_t *)&item1)[i] != ((const uint8_t *)item)[i]) {
                    at = i;
                }
            }
            LOG_WARNING(
                "[colsurffwd-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colsurffwd-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ForwardSurface M_ForwardSurfaceC
#endif

static void M_SideBackSurfaceC(ITEM *const item, COLL_INFO *const coll)
{
    int32_t angle = 0;
    switch (LS_U(item->current_anim_state)) {
    case LS_SURF_BACK:
        angle = -DEG_180;
        break;
    case LS_SURF_LEFT:
        angle = -DEG_90;
        break;
    case LS_SURF_RIGHT:
        angle = DEG_90;
        break;
    default:
        break;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y + angle;
    M_CommonSurface(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_surf). TRX_DC_ASMOFF6 bit 2 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_SideBackSurface(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2u) != 0) {
        M_SideBackSurfaceC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = true;
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[30] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&item->rot.y,
        (uint32_t)&lara->move_angle,
        (uint32_t)&coll->bad_neg,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_SURF_BACK),
        (uint32_t)(int32_t)LS(LS_SURF_LEFT),
        (uint32_t)(int32_t)LS(LS_SURF_RIGHT),
        (uint32_t)&coll->facing,
        (uint32_t)&g_Config.gameplay.enable_wading,
        (uint32_t)M_SUInfo,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&coll->coll_type,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->pos,
        (uint32_t)&coll->old_pos,
        (uint32_t)M_SUWater,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ONWATER_DIVE),
        (uint32_t)&item->rot.x,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_UNDERWATER,
        (uint32_t)M_SUStepOut,
        (uint32_t)M_SUClimbOut,
    };
    dc_lara_col_surf(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        static COLL_INFO coll1;
        static CAMERA_INFO camera1;
        item1 = *item;
        lara1 = *lara;
        coll1 = *coll;
        camera1 = g_Camera;
        *item = item0;
        *lara = lara0;
        *coll = coll0;
        g_Camera = camera0;
        M_SideBackSurfaceC(item, coll);
        const int32_t diff =
            (memcmp(&item1, item, sizeof(ITEM)) != 0 ? 1 : 0)
            | (memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0 ? 2 : 0)
            | (memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0 ? 4 : 0)
            | (memcmp(&camera1, &g_Camera, sizeof(CAMERA_INFO)) != 0 ? 8 : 0);
        if (diff != 0 && bad++ < 6) {
            int32_t at = -1;
            for (int32_t i = 0; at < 0 && i < (int32_t)sizeof(ITEM); i++) {
                if (((const uint8_t *)&item1)[i] != ((const uint8_t *)item)[i]) {
                    at = i;
                }
            }
            LOG_WARNING(
                "[colsurfside-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colsurfside-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SideBackSurface M_SideBackSurfaceC
#endif

#if defined(__DREAMCAST__)
static void M_CSInfo(ITEM *const item, COLL_INFO *const coll, const int32_t height)
{
    XYZ_32 coll_pos = item->pos;
    coll_pos.y += height / 2;
    Collide_GetCollisionInfo(coll, coll_pos, item->room_num, height);
}
#endif

static void M_SwimC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->rot.x < -DEG_90 || item->rot.x > DEG_90) {
        lara->move_angle = item->rot.y + DEG_180;
    } else {
        lara->move_angle = item->rot.y;
    }

    coll->facing = lara->move_angle;

    int32_t height;
    if (g_Config.gameplay.enable_wading) {
        height = (LARA_HEIGHT * Math_Sin(item->rot.x)) >> W2V_SHIFT;
        if (height < 0) {
            height = -height;
        }
        CLAMPL(height, 200);
        coll->bad_neg = -height;
    } else {
        height = LARA_HEIGHT_UW;
    }

    XYZ_32 coll_pos = item->pos;
    coll_pos.y += height / 2;
    Collide_GetCollisionInfo(coll, coll_pos, item->room_num, height);
    Lara_Col_Shift(coll);

    switch (coll->coll_type) {
    case COLL_FRONT:
        if (item->rot.x > M_DEFLECT_PITCH) {
            item->rot.x += LARA_UW_WALL_DEFLECT;
        } else if (item->rot.x < -M_DEFLECT_PITCH) {
            item->rot.x -= LARA_UW_WALL_DEFLECT;
        } else {
            item->fall_speed = 0;
        }
        break;

    case COLL_TOP:
        if (item->rot.x >= -45 * DEG_1) {
            item->rot.x -= LARA_UW_WALL_DEFLECT;
        }
        break;

    case COLL_TOP_FRONT:
        item->fall_speed = 0;
        break;

    case COLL_LEFT:
        item->rot.y += 5 * DEG_1;
        break;

    case COLL_RIGHT:
        item->rot.y -= 5 * DEG_1;
        break;

    case COLL_CLAMP:
        item->pos = coll->old_pos;
        item->fall_speed = 0;
        return;
    }

    if (coll->side_mid.floor < 0) {
        item->rot.x += LARA_UW_WALL_DEFLECT;
        Lara_Col_AlignToFloor(item, coll);
    }

    if (g_Config.gameplay.enable_wading && lara->water_status != LWS_CHEAT
        && !lara->extra_anim) {
        M_TestWaterDepth(item, coll);
    }
}

#if defined(__DREAMCAST__)
_Static_assert(COLL_FRONT == 1 && COLL_LEFT == 2 && COLL_RIGHT == 4 && COLL_TOP == 8 && COLL_TOP_FRONT == 16 && COLL_CLAMP == 32 && W2V_SHIFT == 14, "dc_lara_col_swim");
// In assembly (creature_sh4.S, dc_lara_col_swim). TRX_DC_ASMOFF6 bit 1 turns
// it off.
extern void dc_lara_col_swim(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Swim(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 1u) != 0) {
        M_SwimC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = true;
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[22] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&item->rot.x,
        (uint32_t)&item->rot.y,
        (uint32_t)&lara->move_angle,
        (uint32_t)&coll->facing,
        (uint32_t)&g_Config.gameplay.enable_wading,
        (uint32_t)Math_Sin,
        (uint32_t)LARA_HEIGHT,
        (uint32_t)M_CSInfo,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&coll->coll_type,
        (uint32_t)M_DEFLECT_PITCH,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->pos,
        (uint32_t)&coll->old_pos,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_CHEAT,
        (uint32_t)&lara->extra_anim,
        (uint32_t)M_TestWaterDepth,
        (uint32_t)&coll->bad_neg,
    };
    dc_lara_col_swim(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        static COLL_INFO coll1;
        static CAMERA_INFO camera1;
        item1 = *item;
        lara1 = *lara;
        coll1 = *coll;
        camera1 = g_Camera;
        *item = item0;
        *lara = lara0;
        *coll = coll0;
        g_Camera = camera0;
        M_SwimC(item, coll);
        const int32_t diff =
            (memcmp(&item1, item, sizeof(ITEM)) != 0 ? 1 : 0)
            | (memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0 ? 2 : 0)
            | (memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0 ? 4 : 0)
            | (memcmp(&camera1, &g_Camera, sizeof(CAMERA_INFO)) != 0 ? 8 : 0);
        if (diff != 0 && bad++ < 6) {
            int32_t at = -1;
            for (int32_t i = 0; at < 0 && i < (int32_t)sizeof(ITEM); i++) {
                if (((const uint8_t *)&item1)[i] != ((const uint8_t *)item)[i]) {
                    at = i;
                }
            }
            LOG_WARNING(
                "[colswim-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colswim-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Swim M_SwimC
#endif

static void M_UWDeathC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->air = -1;
    lara->gun_status = LGS_HANDS_BUSY;
    item->hit_points = -1;
    const int32_t water_height = Room_GetWaterHeight(item->pos, item->room_num);
    if (water_height != NO_HEIGHT && water_height < item->pos.y - 100) {
        item->pos.y -= 5;
    }
    M_Swim(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_death). TRX_DC_ASMOFF6 bit 1024 turns
// it off.
extern void dc_lara_col_death(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_UWDeath(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 1024u) != 0) {
        M_UWDeathC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = true;
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[25] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)(LARA_RADIUS * 4),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&item->hit_points,
        (uint32_t)&lara->air,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_SPIKE_DEATH),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)M_SUWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)M_Swim,
    };
    dc_lara_col_death(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        static COLL_INFO coll1;
        static CAMERA_INFO camera1;
        item1 = *item;
        lara1 = *lara;
        coll1 = *coll;
        camera1 = g_Camera;
        *item = item0;
        *lara = lara0;
        *coll = coll0;
        g_Camera = camera0;
        M_UWDeathC(item, coll);
        const int32_t diff =
            (memcmp(&item1, item, sizeof(ITEM)) != 0 ? 1 : 0)
            | (memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0 ? 2 : 0)
            | (memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0 ? 4 : 0)
            | (memcmp(&camera1, &g_Camera, sizeof(CAMERA_INFO)) != 0 ? 8 : 0);
        if (diff != 0 && bad++ < 6) {
            int32_t at = -1;
            for (int32_t i = 0; at < 0 && i < (int32_t)sizeof(ITEM); i++) {
                if (((const uint8_t *)&item1)[i] != ((const uint8_t *)item)[i]) {
                    at = i;
                }
            }
            LOG_WARNING(
                "[coluwdeath-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[coluwdeath-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UWDeath M_UWDeathC
#endif

// clang-format off
REGISTER_LARA_COL(LS_SURF_SWIM,  M_ForwardSurface)
REGISTER_LARA_COL(LS_SURF_TREAD, M_SideBackSurface)
REGISTER_LARA_COL(LS_SURF_BACK,  M_SideBackSurface)
REGISTER_LARA_COL(LS_SURF_LEFT,  M_SideBackSurface)
REGISTER_LARA_COL(LS_SURF_RIGHT, M_SideBackSurface)
REGISTER_LARA_COL(LS_SWIM,       M_Swim)
REGISTER_LARA_COL(LS_TREAD,      M_Swim)
REGISTER_LARA_COL(LS_GLIDE,      M_Swim)
REGISTER_LARA_COL(LS_DIVE,       M_Swim)
REGISTER_LARA_COL(LS_WATER_ROLL, M_Swim)
REGISTER_LARA_COL(LS_UW_DEATH,   M_UWDeath)
// clang-format on
