#include <trx/config.h>
#include <trx/game/anims/common.h>
#include <trx/game/demo.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>
#include <trx/game/rooms/enum.h>
#include <trx/game/rooms/utils.h>
#include <trx/game/rope.h>
#include <trx/game/sound.h>
#include <trx/version.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>
    #include <trx/game/camera.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
#endif

// clang-format off
#define M_LF_START_HANG    12
#define M_LF_FAST_FALL     1
#define M_LF_MONKEY_START  0
#define M_LF_MONKEY_EARLY  2
#define M_BAD_JUMP_CEILING ((STEP_L * 3) / 4) // = 192
#define M_HEAD_CLEARANCE   (-STEP_L / 8) // = -32
#define M_LADDER_CLEARANCE (-STEPUP_HEIGHT) // = -384
// clang-format on

static bool M_IsAbyssLanding(
    const ITEM *const item, const COLL_INFO *const coll)
{
    return Room_IsAbyssHeight(item->pos.y + coll->side_mid.floor);
}

static int16_t M_GetLandedBadState(const ITEM *const item)
{
    // Some landing animations have no change to the death state, in which
    // case Lara stands up instead of staying stuck in the landing.
    return Anim_HasChange(Item_GetAnim(item), LS(LS_DEATH)) ? LS(LS_DEATH)
                                                            : LS(LS_STOP);
}

static bool M_CanGrab(const COLL_INFO *const coll)
{
    return g_Input.action && Lara_GetLaraInfo()->gun_status == LGS_ARMLESS
        && !coll->hit_static;
}

static bool M_TryMonkeyGrab(
    ITEM *const item, const COLL_INFO *const coll,
    const LARA_ANIMATION_ID anim_id, const int16_t link_frame_num)
{
    if (coll->coll_type != COLL_TOP && coll->coll_type != COLL_TOP_FRONT) {
        return false;
    }

    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(
        (XYZ_32) { item->pos.x, MAX_HEIGHT, item->pos.z }, &room_num);
    if ((sector->ladder & LADDER_CEILING) == 0) {
        return false;
    }

    Item_SwitchToAnim(item, LA(anim_id), link_frame_num);
    item->current_anim_state = LS(LS_MONKEY_IDLE);
    item->goal_anim_state = LS(LS_MONKEY_IDLE);
    item->gravity = false;
    item->speed = 0;
    item->fall_speed = 0;
    Lara_GetLaraInfo()->gun_status = LGS_HANDS_BUSY;
    Lara_Col_MonkeySwingSnap(item);
    return true;
}

