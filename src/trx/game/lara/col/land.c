#include <trx/core/log.h>
#include <string.h>
#include <stddef.h>
#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/demo.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>
#include <trx/game/sound.h>
#include <trx/version.h>

#if defined(__DREAMCAST__)
    // With Leg IK a walked step is taken by the feet and a body eased up or
    // down (lara/draw.c), not by its animation.
    #define M_STEP_ANIMS (!g_Config.rendering.dc_leg_ik)
#else
    #define M_STEP_ANIMS true
#endif

#define M_LF_WALK_STEP_L_START 0
#define M_LF_WALK_STEP_L_NEAR_END 5
#define M_LF_WALK_STEP_L_END 6
#define M_LF_WALK_STEP_R_START 7
#define M_LF_WALK_STEP_R_MID 22
#define M_LF_WALK_STEP_R_NEAR_END 23
#define M_LF_WALK_STEP_R_END 25
#define M_LF_WALK_STEP_L_2_START 26
#define M_LF_WALK_STEP_L_2_END 35
#define M_LF_WALK_BACK_R_START 26
#define M_LF_WALK_BACK_R_END 55

#define M_LF_RUN_L_START 0
#define M_LF_RUN_L_HEEL_GROUND 3
#define M_LF_RUN_L_END 9
#define M_LF_RUN_R_START 10
#define M_LF_RUN_R_FOOT_GROUND 14
#define M_LF_RUN_R_END 21

#define M_LF_WADE_L_START 0
#define M_LF_WADE_L_END 9
#define M_LF_WADE_R_START 10
#define M_LF_WADE_R_END 21
#define M_LF_WADE_STEP_L_START 3
#define M_LF_WADE_STEP_L_END 14

#define M_LF_SPRINT_STEP_L_START 4
#define M_LF_SPRINT_STEP_L_END 13

#define M_CONTROLLED_DROP_MIN_HEIGHT (LARA_HEIGHT + (STEP_L * 3) / 4) // 954
#define M_SWAMP_SINK_RATE 2

static int16_t m_OldSlideAngle = 1;

static bool M_TestWall(
    const ITEM *const item, const int32_t front, const int32_t right,
    const int32_t down)
{
    XYZ_32 pos = item->pos;
    pos.y += down;

    const DIRECTION dir = Math_GetDirection(item->rot.y);
    switch (dir) {
    case DIR_NORTH:
        pos.x -= right;
        break;
    case DIR_EAST:
        pos.z -= right;
        break;
    case DIR_SOUTH:
        pos.x += right;
        break;
    case DIR_WEST:
        pos.z += right;
        break;
    default:
        break;
    }

    int16_t room_num = item->room_num;
    Room_GetSector(pos, &room_num);

    switch (dir) {
    case DIR_NORTH:
        pos.z += front;
        break;
    case DIR_EAST:
        pos.x += front;
        break;
    case DIR_SOUTH:
        pos.z -= front;
        break;
    case DIR_WEST:
        pos.x -= front;
        break;
    default:
        break;
    }

    const SECTOR *const sector = Room_GetSector(pos, &room_num);
    const int32_t height = Room_GetHeight(sector, pos);
    const int32_t ceiling = Room_GetCeiling(sector, pos);
    if (height != NO_HEIGHT && height - pos.y > 0 && ceiling - pos.y < 0) {
        return false;
    }
    return true;
}

static bool M_CanControlDrop(
    const ITEM *const item, const COLL_INFO *const coll)
{
    const LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!g_Input.action || lara->gun_status != LGS_ARMLESS
        || !g_Config.gameplay.enable_controlled_drops
        || coll->side_mid.floor < M_CONTROLLED_DROP_MIN_HEIGHT) {
        return false;
    }

    COLL_INFO old_coll = {
        .facing = lara->move_angle,
        .bad_pos = NO_BAD_POS,
        .bad_neg = -STEPUP_HEIGHT,
        .slopes_are_pits = 1,
        .slopes_are_walls = 1,
        .radius = LARA_RADIUS,
    };
    Collide_GetCollisionInfo(
        &old_coll, coll->old_pos, item->room_num, LARA_HEIGHT);

    if (old_coll.side_mid.floor != 0) {
        return false;
    }

    if (old_coll.side_left2.floor == 0 || old_coll.side_right2.floor == 0) {
        return false;
    }

    const DIRECTION dir =
        Math_GetDirectionCone(item->rot.y + DEG_180, LARA_HANG_ANGLE);
    if (dir == DIR_UNKNOWN) {
        return false;
    }

    switch (old_coll.quadrant) {
    case DIR_NORTH:
    case DIR_SOUTH:
        return ABS(old_coll.tilt.x) < MAX_SLOPE;
    case DIR_EAST:
    case DIR_WEST:
        return ABS(old_coll.tilt.z) < MAX_SLOPE;
    default:
        return false;
    }
}

static bool M_DeflectEdge(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();

    switch (coll->coll_type) {
    case COLL_FRONT:
    case COLL_TOP_FRONT:
        Lara_Col_Shift(coll);
        item->goal_anim_state = LS(LS_STOP);
        if (g_TRVersion < 4) {
            item->current_anim_state = LS(LS_STOP);
        }
        item->gravity = false;
        item->speed = 0;
        return true;

    case COLL_LEFT:
        Lara_Col_Shift(coll);
        item->rot.y += LARA_DEFLECT_ANGLE;
        return false;

    case COLL_RIGHT:
        Lara_Col_Shift(coll);
        item->rot.y -= LARA_DEFLECT_ANGLE;
        return false;

    default:
        return false;
    }
}

static void M_CollideStop(ITEM *const item, const COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->sprinting = false;
    lara->crouching = false;

    if (g_Config.gameplay.enable_smooth_wall_deflect) {
        switch (LS_U(coll->old_anim_state)) {
        case LS_STOP:
        case LS_TURN_RIGHT:
        case LS_TURN_LEFT:
        case LS_FAST_TURN:
            item->current_anim_state = coll->old_anim_state;
            item->anim_num = coll->old_anim_num;
            item->frame_num = coll->old_frame_num;
            if (g_Input.left) {
                item->goal_anim_state = LS(LS_TURN_LEFT);
            } else if (g_Input.right) {
                item->goal_anim_state = LS(LS_TURN_RIGHT);
            } else {
                item->goal_anim_state = LS(LS_STOP);
            }
            Lara_Animate(item);
            return;

        default:
            break;
        }
    }

    Item_SwitchToAnim(item, LA(LA_STAND_STILL), 0);
}

static bool M_IsQWOPState(const ITEM *const item)
{
    return item->current_anim_state == LS(LS_RUN)
        && (item->gravity || item->fall_speed != 0);
}

static void M_DefaultC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = STEPUP_HEIGHT;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    coll->slopes_are_pits = 1;
    coll->slopes_are_walls = 1;
    Lara_Col_GetInfo(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern void dc_lara_col_default(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Default(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_DefaultC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_DefaultC(item, coll);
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
                "[coldefault-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[coldefault-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Default M_DefaultC
#endif

static void M_PickupC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    if (Item_TestAnimEqual(item, LA(LA_CRAWL_PICKUP))) {
        Lara_Col_CrawlTilt(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Pickup(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_PickupC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_PickupC(item, coll);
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
                "[colpickup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colpickup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Pickup M_PickupC
#endif

static void M_FlarePickupC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    if (coll->side_mid.floor <= STEPUP_HEIGHT
        && Item_TestAnimEqual(item, LA(LA_FLARE_PICKUP))) {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_FlarePickup(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_FlarePickupC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        2,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_FlarePickupC(item, coll);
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
                "[colflare-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colflare-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FlarePickup M_FlarePickupC
#endif

static void M_PullUpC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    // The PS1 release has no extra step at the end of the 2-click vault, and
    // its demos depend on the timing without it.
    if (Item_TestAnimEqual(item, LA(LA_CLIMB_2CLICK))
        && Item_TestFrameEqual(item, -1) && !Demo_UsesPS1Rules()) {
        Lara_UpdateRoomToHeight(-WALL_L);
        Lara_Animate(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PullUp(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_PullUpC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        3,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_PullUpC(item, coll);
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
                "[colpullup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colpullup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PullUp M_PullUpC
#endif

static void M_WalkC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    item->fall_speed = 0;
    coll->lava_is_pit = 1;
    M_Default(item, coll);

    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestVault(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        if (Item_TestAnimEqual(item, LA(LA_WALK_FORWARD))
            && Item_TestFrameRange(
                item, M_LF_WALK_STEP_R_START, M_LF_WALK_STEP_R_END)) {
            Item_SwitchToAnim(item, LA(LA_WALK_STOP_RIGHT), 0);
        } else if (
            Item_TestAnimEqual(item, LA(LA_WALK_FORWARD))
            && (Item_TestFrameRange(
                    item, M_LF_WALK_STEP_L_START, M_LF_WALK_STEP_L_END)
                || Item_TestFrameRange(
                    item, M_LF_WALK_STEP_L_2_START, M_LF_WALK_STEP_L_2_END))) {
            Item_SwitchToAnim(item, LA(LA_WALK_STOP_LEFT), 0);
        } else {
            M_CollideStop(item, coll);
        }
    }

    if (Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (coll->side_mid.floor > STEP_L / 2) {
        if (g_Config.gameplay.fix_step_glitch
            && (coll->side_front.floor == NO_HEIGHT
                || coll->side_front.floor < STEP_L / 2)) {
            coll->side_mid.floor = 0;
        } else if (!M_STEP_ANIMS) {
        } else if (
            Item_TestAnimEqual(item, LA(LA_WALK_FORWARD))
            && Item_TestFrameRange(
                item, M_LF_WALK_STEP_L_END, M_LF_WALK_STEP_R_NEAR_END)) {
            Item_SwitchToAnim(item, LA(LA_WALK_DOWN_LEFT), 0);
        } else {
            Item_SwitchToAnim(item, LA(LA_WALK_DOWN_RIGHT), 0);
        }
    }

    if (coll->side_mid.floor >= -STEPUP_HEIGHT
        && coll->side_mid.floor < -STEP_L / 2) {
        if (g_Config.gameplay.fix_step_glitch
            && (coll->side_front.floor < -STEPUP_HEIGHT
                || coll->side_front.floor >= STEP_L / 2)) {
            coll->side_mid.floor = 0;
        } else if (!M_STEP_ANIMS) {
        } else if (
            Item_TestAnimEqual(item, LA(LA_WALK_FORWARD))
            && Item_TestFrameRange(
                item, M_LF_WALK_STEP_L_NEAR_END, M_LF_WALK_STEP_R_MID)) {
            Item_SwitchToAnim(item, LA(LA_WALK_UP_STEP_LEFT), 0);
        } else {
            Item_SwitchToAnim(item, LA(LA_WALK_UP_STEP_RIGHT), 0);
        }
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_walk). TRX_DC_ASMOFF4 bit
// 16777216 turns it off.
extern uint32_t g_DC_AsmOff4;
extern void dc_lara_col_walk(const uint32_t *c);

static int32_t M_CWDeflect(ITEM *const item, COLL_INFO *const coll)
{
    return M_DeflectEdge(item, coll) ? 1 : 0;
}

static void M_Walk(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 16777216) != 0) {
        M_WalkC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[29] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestVault,
        (uint32_t)M_CWDeflect,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_WALK_FORWARD),
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_WALK_STOP_RIGHT),
        (uint32_t)(int32_t)LA(LA_WALK_STOP_LEFT),
        (uint32_t)M_CollideStop,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
        (uint32_t)NO_HEIGHT,
        M_STEP_ANIMS ? 1u : 0u,
        (uint32_t)(int32_t)LA(LA_WALK_DOWN_LEFT),
        (uint32_t)(int32_t)LA(LA_WALK_DOWN_RIGHT),
        (uint32_t)(int32_t)LA(LA_WALK_UP_STEP_LEFT),
        (uint32_t)(int32_t)LA(LA_WALK_UP_STEP_RIGHT),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)Lara_Col_AlignToFloor,
    };
    dc_lara_col_walk(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_WalkC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colwalk-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 300 == 0) {
        LOG_WARNING(
            "[colwalk-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Walk M_WalkC
#endif

static void M_WalkBackC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y + DEG_180;
    item->gravity = false;
    item->fall_speed = 0;
    if (lara->water_status == LWS_WADE
        || Lara_Interact_HasActiveType(LARA_INTERACT_PICKUP)) {
        coll->bad_pos = NO_BAD_POS;
    } else {
        coll->bad_pos = STEPUP_HEIGHT;
    }
    coll->slopes_are_pits = 1;
    coll->slopes_are_walls = 1;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    coll->lava_is_pit = 1;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        M_CollideStop(item, coll);
    }

    if (g_Config.gameplay.fix_descending_glitch
        && Lara_Col_Fallen(item, coll)) {
        return;
    }

    const ROOM *const room = Room_Get(item->room_num);
    const bool stepping_down = coll->side_mid.floor > STEP_L / 2
        && coll->side_mid.floor < STEPUP_HEIGHT && !room->flags.swamp;
    if (stepping_down && M_STEP_ANIMS) {
        if (Item_TestFrameRange(
                item, M_LF_WALK_BACK_R_START, M_LF_WALK_BACK_R_END)) {
            Item_SwitchToAnim(item, LA(LA_WALK_DOWN_BACK_RIGHT), 0);
        } else {
            Item_SwitchToAnim(item, LA(LA_WALK_DOWN_BACK_LEFT), 0);
        }
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor >= 0 && room->flags.swamp) {
        item->pos.y += M_SWAMP_SINK_RATE;
    } else if (
        lara->water_status == LWS_WADE && coll->side_mid.floor >= 50
        && !stepping_down) {
        item->pos.y += 50;
    } else {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_walk_back). TRX_DC_ASMOFF4 bit
// 1073741824 turns it off.
extern void dc_lara_col_walk_back(const uint32_t *c);
static int32_t M_CSSwamp(const ITEM *item);

static void M_WalkBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 1073741824u) != 0) {
        M_WalkBackC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[29] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)Lara_Interact_HasActiveType,
        (uint32_t)LARA_INTERACT_PICKUP,
        (uint32_t)NO_BAD_POS,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)M_CWDeflect,
        (uint32_t)M_CollideStop,
        (uint32_t)&g_Config.gameplay.fix_descending_glitch,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)M_CSSwamp,
        M_STEP_ANIMS ? 1u : 0u,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_WALK_DOWN_BACK_RIGHT),
        (uint32_t)(int32_t)LA(LA_WALK_DOWN_BACK_LEFT),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&item->pos.y,
        (uint32_t)M_SWAMP_SINK_RATE,
        (uint32_t)Lara_Col_AlignToFloor,
    };
    dc_lara_col_walk_back(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_WalkBackC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colwback-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[colwback-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_WalkBack M_WalkBackC
#endif

static void M_SideStepC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->current_anim_state == LS(LS_STEP_RIGHT)) {
        lara->move_angle = item->rot.y + DEG_90;
    } else {
        lara->move_angle = item->rot.y - DEG_90;
    }

    item->gravity = false;
    item->fall_speed = 0;
    if (lara->water_status == LWS_WADE
        || Lara_Interact_HasActiveType(LARA_INTERACT_PICKUP)) {
        coll->bad_pos = NO_BAD_POS;
    } else {
        coll->bad_pos = STEP_L / 2;
    }
    coll->slopes_are_pits = 1;
    coll->slopes_are_walls = 1;
    coll->bad_neg = -STEP_L / 2;
    coll->bad_ceiling = 0;
    coll->lava_is_pit = 1;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        M_CollideStop(item, coll);
    }

    const ROOM *const room = Room_Get(item->room_num);
    if (g_Config.gameplay.fix_descending_glitch && !room->flags.swamp
        && Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor >= 0 && room->flags.swamp) {
        item->pos.y += M_SWAMP_SINK_RATE;
    } else {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_side, mode 0).
// TRX_DC_ASMOFF4 bit 2147483648 turns it off.
extern void dc_lara_col_side(const uint32_t *c);

static void M_SideStep(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 2147483648u) != 0) {
        M_SideStepC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[32] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STEP_RIGHT),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)Lara_Interact_HasActiveType,
        (uint32_t)LARA_INTERACT_PICKUP,
        (uint32_t)NO_BAD_POS,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)M_CWDeflect,
        (uint32_t)M_CollideStop,
        (uint32_t)&g_Config.gameplay.fix_descending_glitch,
        (uint32_t)M_CSSwamp,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&item->pos.y,
        (uint32_t)M_SWAMP_SINK_RATE,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&g_Config.gameplay.enable_back_slope_stumble,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_BACK),
        (uint32_t)(int32_t)LS(LS_FALL_BACK),
        (uint32_t)&item->goal_anim_state,
    };
    dc_lara_col_side(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_SideStepC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colside-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 50 == 0) {
        LOG_WARNING(
            "[colside-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_SideStep M_SideStepC
#endif

static void M_RunC(ITEM *const item, COLL_INFO *const coll)
{
    if (g_Config.gameplay.fix_qwop_glitch) {
        item->gravity = false;
        item->fall_speed = 0;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->slopes_are_walls = 1;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    Lara_Col_GetInfo(item, coll);

    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestVault(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        item->rot.z = 0;
        if (M_TestWall(item, STEP_L, 0, -STEP_L * 5 / 2)) {
            item->current_anim_state = LS(LS_SPLAT);
            const bool is_run_anim = Item_TestAnimEqual(item, LA(LA_RUN));
            if (is_run_anim
                && Item_TestFrameRange(
                    item, M_LF_RUN_L_START, M_LF_RUN_L_END)) {
                Item_SwitchToAnim(item, LA(LA_WALL_SMASH_LEFT), 0);
                return;
            }
            if (is_run_anim
                && Item_TestFrameRange(
                    item, M_LF_RUN_R_START, M_LF_RUN_R_END)) {
                Item_SwitchToAnim(item, LA(LA_WALL_SMASH_RIGHT), 0);
                return;
            }
        }
        M_CollideStop(item, coll);
    }

    if (Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (coll->side_mid.floor >= -STEPUP_HEIGHT
        && coll->side_mid.floor < -STEP_L / 2) {
        if (g_Config.gameplay.fix_step_glitch && !M_IsQWOPState(item)
            && (coll->side_front.floor < -STEPUP_HEIGHT
                || coll->side_front.floor >= -STEP_L / 2)) {
            coll->side_mid.floor = 0;
        } else if (M_STEP_ANIMS) {
            if (Item_TestFrameRange(
                    item, M_LF_RUN_L_HEEL_GROUND, M_LF_RUN_R_FOOT_GROUND)) {
                Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_LEFT), 0);
            } else {
                Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_RIGHT), 0);
            }
        }
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor < 50) {
        Lara_Col_AlignToFloor(item, coll);
    } else {
        item->pos.y += 50;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_run). TRX_DC_ASMOFF4 bit
// 8388608 turns it off.
extern void dc_lara_col_run(const uint32_t *c);
_Static_assert(
    offsetof(COLL_INFO, side_front.floor) == 12, "dc_lara_col_run");

static int32_t M_CRDeflect(ITEM *const item, COLL_INFO *const coll)
{
    return M_DeflectEdge(item, coll) ? 1 : 0;
}

static int32_t M_CRWall(const ITEM *const item)
{
    return M_TestWall(item, STEP_L, 0, -STEP_L * 5 / 2) ? 1 : 0;
}

static int32_t M_CRQwop(const ITEM *const item)
{
    return M_IsQWOPState(item) ? 1 : 0;
}

static void M_Run(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 8388608) != 0) {
        M_RunC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[34] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&g_Config.gameplay.fix_qwop_glitch,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)NO_BAD_POS,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestVault,
        (uint32_t)M_CRDeflect,
        (uint32_t)&item->rot.z,
        (uint32_t)M_CRWall,
        (uint32_t)(int32_t)LS(LS_SPLAT),
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_RUN),
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_WALL_SMASH_LEFT),
        (uint32_t)(int32_t)LA(LA_WALL_SMASH_RIGHT),
        (uint32_t)M_CollideStop,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
        (uint32_t)M_CRQwop,
        M_STEP_ANIMS ? 1u : 0u,
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_LEFT),
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_RIGHT),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&item->pos.y,
    };
    dc_lara_col_run(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_RunC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colrun-verify] MISMATCH item %d lara %d coll %d y %d/%d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0, item1.pos.y,
            item->pos.y);
    }
    if (++runs % 500 == 0) {
        LOG_WARNING(
            "[colrun-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Run M_RunC
#endif

static void M_StopC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    item->fall_speed = 0;
    M_Default(item, coll);

    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_Fallen(item, coll)
        || Lara_Col_TestSlide(item, coll)) {
        return;
    }

    const ROOM *const room = Room_Get(item->room_num);
    if (!room->flags.swamp && g_Config.gameplay.fix_step_glitch
        && coll->side_mid.floor > 100) {
        item->current_anim_state = LS(LS_JUMP_FORWARD);
        item->goal_anim_state = LS(LS_JUMP_FORWARD);
        Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
        item->gravity = true;
        item->fall_speed = 0;
        return;
    }

    Lara_Col_Shift(coll);
    if (room->flags.swamp && coll->side_mid.floor >= 0) {
        item->pos.y += M_SWAMP_SINK_RATE;
        CLAMPG(item->pos.y, item->floor);
    } else {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_stop). TRX_DC_ASMOFF4 bit
// 4194304 turns it off.
extern void dc_lara_col_stop(const uint32_t *c);
_Static_assert(
    offsetof(COLL_INFO, bad_pos) == 76 && offsetof(COLL_INFO, bad_neg) == 80
        && offsetof(COLL_INFO, bad_ceiling) == 84
        && offsetof(COLL_INFO, side_mid.floor) == 0,
    "dc_lara_col_stop");

static int32_t M_CSSwamp(const ITEM *const item)
{
    return Room_Get(item->room_num)->flags.swamp ? 1 : 0;
}

static void M_Stop(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 4194304) != 0) {
        M_StopC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[24] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)M_CSSwamp,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_START),
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->floor,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)M_SWAMP_SINK_RATE,
    };
    dc_lara_col_stop(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_StopC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colstop-verify] MISMATCH item %d lara %d coll %d y %d/%d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0, item1.pos.y,
            item->pos.y);
    }
    if (++runs % 500 == 0) {
        LOG_WARNING(
            "[colstop-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Stop M_StopC
#endif

static void M_FastBackC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y + DEG_180;
    item->gravity = false;
    item->fall_speed = 0;
    coll->slopes_are_pits = 1;
    coll->slopes_are_walls = !g_Config.gameplay.enable_back_slope_stumble;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll)) {
        return;
    }

    if (coll->side_mid.floor > 200) {
        Item_SwitchToAnim(item, LA(LA_FALL_BACK), 0);
        item->current_anim_state = LS(LS_FALL_BACK);
        item->goal_anim_state = LS(LS_FALL_BACK);
        item->gravity = true;
        item->fall_speed = 0;
        return;
    }

    if (g_Config.gameplay.enable_back_slope_stumble
        && Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        M_CollideStop(item, coll);
    }
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_side, mode 1).
// TRX_DC_ASMOFF4 bit 2147483648 turns it off.