static bool M_TestHangJump(ITEM *const item, COLL_INFO *const coll)
{
    if (!M_CanGrab(coll)) {
        return false;
    }

    if (M_TryMonkeyGrab(item, coll, LA_SWING_IN_SLOW, M_LF_MONKEY_START)) {
        return true;
    }

    if (coll->coll_type != COLL_FRONT || coll->side_mid.ceiling > -STEPUP_HEIGHT
        || coll->side_mid.floor < 200) {
        return false;
    }

    int32_t edge;
    const EDGE_CATCH edge_catch = Lara_Col_TestEdgeCatch(item, coll, &edge);
    bool ladder_hang = false;
    if (edge_catch == EDGE_CATCH_NEG) {
        ladder_hang = Lara_Col_TestLadderHang(item, coll);
    }
    if (edge_catch == EDGE_CATCH_NONE
        || (edge_catch == EDGE_CATCH_NEG && !ladder_hang)) {
        return false;
    }

    const DIRECTION dir = Math_GetDirectionCone(item->rot.y, LARA_HANG_ANGLE);
    if (dir == DIR_UNKNOWN) {
        return false;
    }
    const int16_t angle = Math_DirectionToAngle(dir);

    const SWING_CATCH swing_catch = Lara_Col_TestHangSwingIn(item, angle);
    if (swing_catch == SWING_CATCH_SLOW) {
        Item_SwitchToAnim(item, LA(LA_SWING_IN_SLOW), 0);
    } else if (swing_catch == SWING_CATCH_FAST) {
        Item_SwitchToAnim(item, LA(LA_SWING_IN_FAST), 0);
    } else {
        Item_SwitchToAnim(item, LA(LA_REACH_TO_HANG), 0);
    }
    const ANIM *const anim = Item_GetAnim(item);
    item->current_anim_state = anim->current_anim_state;
    item->goal_anim_state = anim->current_anim_state;

    const BOUNDS_16 *const bounds = Item_GetBoundsAccurate(item);
    if (edge_catch == EDGE_CATCH_POS) {
        item->pos.y += coll->side_front.floor - bounds->min.y;
        // The PS1 release moves Lara onto a ledge by the collision shift rather
        // than against the edge of the sector, and its demos depend on it.
        switch (Demo_UsesPS1Rules() ? DIR_UNKNOWN : dir) {
        case DIR_NORTH:
            item->pos.z = ROUND_TO_SECTOR_END(item->pos.z) - LARA_RADIUS;
            item->pos.x += coll->shift.x;
            break;

        case DIR_EAST:
            item->pos.x = ROUND_TO_SECTOR_END(item->pos.x) - LARA_RADIUS;
            item->pos.z += coll->shift.z;
            break;

        case DIR_SOUTH:
            item->pos.z = ROUND_TO_SECTOR(item->pos.z) + LARA_RADIUS;
            item->pos.x += coll->shift.x;
            break;

        case DIR_WEST:
            item->pos.x = ROUND_TO_SECTOR(item->pos.x) + LARA_RADIUS;
            item->pos.z += coll->shift.z;
            break;

        default:
            item->pos.x += coll->shift.x;
            item->pos.z += coll->shift.z;
            break;
        }
    } else {
        item->pos.y = edge - bounds->min.y;
    }

    item->rot.y = angle;
    item->speed = 2;
    item->gravity = true;
    item->fall_speed = 1;
    Lara_GetLaraInfo()->gun_status = LGS_HANDS_BUSY;
    return true;
}

static bool M_TestHangJumpUp(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!M_CanGrab(coll)) {
        return false;
    }

    if (M_TryMonkeyGrab(item, coll, LA_MONKEY_GRAB, M_LF_MONKEY_START)) {
        return true;
    }

    if (coll->coll_type != COLL_FRONT
        || coll->side_mid.ceiling
            > (lara->climb_status ? M_LADDER_CLEARANCE : M_HEAD_CLEARANCE)) {
        return false;
    }

    int32_t edge;
    const EDGE_CATCH edge_catch = Lara_Col_TestEdgeCatch(item, coll, &edge);
    if (edge_catch == EDGE_CATCH_NONE
        || (edge_catch == EDGE_CATCH_NEG
            && !Lara_Col_TestLadderHang(item, coll))) {
        return false;
    }

    const DIRECTION dir = Math_GetDirectionCone(item->rot.y, LARA_HANG_ANGLE);
    if (dir == DIR_UNKNOWN) {
        return false;
    }
    const int16_t angle = Math_DirectionToAngle(dir);

    item->goal_anim_state = LS(LS_HANG);
    item->current_anim_state = LS(LS_HANG);
    Item_SwitchToAnim(item, LA(LA_REACH_TO_HANG), M_LF_START_HANG);

    const BOUNDS_16 *const bounds = Item_GetBoundsAccurate(item);
    if (edge_catch == EDGE_CATCH_POS) {
        item->pos.y += coll->side_front.floor - bounds->min.y;
    } else {
        item->pos.y = edge - bounds->min.y;
        // XXX: prevent interpolation in 60fps shifting Lara below the edge
        // catch position then making her drift back up to it.
        item->interp.prev.pos.y = item->pos.y - item->fall_speed;
    }
    item->pos.x += coll->shift.x;
    item->pos.z += coll->shift.z;
    item->rot.y = angle;
    item->speed = 0;
    item->gravity = false;
    item->fall_speed = 0;
    lara->gun_status = LGS_HANDS_BUSY;
    return true;
}

static void M_SlideEdgeJump(ITEM *const item, COLL_INFO *const coll)
{
    Lara_Col_Shift(coll);

    switch (coll->coll_type) {
    case COLL_LEFT:
        item->rot.y += LARA_DEFLECT_ANGLE;
        break;

    case COLL_RIGHT:
        item->rot.y -= LARA_DEFLECT_ANGLE;
        break;

    case COLL_TOP:
    case COLL_TOP_FRONT:
        CLAMPL(item->fall_speed, 1);
        break;

    case COLL_CLAMP:
        item->pos = XYZ_32_Subtract(
            item->pos, XYZ_32_RotateYaw((XYZ_32) { .z = 100 }, coll->facing));
        item->speed = 0;
        coll->side_mid.floor = 0;
        if (item->fall_speed <= 0) {
            item->fall_speed = 16;
        }
        break;
    }
}