static void M_FastBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 2147483648u) != 0) {
        M_FastBackC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[32] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STEP_RIGHT),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)Lara_Interact_HasActiveType,
        (uint32_t)LARA_INTERACT_PICKUP,
        (uint32_t)NO_BAD_POS,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)M_CWDeflect,
        (uint32_t)M_CollideStop,
        (uint32_t)&g_Config.gameplay.fix_descending_glitch,
        (uint32_t)M_CSSwamp,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&item->pos.y,
        (uint32_t)M_SWAMP_SINK_RATE,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&g_Config.gameplay.enable_back_slope_stumble,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_BACK),
        (uint32_t)(int32_t)LS(LS_FALL_BACK),
        (uint32_t)&item->goal_anim_state,
    };
    dc_lara_col_side(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_FastBackC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colfback-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 50 == 0) {
        LOG_WARNING(
            "[colfback-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_FastBack M_FastBackC
#endif

static void M_TurnC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    item->fall_speed = 0;
    M_Default(item, coll);

    const ROOM *const room = Room_Get(item->room_num);
    if (coll->side_mid.floor > 100 && !room->flags.swamp) {
        Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
        item->current_anim_state = LS(LS_JUMP_FORWARD);
        item->goal_anim_state = LS(LS_JUMP_FORWARD);
        item->gravity = true;
        item->fall_speed = 0;
        return;
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor < 0 || !room->flags.swamp) {
        Lara_Col_AlignToFloor(item, coll);
    } else {
        item->pos.y += M_SWAMP_SINK_RATE;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_turn). TRX_DC_ASMOFF4 bit
// 134217728 turns it off.
extern void dc_lara_col_turn(const uint32_t *c);

static void M_Turn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 134217728) != 0) {
        M_TurnC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[19] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)M_CSSwamp,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_START),
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&item->pos.y,
        (uint32_t)M_SWAMP_SINK_RATE,
    };
    dc_lara_col_turn(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_TurnC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colturn-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[colturn-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Turn M_TurnC
#endif

static void M_DeathC(ITEM *const item, COLL_INFO *const coll)
{
    if (g_TRVersion >= 2) {
        Sound_StopEffect(SFX_LARA_FALL);
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = STEPUP_HEIGHT;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    coll->radius = LARA_RADIUS * 4;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_Shift(coll);

    Lara_Col_AlignToFloor(item, coll);
    item->hit_points = -1;
    lara->air = -1;

    if (Item_TestAnimEqual(item, LA(LA_SPIKE_DEATH))
        && Item_TestFrameEqual(item, 1)) {
        item->fall_speed = 0;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_death). TRX_DC_ASMOFF6 bit 1024 turns
// it off.
extern void dc_lara_col_death(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Death(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 1024u) != 0) {
        M_DeathC(item, coll);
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
        0,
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
        0,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        0,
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
        M_DeathC(item, coll);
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
                "[coldeath-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[coldeath-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Death M_DeathC
#endif

static void M_LiftDeathC(ITEM *const item, COLL_INFO *const coll)
{
    Lara_Col_GetInfo(item, coll);
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_LiftDeath(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_LiftDeathC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        4,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_LiftDeathC(item, coll);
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
                "[colliftdeath-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colliftdeath-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_LiftDeath M_LiftDeathC
#endif

static void M_SplatC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    Lara_Col_Shift(coll);
    const int32_t shift_limit =
        g_Config.gameplay.fix_step_glitch ? STEP_L : (STEP_L - 1);
    if (ABS(coll->side_mid.floor) <= shift_limit) {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_default). TRX_DC_ASMOFF6 bit 256 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Splat(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 256u) != 0) {
        M_SplatC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)coll,
        5,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CRAWL_PICKUP),
        (uint32_t)Lara_Col_CrawlTilt,
        (uint32_t)(int32_t)LA(LA_FLARE_PICKUP),
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Demo_UsesPS1Rules,
        (uint32_t)Lara_UpdateRoomToHeight,
        (uint32_t)(-WALL_L),
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&g_Config.gameplay.fix_step_glitch,
    };
    dc_lara_col_default(c);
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
        M_SplatC(item, coll);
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
                "[colsplat-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colsplat-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Splat M_SplatC
#endif

#if defined(__DREAMCAST__)
static int32_t M_SXDrop(ITEM *const item, COLL_INFO *const coll)
{
    return M_CanControlDrop(item, coll) ? 1 : 0;
}
#endif

static void M_SlideC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    if (item->current_anim_state == LS(LS_SLIDE_BACK)) {
        lara->move_angle += DEG_180;
    }

    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEP_L * 2;
    coll->bad_ceiling = 0;
    Lara_Col_GetInfo(item, coll);

    if (Lara_Col_TestCeiling(item, coll)) {
        return;
    }

    M_DeflectEdge(item, coll);

    if (coll->side_mid.floor > 200) {
        if (item->current_anim_state == LS(LS_SLIDE)) {
            if (M_CanControlDrop(item, coll)) {
                item->current_anim_state = LS(LS_REACH);
                item->goal_anim_state = LS(LS_REACH);
                Item_SwitchToAnim(item, LA(LA_CONTROLLED_DROP), 2);
                item->speed = 2;
            } else {
                item->goal_anim_state = LS(LS_JUMP_FORWARD);
                item->current_anim_state = LS(LS_JUMP_FORWARD);
                Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
            }
        } else {
            item->goal_anim_state = LS(LS_FALL_BACK);
            item->current_anim_state = LS(LS_FALL_BACK);
            Item_SwitchToAnim(item, LA(LA_FALL_BACK), 0);
        }
        item->gravity = true;
        item->fall_speed = 0;
        Lara_StopSlidingSFX();
        return;
    }

    Lara_Col_TestSlide(item, coll);
    Lara_Col_AlignToFloor(item, coll);
    if (ABS(coll->tilt.x) <= MAX_SLOPE && ABS(coll->tilt.z) <= MAX_SLOPE) {
        item->goal_anim_state = LS(LS_STOP);
        Lara_StopSlidingSFX();
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_slide). TRX_DC_ASMOFF6 bit 2048 turns
// it off.
extern void dc_lara_col_slide(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Slide(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2048u) != 0) {
        M_SlideC(item, coll);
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
    const uint32_t c[31] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_SLIDE_BACK),
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEP_L * 2),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)M_CRDeflect,
        (uint32_t)(int32_t)LS(LS_SLIDE),
        (uint32_t)M_SXDrop,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_REACH),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_CONTROLLED_DROP),
        (uint32_t)&item->speed,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)(int32_t)LA(LA_FALL_START),
        (uint32_t)(int32_t)LS(LS_FALL_BACK),
        (uint32_t)(int32_t)LA(LA_FALL_BACK),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&coll->tilt.x,
        (uint32_t)&coll->tilt.z,
        (uint32_t)MAX_SLOPE,
        (uint32_t)(int32_t)LS(LS_STOP),
    };
    dc_lara_col_slide(c);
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
        M_SlideC(item, coll);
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
                "[colslide-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colslide-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Slide M_SlideC