static void M_CompressC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    item->fall_speed = 0;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = NO_BAD_NEG;
    coll->bad_ceiling = 0;

    Lara_Col_GetInfo(item, coll);

    if (g_Config.gameplay.fix_falling_glitch && Lara_Col_Fallen(item, coll)) {
        return;
    }

    if (coll->side_mid.ceiling > -100) {
        Item_SwitchToAnim(item, LA(LA_STAND_STILL), 0);
        item->goal_anim_state = LS(LS_STOP);
        item->current_anim_state = LS(LS_STOP);
        item->gravity = false;
        item->speed = 0;
        item->fall_speed = 0;
        item->pos = coll->old_pos;
    }

    if (g_TRVersion >= 2 && coll->side_mid.floor > -STEP_L
        && coll->side_mid.floor < STEP_L) {
        item->pos.y += coll->side_mid.floor;
    }
}

#if defined(__DREAMCAST__)
_Static_assert(offsetof(COLL_INFO, side_mid.ceiling) == 4 && offsetof(COLL_INFO, old_pos) == 100, "dc_lara_col_crouch_jump");
// In assembly (creature_sh4.S, dc_lara_col_crouch_jump). TRX_DC_ASMOFF5 bit 67108864 turns
// it off.
extern void dc_lara_col_crouch_jump(const uint32_t *c);

static void M_Compress(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 67108864u) != 0) {
        M_CompressC(item, coll);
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
    const uint32_t c[20] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)NO_BAD_POS,
        (uint32_t)NO_BAD_NEG,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)&g_Config.gameplay.fix_falling_glitch,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_STAND_STILL),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&item->speed,
        (uint32_t)&item->pos,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)STEPUP_HEIGHT,
    };
    dc_lara_col_crouch_jump(c);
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
        M_CompressC(item, coll);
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
                "[colcompress-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colcompress-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Compress M_CompressC
#endif

static void M_NeutralJumpRollC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    item->fall_speed = 0;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = NO_BAD_NEG;
    coll->bad_ceiling = 0;

    Lara_Col_GetInfo(item, coll);

    if (coll->side_mid.ceiling > -100) {
        Item_SwitchToAnim(item, LA(LA_STAND_STILL), 0);
        item->goal_anim_state = LS(LS_STOP);
        item->current_anim_state = LS(LS_STOP);
        item->speed = 0;
        item->pos = coll->old_pos;
    } else if (coll->side_mid.floor <= STEPUP_HEIGHT) {
        Lara_Col_AlignToFloor(item, coll);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_crouch_jump). TRX_DC_ASMOFF5 bit 134217728 turns
// it off.

static void M_NeutralJumpRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 134217728u) != 0) {
        M_NeutralJumpRollC(item, coll);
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
    const uint32_t c[20] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)NO_BAD_POS,
        (uint32_t)NO_BAD_NEG,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)&g_Config.gameplay.fix_falling_glitch,
        (uint32_t)Lara_Col_Fallen,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_STAND_STILL),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&item->speed,
        (uint32_t)&item->pos,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)STEPUP_HEIGHT,
    };
    dc_lara_col_crouch_jump(c);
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
        M_NeutralJumpRollC(item, coll);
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
                "[colneutral-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colneutral-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_NeutralJumpRoll M_NeutralJumpRollC
#endif

#if defined(__DREAMCAST__)
static int32_t M_CFAbyss(ITEM *item, COLL_INFO *coll);

static void M_UJInfo(ITEM *const item, COLL_INFO *const coll)
{
    Collide_GetCollisionInfo(coll, item->pos, item->room_num, 870);
}

static int32_t M_UJHang(ITEM *const item, COLL_INFO *const coll)
{
    return M_TestHangJumpUp(item, coll) ? 1 : 0;
}
#endif

static void M_UpJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;
    coll->facing = lara->move_angle;
    if (g_Config.gameplay.enable_lean_jumping && item->speed < 0) {
        coll->facing += DEG_180;
    }

    Collide_GetCollisionInfo(coll, item->pos, item->room_num, 870);
    if (M_TestHangJumpUp(item, coll)) {
        return;
    }

    if (g_Config.gameplay.wall_glitch_mode == WALL_GLITCH_FIXED) {
        Lara_Col_Shift(coll);
        if (coll->coll_type == COLL_CLAMP || coll->coll_type == COLL_TOP
            || coll->coll_type == COLL_TOP_FRONT) {
            item->fall_speed = 1;
        }
    } else {
        M_SlideEdgeJump(item, coll);
    }

    if (g_Config.gameplay.enable_lean_jumping) {
        if (coll->coll_type != COLL_NONE) {
            item->speed = item->speed > 0 ? 2 : -2;
        } else if (item->fall_speed < -70) {
            if (g_Input.forward && item->speed < 5) {
                item->speed++;
            } else if (g_Input.back && item->speed > -5) {
                item->speed -= 2;
            }
        }
    }

    if (item->fall_speed <= 0 || coll->side_mid.floor > 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        item->goal_anim_state = LS(LS_STOP);
        break;
    case LANDED_BAD:
        item->goal_anim_state = LS(LS_DEATH);
        break;
    case LANDED_HANDLED:
        break;
    }
    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
_Static_assert(COLL_TOP == 8 && COLL_TOP_FRONT == 0x10 && COLL_CLAMP == 0x20, "dc_lara_col_up_jump");
// In assembly (creature_sh4.S, dc_lara_col_up_jump). TRX_DC_ASMOFF5 bit 268435456 turns
// it off.
extern void dc_lara_col_up_jump(const uint32_t *c);

static void M_UpJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 268435456u) != 0) {
        M_UpJumpC(item, coll);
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
    const uint32_t c[29] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)&g_Config.gameplay.enable_lean_jumping,
        (uint32_t)&item->speed,
        (uint32_t)M_UJInfo,
        (uint32_t)M_UJHang,
        (uint32_t)&g_Config.gameplay.wall_glitch_mode,
        (uint32_t)WALL_GLITCH_FIXED,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_SlideEdgeJump,
        (uint32_t)&g_Input,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)&coll->facing,
        (uint32_t)&coll->coll_type,
    };
    dc_lara_col_up_jump(c);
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
        M_UpJumpC(item, coll);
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
                "[colupjump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colupjump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UpJump M_UpJumpC
#endif

#if defined(__DREAMCAST__)
static int32_t M_CFGrab(ITEM *const item, COLL_INFO *const coll)
{
    return M_CanGrab(coll)
            && M_TryMonkeyGrab(item, coll, LA_SWING_IN_SLOW, M_LF_MONKEY_EARLY)
        ? 1
        : 0;
}

static int32_t M_CFAbyss(ITEM *const item, COLL_INFO *const coll)
{
    return M_IsAbyssLanding(item, coll) ? 1 : 0;
}

static int32_t M_CFBadState(const ITEM *const item)
{
    return M_GetLandedBadState(item);
}
#endif