#endif

static void M_RollC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    item->gravity = false;
    item->fall_speed = 0;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    coll->slopes_are_walls = 1;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (g_Config.gameplay.enable_step_roll_boost) {
        if (coll->side_mid.floor > 200) {
            item->current_anim_state = LS(LS_JUMP_FORWARD);
            item->goal_anim_state = LS(LS_JUMP_FORWARD);
            Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
            item->gravity = true;
            item->fall_speed = 0;
            return;
        }
    } else if (Lara_Col_Fallen(item, coll)) {
        return;
    }

    Lara_Col_Shift(coll);
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_roll). TRX_DC_ASMOFF6 bit 512 turns
// it off.
extern void dc_lara_col_roll(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Roll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 512u) != 0) {
        M_RollC(item, coll);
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
    const uint32_t c[24] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&g_Config.gameplay.enable_step_roll_boost,
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_START),
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)(int32_t)LS(LS_FALL_BACK),
        (uint32_t)(int32_t)LA(LA_FALL_BACK),
        (uint32_t)Lara_Col_Shift,
        (uint32_t)Lara_Col_AlignToFloor,
    };
    dc_lara_col_roll(c);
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
        M_RollC(item, coll);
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
                "[colroll-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colroll-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Roll M_RollC
#endif

static void M_RollContinueC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    item->gravity = false;
    item->fall_speed = 0;
    lara->move_angle = item->rot.y + DEG_180;
    coll->slopes_are_walls = 1;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor > 200) {
        Item_SwitchToAnim(item, LA(LA_FALL_BACK), 0);
        item->current_anim_state = LS(LS_FALL_BACK);
        item->goal_anim_state = LS(LS_FALL_BACK);
        item->gravity = true;
        item->fall_speed = 0;
    } else {
        Lara_Col_Shift(coll);
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_roll). TRX_DC_ASMOFF6 bit 512 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_RollContinue(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 512u) != 0) {
        M_RollContinueC(item, coll);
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
    const uint32_t c[24] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&g_Config.gameplay.enable_step_roll_boost,
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FALL_START),
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)(int32_t)LS(LS_FALL_BACK),
        (uint32_t)(int32_t)LA(LA_FALL_BACK),
        (uint32_t)Lara_Col_Shift,
        (uint32_t)Lara_Col_AlignToFloor,
    };
    dc_lara_col_roll(c);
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
        M_RollContinueC(item, coll);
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
                "[colrollon-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colrollon-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RollContinue M_RollContinueC
#endif

static void M_WadeC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->slopes_are_walls = 1;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestVault(item, coll)) {
        return;
    }

    const ROOM *const room = Room_Get(item->room_num);
    if (M_DeflectEdge(item, coll)) {
        item->rot.z = 0;
        if (g_Config.gameplay.fix_wade_wall_hit
            && (coll->side_front.type == HT_WALL
                || coll->side_front.type == HT_SPLIT_TRI)
            && coll->side_front.floor < -STEP_L * 5 / 2
            && coll->old_anim_state == LS(LS_WADE)
            && Item_TestAnimEqual(item, LA(LA_WADE)) && !room->flags.swamp) {
            item->current_anim_state = LS(LS_SPLAT);
            if (Item_TestFrameRange(item, M_LF_WADE_L_START, M_LF_WADE_L_END)) {
                Item_SwitchToAnim(item, LA(LA_WALL_SMASH_LEFT), 0);
                return;
            }
            if (Item_TestFrameRange(item, M_LF_WADE_R_START, M_LF_WADE_R_END)) {
                Item_SwitchToAnim(item, LA(LA_WALL_SMASH_RIGHT), 0);
                return;
            }
        }
        M_CollideStop(item, coll);
    }

    if (!room->flags.swamp && Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (coll->side_mid.floor >= -STEPUP_HEIGHT
        && coll->side_mid.floor < -STEP_L / 2 && !room->flags.swamp) {
        if (Item_TestFrameRange(
                item, M_LF_WADE_STEP_L_START, M_LF_WADE_STEP_L_END)) {
            Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_LEFT), 0);
        } else {
            Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_RIGHT), 0);
        }
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (coll->side_mid.floor >= 50 && !room->flags.swamp) {
        item->pos.y += 50;
    } else if (coll->side_mid.floor < 0 || !room->flags.swamp) {
        Lara_Col_AlignToFloor(item, coll);
    } else {
        item->pos.y += M_SWAMP_SINK_RATE;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_wade). TRX_DC_ASMOFF5 bit 2