static void M_ForwardJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (Item_TestAnimEqual(item, LA(LA_JUMP_FORWARD_START))) {
        Lara_StopSlidingSFX();
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->speed < 0
        && g_Config.gameplay.wall_glitch_mode != WALL_GLITCH_TR1) {
        lara->move_angle = item->rot.y + DEG_180;
    } else {
        lara->move_angle = item->rot.y;
    }
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    if (M_CanGrab(coll)
        && M_TryMonkeyGrab(item, coll, LA_SWING_IN_SLOW, M_LF_MONKEY_EARLY)) {
        return;
    }
    if (!Item_TestAnimEqual(item, LA(LA_HANG_TO_JUMP_BACK_CONTINUE))) {
        Lara_Col_DeflectEdgeJump(item, coll);
    }

    if (item->speed < 0
        && g_Config.gameplay.wall_glitch_mode != WALL_GLITCH_TR1) {
        lara->move_angle = item->rot.y;
    }

    if (coll->side_mid.floor > 0 || item->fall_speed <= 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        if (lara->water_status != LWS_WADE && g_Input.forward
            && !g_Input.slow) {
            item->goal_anim_state = LS(LS_RUN);
        } else {
            item->goal_anim_state = LS(LS_STOP);
        }
        break;
    case LANDED_BAD:
        item->goal_anim_state = M_GetLandedBadState(item);
        break;
    case LANDED_HANDLED:
        break;
    }

    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
    item->speed = 0;
    if (g_Config.gameplay.wall_glitch_mode != WALL_GLITCH_FIXED
        || coll->side_front.type != COLL_FRONT) {
        Lara_Animate(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_fwd_jump). TRX_DC_ASMOFF5 bit 1048576 turns
// it off.
extern void dc_lara_col_fwd_jump(const uint32_t *c);

static void M_ForwardJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1048576u) != 0) {
        M_ForwardJumpC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_JUMP_FORWARD_START));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[34] = {
        (uint32_t)item,
        (uint32_t)coll,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_FORWARD_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->speed,
        (uint32_t)&g_Config.gameplay.wall_glitch_mode,
        (uint32_t)WALL_GLITCH_TR1,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)M_CFGrab,
        (uint32_t)(int32_t)LA(LA_HANG_TO_JUMP_BACK_CONTINUE),
        (uint32_t)Lara_Col_DeflectEdgeJump,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)WALL_GLITCH_FIXED,
        (uint32_t)COLL_FRONT,
        (uint32_t)Lara_Animate,
    };
    dc_lara_col_fwd_jump(c);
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
        M_ForwardJumpC(item, coll);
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
                "[colfwdjump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colfwdjump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ForwardJump M_ForwardJumpC
#endif

static void M_SideBackJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (Item_TestAnimEqual(item, LA(LA_JUMP_BACK_START))) {
        Lara_StopSlidingSFX();
    }

    int32_t angle = 0;
    switch (LS_U(item->current_anim_state)) {
    case LS_JUMP_BACK:
        angle = DEG_180;
        break;
    case LS_JUMP_RIGHT:
        angle = DEG_90;
        break;
    case LS_JUMP_LEFT:
        angle = -DEG_90;
        break;
    default:
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y + angle;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_DeflectEdgeJump(item, coll);
    if (item->fall_speed <= 0 || coll->side_mid.floor > 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        item->goal_anim_state = LS(LS_STOP);
        break;
    case LANDED_BAD:
        item->goal_anim_state = M_GetLandedBadState(item);
        break;
    case LANDED_HANDLED:
        break;
    }
    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_air). TRX_DC_ASMOFF5 bit 2097152 turns
// it off.
extern void dc_lara_col_air(const uint32_t *c);

static void M_SideBackJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2097152u) != 0) {
        M_SideBackJumpC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_JUMP_BACK_START));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[39] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        0,
        1,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&item->gravity,
        0,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_DeflectEdgeJump,
        1,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Config.debug.enable_invulnerability,
        133,
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FREEFALL_LAND),
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_BACK_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->current_anim_state,
    };
    dc_lara_col_air(c);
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
        M_SideBackJumpC(item, coll);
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
                "[colsideback-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colsideback-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SideBackJump M_SideBackJumpC
#endif

static void M_FallBackC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y + DEG_180;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_DeflectEdgeJump(item, coll);

    if (coll->side_mid.floor > 0 || item->fall_speed <= 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        item->goal_anim_state = LS(LS_STOP);
        break;
    case LANDED_BAD:
        item->goal_anim_state = M_GetLandedBadState(item);
        break;
    case LANDED_HANDLED:
        break;
    }

    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_air). TRX_DC_ASMOFF5 bit 4194304 turns
// it off.

static void M_FallBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 4194304u) != 0) {
        M_FallBackC(item, coll);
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
    const uint32_t c[39] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)DEG_180,
        0,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&item->gravity,
        0,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_DeflectEdgeJump,
        1,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Config.debug.enable_invulnerability,
        133,
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FREEFALL_LAND),
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_BACK_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->current_anim_state,
    };
    dc_lara_col_air(c);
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
        M_FallBackC(item, coll);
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
                "[colfallback-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colfallback-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FallBack M_FallBackC
#endif

#if defined(__DREAMCAST__)
static int32_t M_RCHang(ITEM *const item, COLL_INFO *const coll)
{
    return M_TestHangJump(item, coll) ? 1 : 0;
}
#endif

static void M_ReachC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->rope.index == NO_ROPE) {
        item->gravity = true;
    }
    lara->move_angle = item->rot.y;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = 0;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    if (M_TestHangJump(item, coll)) {
        return;
    }

    M_SlideEdgeJump(item, coll);
    if (item->fall_speed <= 0 || coll->side_mid.floor > 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        item->goal_anim_state = LS(LS_STOP);
        break;
    case LANDED_BAD:
        item->goal_anim_state = LS(LS_DEATH);
        break;
    case LANDED_HANDLED:
        break;
    }

    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_reach). TRX_DC_ASMOFF6 bit 1048576 turns
// it off.
extern void dc_lara_col_reach(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Reach(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 1048576u) != 0) {
        M_ReachC(item, coll);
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
        (uint32_t)&lara->rope.index,
        (uint32_t)NO_ROPE,
        (uint32_t)&item->gravity,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_POS,
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)M_RCHang,
        (uint32_t)M_SlideEdgeJump,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)Lara_Col_AlignToFloor,
    };
    dc_lara_col_reach(c);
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
        M_ReachC(item, coll);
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
                "[colreach-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colreach-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Reach M_ReachC
#endif

static void M_SwanDiveC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_DeflectEdgeJump(item, coll);
    if (coll->side_mid.floor > 0 || item->fall_speed <= 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    item->goal_anim_state = LS(LS_STOP);
    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_air). TRX_DC_ASMOFF5 bit 8388608 turns
// it off.

static void M_SwanDive(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 8388608u) != 0) {
        M_SwanDiveC(item, coll);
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
    const uint32_t c[39] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        0,
        0,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&item->gravity,
        0,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_DeflectEdgeJump,
        1,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Config.debug.enable_invulnerability,
        133,
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FREEFALL_LAND),
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_BACK_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->current_anim_state,
    };
    dc_lara_col_air(c);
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
        M_SwanDiveC(item, coll);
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
                "[colswan-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colswan-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SwanDive M_SwanDiveC
#endif

static void M_FastDiveC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    Lara_Col_DeflectEdgeJump(item, coll);

    if (coll->side_mid.floor > 0 || item->fall_speed <= 0
        || M_IsAbyssLanding(item, coll)) {
        return;
    }

    if (item->fall_speed > 133 && !g_Config.debug.enable_invulnerability) {
        item->goal_anim_state = LS(LS_DEATH);
    } else {
        item->goal_anim_state = LS(LS_STOP);
    }
    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_air). TRX_DC_ASMOFF5 bit 16777216 turns
// it off.

static void M_FastDive(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 16777216u) != 0) {
        M_FastDiveC(item, coll);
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
    const uint32_t c[39] = {
        (uint32_t)item,
        (uint32_t)coll,
        2,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        0,
        0,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&item->gravity,
        0,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)Lara_Col_DeflectEdgeJump,
        1,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Config.debug.enable_invulnerability,
        133,
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FREEFALL_LAND),
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_BACK_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->current_anim_state,
    };
    dc_lara_col_air(c);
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
        M_FastDiveC(item, coll);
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
                "[colfastdive-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colfastdive-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FastDive M_FastDiveC
#endif

static void M_FastFallC(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = true;
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = -STEPUP_HEIGHT;
    coll->bad_ceiling = M_BAD_JUMP_CEILING;

    Lara_Col_GetInfo(item, coll);
    M_SlideEdgeJump(item, coll);
    if (coll->side_mid.floor > 0 || M_IsAbyssLanding(item, coll)) {
        return;
    }

    switch (Lara_Col_LandedBad(item)) {
    case LANDED_OK:
        item->goal_anim_state = LS(LS_STOP);
        item->current_anim_state = LS(LS_STOP);
        Item_SwitchToAnim(item, LA(LA_FREEFALL_LAND), 0);
        break;
    case LANDED_BAD:
        item->goal_anim_state = LS(LS_DEATH);
        break;
    case LANDED_HANDLED:
        break;
    }

    Sound_StopEffect(SFX_LARA_FALL);
    item->gravity = false;
    item->fall_speed = 0;
    Lara_Col_AlignToFloor(item, coll);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_air). TRX_DC_ASMOFF5 bit 33554432 turns
// it off.