// turns it off.
extern uint32_t g_DC_AsmOff5;
extern void dc_lara_col_wade(const uint32_t *c);
_Static_assert(
    offsetof(COLL_INFO, side_front.type) == 20
        && offsetof(COLL_INFO, old_anim_state) == 112 && HT_WALL == 0
        && HT_SPLIT_TRI == 4 && STEP_L * 5 / 2 == 640,
    "dc_lara_col_wade");

static void M_Wade(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2) != 0) {
        M_WadeC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[31] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)NO_BAD_POS,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestVault,
        (uint32_t)M_CSSwamp,
        (uint32_t)M_CWDeflect,
        (uint32_t)&item->rot.z,
        (uint32_t)&g_Config.gameplay.fix_wade_wall_hit,
        (uint32_t)(int32_t)LS(LS_WADE),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_WADE),
        (uint32_t)(int32_t)LS(LS_SPLAT),
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_WALL_SMASH_LEFT),
        (uint32_t)(int32_t)LA(LA_WALL_SMASH_RIGHT),
        (uint32_t)M_CollideStop,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_LEFT),
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_RIGHT),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&item->pos.y,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)M_SWAMP_SINK_RATE,
    };
    dc_lara_col_wade(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_WadeC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colwade-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[colwade-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Wade M_WadeC
#endif

static void M_SprintC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = 0;
    coll->slopes_are_walls = 1;

    Lara_Col_GetInfo(item, coll);
    if (Lara_Col_TestCeiling(item, coll) || Lara_Col_TestVault(item, coll)) {
        return;
    }

    if (M_DeflectEdge(item, coll)) {
        item->rot.z = 0;
        if (M_TestWall(item, STEP_L, 0, -STEP_L * 5 / 2)) {
            Item_SwitchToAnim(item, LA(LA_WALL_SMASH_LEFT), 0);
            lara->sprinting = false;
            return;
        }

        M_CollideStop(item, coll);
    }

    if (Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (!g_Config.gameplay.enable_responsive_sprint
        && coll->side_mid.floor >= -STEPUP_HEIGHT
        && coll->side_mid.floor < -STEP_L / 2) {
        if (Item_TestFrameRange(
                item, M_LF_SPRINT_STEP_L_START, M_LF_SPRINT_STEP_L_END)) {
            Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_LEFT), 0);
        } else {
            Item_SwitchToAnim(item, LA(LA_RUN_UP_STEP_RIGHT), 0);
        }
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    item->pos.y += MIN(coll->side_mid.floor, 50);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_sprint). TRX_DC_ASMOFF5 bit 8
// turns it off.
extern void dc_lara_col_sprint(const uint32_t *c);

static void M_Sprint(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 8) != 0) {
        M_SprintC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    const int16_t slide0 = m_OldSlideAngle;
    #endif
    const uint32_t c[24] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1),
        (uint32_t)NO_BAD_POS,
        (uint32_t)STEPUP_HEIGHT,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_TestCeiling,
        (uint32_t)Lara_Col_TestVault,
        (uint32_t)M_CWDeflect,
        (uint32_t)&item->rot.z,
        (uint32_t)M_CRWall,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_WALL_SMASH_LEFT),
        (uint32_t)&lara->sprinting,
        (uint32_t)M_CollideStop,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)&g_Config.gameplay.enable_responsive_sprint,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_LEFT),
        (uint32_t)(int32_t)LA(LA_RUN_UP_STEP_RIGHT),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&item->pos.y,
    };
    dc_lara_col_sprint(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    static ITEM item1;
    static LARA_INFO lara1;
    static COLL_INFO coll1;
    item1 = *item;
    lara1 = *lara;
    coll1 = *coll;
    const int16_t slide1 = m_OldSlideAngle;
    *item = item0;
    *lara = lara0;
    *coll = coll0;
    m_OldSlideAngle = slide0;
    M_SprintC(item, coll);
    if ((memcmp(&item1, item, sizeof(ITEM)) != 0
         || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
         || memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0
         || slide1 != m_OldSlideAngle)
        && bad++ < 6) {
        LOG_WARNING(
            "[colsprint-verify] MISMATCH item %d lara %d coll %d",
            memcmp(&item1, item, sizeof(ITEM)) != 0,
            memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0,
            memcmp(&coll1, coll, sizeof(COLL_INFO)) != 0);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[colsprint-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_Sprint M_SprintC
#endif

static void M_SprintRollC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    if (item->speed < 0) {
        lara->move_angle += DEG_180;
    }
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEP_L;
    coll->bad_ceiling = STEPUP_HEIGHT / 2;
    coll->slopes_are_walls = 1;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_DeflectEdgeJump(item, coll);
    if (Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (item->speed < 0) {
        lara->move_angle = item->rot.y;
    }

    if (coll->side_mid.floor <= 0 && item->fall_speed > 0) {
        switch (Lara_Col_LandedBad(item)) {
        case LANDED_OK:
            if (lara->water_status == LWS_WADE || !g_Input.forward
                || g_Input.slow) {
                item->goal_anim_state = LS(LS_STOP);
            } else {
                item->goal_anim_state = LS(LS_RUN);
            }
            break;
        case LANDED_BAD:
            item->goal_anim_state = LS(LS_DEATH);
            break;
        case LANDED_HANDLED:
            break;
        }

        item->fall_speed = 0;
        item->gravity = false;
        item->speed = 0;
        Lara_Col_AlignToFloor(item, coll);
        Lara_Animate(item);
    }

    Lara_Col_Shift(coll);
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_sprint_roll). TRX_DC_ASMOFF6 bit 4096 turns
// it off.
extern void dc_lara_col_sprint_roll(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_SprintRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 4096u) != 0) {
        M_SprintRollC(item, coll);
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
    const uint32_t c[27] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->speed,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEP_L),
        (uint32_t)(STEPUP_HEIGHT / 2),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_DeflectEdgeJump,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)&item->fall_speed,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Lara_Animate,
        (uint32_t)Lara_Col_Shift,
    };
    dc_lara_col_sprint_roll(c);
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
        M_SprintRollC(item, coll);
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
                "[colsprintroll-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colsprintroll-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SprintRoll M_SprintRollC