static void M_FastFall(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 33554432u) != 0) {
        M_FastFallC(item, coll);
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
    const uint32_t c[39] = {
        (uint32_t)item,
        (uint32_t)coll,
        3,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        0,
        0,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&item->gravity,
        1,
        (uint32_t)NO_BAD_POS,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)M_BAD_JUMP_CEILING,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)M_SlideEdgeJump,
        0,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_CFAbyss,
        (uint32_t)Lara_Col_LandedBad,
        (uint32_t)LANDED_OK,
        (uint32_t)LANDED_BAD,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_CFBadState,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Config.debug.enable_invulnerability,
        133,
        (uint32_t)&item->current_anim_state,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_FREEFALL_LAND),
        (uint32_t)Sound_StopEffect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)Lara_Col_AlignToFloor,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_JUMP_BACK_START),
        (uint32_t)Lara_StopSlidingSFX,
        (uint32_t)&item->current_anim_state,
    };
    dc_lara_col_air(c);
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
        M_FastFallC(item, coll);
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
                "[colfastfall-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colfastfall-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FastFall M_FastFallC
#endif

EDGE_CATCH Lara_Col_TestEdgeCatch(
    const ITEM *const item, const COLL_INFO *const coll, int32_t *const edge)
{
    const BOUNDS_16 *const bounds = Item_GetBoundsAccurate(item);
    int32_t hdif1 = coll->side_front.floor - bounds->min.y;
    int32_t hdif2 = hdif1 + item->fall_speed;
    if ((hdif1 < 0 && hdif2 < 0) || (hdif1 > 0 && hdif2 > 0)) {
        hdif1 = item->pos.y + bounds->min.y;
        hdif2 = hdif1 + item->fall_speed;
        if ((hdif1 >> (WALL_SHIFT - 2)) == (hdif2 >> (WALL_SHIFT - 2))) {
            return EDGE_CATCH_NONE;
        }
        if (item->fall_speed > 0) {
            *edge = hdif2 & ~(STEP_L - 1);
        } else {
            *edge = hdif1 & ~(STEP_L - 1);
        }
        return EDGE_CATCH_NEG;
    }

    return ABS(coll->side_left2.floor - coll->side_right2.floor) < SLOPE_DIF
        ? EDGE_CATCH_POS
        : EDGE_CATCH_NONE;
}

SWING_CATCH Lara_Col_TestHangSwingIn(
    const ITEM *const item, const int16_t angle)
{
    // Tests whether a forward hang grab should transition into thin-ledge
    // swing ("swinging inwards"). The probe samples one click ahead in the
    // hang direction and requires:
    // - valid floor at probe point;
    // - probe floor above Lara;
    // - enough overhead clearance for swing-in.
    // The extra clearance guard follows TR3-5 logic: `y - ceiling - 819 > -72`
    // but uses a relaxed threshold to preserve the animation on certain slope
    // edge cases.

    XYZ_32 pos = item->pos;
    int16_t room_num = item->room_num;
    switch (angle) {
    case 0:
        pos.z += STEP_L;
        break;
    case DEG_90:
        pos.x += STEP_L;
        break;
    case -DEG_180:
        pos.z -= STEP_L;
        break;
    case -DEG_90:
        pos.x -= STEP_L;
        break;
    }

    const SECTOR *const sector = Room_GetSector(pos, &room_num);
    int32_t height = Room_GetHeight(sector, pos);
    int32_t ceiling = Room_GetCeiling(sector, pos);
    const bool has_height = height != NO_HEIGHT;
    const int32_t height_delta = height - pos.y;
    const int32_t ceiling_delta = ceiling - pos.y;
    if (!has_height || height_delta <= 0 || ceiling_delta >= -400) {
        return SWING_CATCH_NONE;
    }
    const bool thin_ledge = pos.y - ceiling - 819 > -110;
    return thin_ledge && g_Config.gameplay.enable_slow_ledge_swing
        ? SWING_CATCH_SLOW
        : SWING_CATCH_FAST;
}

void Lara_Col_DeflectEdgeJump(ITEM *const item, COLL_INFO *const coll)
{
    Lara_Col_Shift(coll);
    switch (coll->coll_type) {
    case COLL_FRONT:
    case COLL_TOP_FRONT:
        LARA_INFO *const lara = Lara_GetLaraInfo();
        if (lara->climb_status && item->speed == 2) {
            break;
        }

        if (g_Config.gameplay.wall_glitch_mode == WALL_GLITCH_TR1
            || coll->side_mid.floor > (STEP_L * 2)) {
            item->goal_anim_state = LS(LS_FAST_FALL);
            item->current_anim_state = LS(LS_FAST_FALL);
            Item_SwitchToAnim(item, LA(LA_SMASH_JUMP), M_LF_FAST_FALL);
        } else if (
            coll->side_mid.floor <= (STEP_L / 2)
            && !M_IsAbyssLanding(item, coll)) {
            item->goal_anim_state = LS(LS_LAND);
            item->current_anim_state = LS(LS_LAND);
            Item_SwitchToAnim(item, LA(LA_JUMP_UP_LAND), 0);
        }
        item->speed /= 4;
        lara->move_angle += DEG_180;
        CLAMPL(item->fall_speed, 1);
        break;

    case COLL_LEFT:
        item->rot.y += LARA_DEFLECT_ANGLE;
        break;

    case COLL_RIGHT:
        item->rot.y -= LARA_DEFLECT_ANGLE;
        break;

    case COLL_TOP:
        CLAMPL(item->fall_speed, 1);
        break;

    case COLL_CLAMP:
        item->pos = XYZ_32_Subtract(
            item->pos, XYZ_32_RotateYaw((XYZ_32) { .z = 100 }, coll->facing));
        item->speed = 0;
        coll->side_mid.floor = 0;
        if (item->fall_speed <= 0) {
            item->fall_speed = 16;
        }
        break;
    }
}

LANDED_STATE Lara_Col_LandedBad(ITEM *const item)
{
    const XYZ_32 pos = item->pos;
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(pos, &room_num);
    const int32_t height =
        Room_GetHeight(sector, (XYZ_32) { pos.x, pos.y - LARA_HEIGHT, pos.z });
    item->pos.y = height;
    item->floor = height;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const bool was_alive = item->hit_points > 0;
    const bool was_extra_anim = lara->extra_anim;
    Room_TestTriggers(item);
    if (was_alive && item->hit_points <= 0 && !was_extra_anim
        && lara->extra_anim) {
        // Support rapids drown from any height
        return LANDED_HANDLED;
    }

    item->pos.y = pos.y;
    const int32_t land_speed = item->fall_speed - DAMAGE_START;
    if (land_speed <= 0) {
        return LANDED_OK;
    }

    if (g_Config.debug.enable_invulnerability) {
        return LANDED_OK;
    } else if (land_speed <= DAMAGE_LENGTH) {
        const bool alive = item->hit_points > 0;
        const int16_t damage =
            LARA_MAX_HITPOINTS * SQUARE(land_speed) / SQUARE(DAMAGE_LENGTH);
        // Item_TakeDamage clamps at zero, while the test below needs the
        // negative value that the plain subtraction leaves behind.
        const int16_t hit_points = item->hit_points - Lara_ScaleDamage(damage);
        Lara_TakeDamage(damage, false);
        // #675: Original bug to keep. Correct operator would be <=
        return alive && hit_points < 0 ? LANDED_BAD : LANDED_OK;
    }

    Lara_Kill();
    return LANDED_BAD;
}

// clang-format off
REGISTER_LARA_COL(LS_COMPRESS,     M_Compress)
REGISTER_LARA_COL(LS_NEUTRAL_ROLL, M_NeutralJumpRoll)
REGISTER_LARA_COL(LS_JUMP_UP,      M_UpJump)
REGISTER_LARA_COL(LS_JUMP_FORWARD, M_ForwardJump)
REGISTER_LARA_COL(LS_JUMP_BACK,    M_SideBackJump)
REGISTER_LARA_COL(LS_JUMP_RIGHT,   M_SideBackJump)
REGISTER_LARA_COL(LS_JUMP_LEFT,    M_SideBackJump)
REGISTER_LARA_COL(LS_FALL_BACK,    M_FallBack)
REGISTER_LARA_COL(LS_REACH,        M_Reach)
REGISTER_LARA_COL(LS_SWAN_DIVE,    M_SwanDive)
REGISTER_LARA_COL(LS_FAST_DIVE,    M_FastDive)
REGISTER_LARA_COL(LS_FAST_FALL,    M_FastFall)
// clang-format on