#endif

bool Lara_Col_Fallen(ITEM *const item, const COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (coll->side_mid.floor <= STEPUP_HEIGHT
        || lara->water_status == LWS_WADE) {
        return false;
    }
    if (M_CanControlDrop(item, coll)) {
        item->current_anim_state = LS(LS_REACH);
        item->goal_anim_state = LS(LS_REACH);
        Item_SwitchToAnim(item, LA(LA_CONTROLLED_DROP), 0);
        item->speed = 2;
    } else {
        item->current_anim_state = LS(LS_JUMP_FORWARD);
        item->goal_anim_state = LS(LS_JUMP_FORWARD);
        Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
    }
    item->gravity = true;
    item->fall_speed = 0;
    lara->sprinting = false;
    lara->crouching = false;
    return true;
}

bool Lara_Col_TestSlide(ITEM *const item, COLL_INFO *const coll)
{
    if (ABS(coll->tilt.x) <= MAX_SLOPE && ABS(coll->tilt.z) <= MAX_SLOPE) {
        return false;
    }

    const ROOM *const room = Room_Get(item->room_num);
    if (room->flags.swamp) {
        return false;
    }

    int16_t angle = 0;
    if (coll->tilt.x > MAX_SLOPE) {
        angle = -DEG_90;
    } else if (coll->tilt.x < -MAX_SLOPE) {
        angle = DEG_90;
    }

    if (coll->tilt.z > 2 && coll->tilt.z > ABS(coll->tilt.x)) {
        angle = -DEG_180;
    } else if (coll->tilt.z < -2 && -coll->tilt.z > ABS(coll->tilt.x)) {
        angle = 0;
    }

    const int16_t angle_dif = angle - item->rot.y;
    Lara_Col_Shift(coll);

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (angle_dif >= -DEG_90 && angle_dif <= DEG_90) {
        if (item->current_anim_state == LS(LS_SLIDE)
            && m_OldSlideAngle == angle) {
            lara->sprinting = false;
            lara->crouching = false;
            return true;
        }
        item->goal_anim_state = LS(LS_SLIDE);
        item->current_anim_state = LS(LS_SLIDE);
        Item_SwitchToAnim(item, LA(LA_SLIDE_FORWARD), 0);
        item->rot.y = angle;
    } else {
        if (item->current_anim_state == LS(LS_SLIDE_BACK)
            && m_OldSlideAngle == angle) {
            lara->sprinting = false;
            lara->crouching = false;
            return true;
        }
        item->goal_anim_state = LS(LS_SLIDE_BACK);
        item->current_anim_state = LS(LS_SLIDE_BACK);
        Item_SwitchToAnim(item, LA(LA_SLIDE_BACKWARD_START), 0);
        item->rot.y = angle + DEG_180;
    }

    lara->move_angle = angle;
    lara->sprinting = false;
    lara->crouching = false;
    m_OldSlideAngle = angle;
    return true;
}

bool Lara_Col_TestCeiling(ITEM *const item, const COLL_INFO *const coll)
{
    if (coll->coll_type != COLL_TOP && coll->coll_type != COLL_CLAMP) {
        return false;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->sprinting = false;
    lara->crouching = false;

    item->pos = coll->old_pos;
    item->goal_anim_state = LS(LS_STOP);
    item->current_anim_state = LS(LS_STOP);
    Item_SwitchToAnim(item, LA(LA_STAND_STILL), 0);
    item->speed = 0;
    item->gravity = false;
    item->fall_speed = 0;
    return true;
}

// clang-format off
REGISTER_LARA_COL(LS_PUSH_BLOCK,    M_Default)
REGISTER_LARA_COL(LS_PULL_BLOCK,    M_Default)
REGISTER_LARA_COL(LS_PP_READY,      M_Default)
REGISTER_LARA_COL(LS_PICKUP,        M_Pickup)
REGISTER_LARA_COL(LS_SWITCH_ON,     M_Default)
REGISTER_LARA_COL(LS_SWITCH_OFF,    M_Default)
REGISTER_LARA_COL(LS_USE_KEY,       M_Default)
REGISTER_LARA_COL(LS_USE_PUZZLE,    M_Default)
REGISTER_LARA_COL(LS_USE_MIDAS,     M_Default)
REGISTER_LARA_COL(LS_DIE_MIDAS,     M_Default)
REGISTER_LARA_COL(LS_GYMNAST,       M_Default)
REGISTER_LARA_COL(LS_WATER_OUT,     M_Default)
REGISTER_LARA_COL(LS_PULL_UP,       M_PullUp)
REGISTER_LARA_COL(LS_CONTROLLED,    M_Default)
REGISTER_LARA_COL(LS_COG_SWITCH,    M_Default)
REGISTER_LARA_COL(LS_PUSH_DOORS,    M_Default)
REGISTER_LARA_COL(LS_LIFT_TRAPDOOR, M_Default)
REGISTER_LARA_COL(LS_PULL_TRAPDOOR, M_Default)
REGISTER_LARA_COL(LS_FLARE_PICKUP,  M_FlarePickup)
REGISTER_LARA_COL(LS_WALK,          M_Walk)
REGISTER_LARA_COL(LS_WALK_BACK,     M_WalkBack)
REGISTER_LARA_COL(LS_STEP_RIGHT,    M_SideStep)
REGISTER_LARA_COL(LS_STEP_LEFT,     M_SideStep)
REGISTER_LARA_COL(LS_RUN,           M_Run)
REGISTER_LARA_COL(LS_STOP,          M_Stop)
REGISTER_LARA_COL(LS_POSE,          M_Stop)
REGISTER_LARA_COL(LS_POSE_START,    M_Stop)
REGISTER_LARA_COL(LS_POSE_END,      M_Stop)
REGISTER_LARA_COL(LS_LAND,          M_Stop)
REGISTER_LARA_COL(LS_FAST_TURN,     M_Stop)
REGISTER_LARA_COL(LS_FAST_BACK,     M_FastBack)
REGISTER_LARA_COL(LS_TURN_RIGHT,    M_Turn)
REGISTER_LARA_COL(LS_TURN_LEFT,     M_Turn)
REGISTER_LARA_COL(LS_DEATH,         M_Death)
REGISTER_LARA_COL(LS_LIFT_DEATH,    M_LiftDeath)
REGISTER_LARA_COL(LS_SPLAT,         M_Splat)
REGISTER_LARA_COL(LS_SLIDE,         M_Slide)
REGISTER_LARA_COL(LS_SLIDE_BACK,    M_Slide)
REGISTER_LARA_COL(LS_ROLL,          M_Roll)
REGISTER_LARA_COL(LS_ROLL_CONT,     M_RollContinue)
REGISTER_LARA_COL(LS_WADE,          M_Wade)
REGISTER_LARA_COL(LS_SPRINT,        M_Sprint)
REGISTER_LARA_COL(LS_SPRINT_ROLL,   M_SprintRoll)
REGISTER_LARA_COL(LS_HIDDEN_PICKUP, M_Pickup)
REGISTER_LARA_COL(LS_QUICK_TURN,    M_Roll)
// clang-format on
