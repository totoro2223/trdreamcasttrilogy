#include <trx/config.h>
#include <trx/core/utils.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

// clang-format off
#define M_MONKEY_RADIUS          100
#define M_MONKEY_HEIGHT          600
#define M_MONKEY_CEILING_SHIFT   50
#define M_MONKEY_FALL_FRAME      9
#define M_MONKEY_ROLL_SHIFT      242
#define M_CAM_MONKEY_ELEVATION   (10 * DEG_1) // = 1820
#define M_LF_CLIMB_1_START       54
#define M_LF_CLIMB_1_END         60
#define M_LF_CLIMB_2_START       78
#define M_LF_CLIMB_2_END         84
#define M_LF_CLIMB_3_START       102
#define M_LF_CLIMB_3_END         155
// clang-format on

static bool M_CanMonkeySwing(const XYZ_32 pos, int16_t room_num)
{
    const SECTOR *const sector =
        Room_GetSector((XYZ_32) { pos.x, MAX_HEIGHT, pos.z }, &room_num);
    return (sector->ladder & LADDER_CEILING) != 0;
}

static bool M_CanClimb(const ITEM *const item, const COLL_INFO *const coll)
{
    const LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!lara->climb_status || !g_Input.forward
        || coll->side_mid.ceiling > -STEP_L) {
        return false;
    }

    if (Item_TestAnimEqual(item, LA(LA_MONKEY_IDLE))) {
        return true;
    }

    if (!Item_TestAnimEqual(item, LA(LA_SWING_IN_SLOW))) {
        return false;
    }

    return Item_TestFrameRange(item, M_LF_CLIMB_1_START, M_LF_CLIMB_1_END)
        || Item_TestFrameRange(item, M_LF_CLIMB_2_START, M_LF_CLIMB_2_END)
        || Item_TestFrameRange(item, M_LF_CLIMB_3_START, M_LF_CLIMB_3_END);
}

static void M_MonkeySwingFall(ITEM *const item)
{
    item->goal_anim_state = LS(LS_JUMP_UP);
    item->current_anim_state = LS(LS_JUMP_UP);
    Item_SwitchToAnim(item, LA(LA_JUMP_UP), M_MONKEY_FALL_FRAME);

    item->gravity = true;
    item->speed = 2;
    item->fall_speed = 1;
    item->pos.y += STEP_L;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->gun_status = LGS_ARMLESS;
}

static void M_GetMonkeyCollisionInfo(
    ITEM *const item, COLL_INFO *const coll, const int16_t move_angle,
    const int32_t bad_neg, const bool slopes_are_walls)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = move_angle;

    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = bad_neg;
    coll->bad_ceiling = 0;
    coll->facing = lara->move_angle;
    coll->radius = M_MONKEY_RADIUS;
    coll->slopes_are_walls = slopes_are_walls;

    Collide_GetCollisionInfo(coll, item->pos, item->room_num, M_MONKEY_HEIGHT);
}

static bool M_IsDirOctant(const int16_t rot)
{
    const int16_t abs_rot = ABS(rot);
    return abs_rot >= DEG_45 && abs_rot <= DEG_135;
}

static bool M_TestMonkeySide(
    ITEM *const item, COLL_INFO *const coll, const int16_t angle_delta,
    const bool is_right)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    const int16_t old_move_angle = lara->move_angle;
    lara->move_angle = item->rot.y + angle_delta;

    M_GetMonkeyCollisionInfo(
        item, coll, lara->move_angle, is_right ? -STEPUP_HEIGHT : NO_BAD_NEG,
        false);

    bool ok = true;
    if (ABS(coll->side_mid.ceiling - coll->side_front.ceiling)
        > M_MONKEY_CEILING_SHIFT) {
        ok = false;
        goto cleanup;
    }

    if (coll->coll_type != COLL_NONE) {
        const bool oct = M_IsDirOctant(item->rot.y);
        if (!oct && coll->coll_type == COLL_FRONT) {
            ok = false;
            goto cleanup;
        }

        if (!is_right) {
            if ((!oct && coll->coll_type == COLL_LEFT)
                || (oct
                    && (coll->coll_type == COLL_RIGHT
                        || coll->coll_type == COLL_LEFT))) {
                ok = false;
                goto cleanup;
            }
        } else {
            if (oct
                && (coll->coll_type == COLL_FRONT
                    || coll->coll_type == COLL_RIGHT
                    || coll->coll_type == COLL_LEFT)) {
                ok = false;
                goto cleanup;
            }
        }
    }

cleanup:
    lara->move_angle = old_move_angle;
    return ok;
}

static bool M_CanMonkeyRoll(ITEM *const item, COLL_INFO *const coll)
{
    if (!g_Config.gameplay.enable_alternative_turns) {
        return false;
    }

    if (coll->coll_type == COLL_FRONT
        || ABS(coll->side_mid.ceiling - coll->side_front.ceiling)
            >= M_MONKEY_CEILING_SHIFT) {
        return false;
    }

    const XYZ_32 target_pos =
        XYZ_32_OffsetYaw(item->pos, item->rot.y, M_MONKEY_ROLL_SHIFT);
    return M_CanMonkeySwing(target_pos, item->room_num);
}

static bool M_HandleIdleState(ITEM *const item, COLL_INFO *const coll)
{
    if (!M_CanMonkeySwing(item->pos, item->room_num)) {
        return false;
    }

    if (!g_Input.action || item->hit_points <= 0) {
        M_MonkeySwingFall(item);
        return true;
    }

    item->gravity = false;
    item->fall_speed = 0;
    item->speed = 0;

    M_GetMonkeyCollisionInfo(item, coll, item->rot.y, NO_BAD_NEG, false);
    if (coll->side_mid.ceiling < -STEP_L) {
        // Lara is in a slow-swing state far below the ceiling.
        return false;
    }

    if (g_Input.roll && M_CanMonkeyRoll(item, coll)) {
        item->goal_anim_state = LS(LS_MONKEY_ROLL);
    } else if (
        g_Input.forward && coll->coll_type != COLL_FRONT
        && ABS(coll->side_mid.ceiling - coll->side_front.ceiling)
            < M_MONKEY_CEILING_SHIFT) {
        item->goal_anim_state = LS(LS_MONKEY_FORWARD);
    } else if (
        g_Input.step_left && M_TestMonkeySide(item, coll, -DEG_90, false)) {
        item->goal_anim_state = LS(LS_MONKEY_LEFT);
    } else if (
        g_Input.step_right && M_TestMonkeySide(item, coll, DEG_90, true)) {
        item->goal_anim_state = LS(LS_MONKEY_RIGHT);
    } else if (g_Input.left) {
        item->goal_anim_state = LS(LS_MONKEY_TURN_LEFT);
    } else if (g_Input.right) {
        item->goal_anim_state = LS(LS_MONKEY_TURN_RIGHT);
    }

    Lara_Col_MonkeySwingSnap(item);
    return true;
}

#if defined(__DREAMCAST__)
// Whether the pull up may begin now: the animation lets her from its frame.
static int32_t M_MIAllowed(const ITEM *const item)
{
    const ANIM *const anim = Item_GetAnim(item);
    const int16_t min_change_frame =
        Anim_GetMinimumChangeFrame(anim, item->goal_anim_state);
    return min_change_frame < 0 || item->frame_num < min_change_frame ? 0 : 1;
}
#endif

static void M_MonkeyIdleC(ITEM *const item, COLL_INFO *const coll)
{
    if (M_HandleIdleState(item, coll)) {
        return;
    }

    // Monkey idle state can be the result of swinging on a thin ledge as well
    // as being on monkeybars. LA_SWING_IN_SLOW links to this state.
    Lara_Col_HangTest(item, coll);
    if (item->goal_anim_state != LS(LS_MONKEY_IDLE)) {
        return;
    }

    if (g_Input.forward && coll->side_front.floor > -850
        && coll->side_front.floor < -650
        && coll->side_front.floor - coll->side_front.ceiling >= 0
        && coll->side_left2.floor - coll->side_left2.ceiling >= 0
        && coll->side_right2.floor - coll->side_right2.ceiling >= 0
        && !coll->hit_static) {
        if (g_Input.slow) {
            item->goal_anim_state = LS(LS_GYMNAST);
        } else {
            item->goal_anim_state =
                LS(g_Config.gameplay.enable_fast_pull_up ? LS_FAST_PULL_UP
                                                         : LS_PULL_UP);
        }

        // Setting Lara's goal state to pull up too early means that collision
        // tests are not performed again during the frames in which she is
        // settling (see condition above after Lara_Col_HangTest).
        const ANIM *const anim = Item_GetAnim(item);
        const int16_t min_change_frame =
            Anim_GetMinimumChangeFrame(anim, item->goal_anim_state);
        if (min_change_frame < 0 || item->frame_num < min_change_frame) {
            item->goal_anim_state = LS(LS_MONKEY_IDLE);
        }
        return;
    }

    if (M_CanClimb(item, coll)) {
        item->goal_anim_state = LS(LS_HANG);
        item->current_anim_state = LS(LS_HANG);
        Item_SwitchToAnim(item, LA(LA_LADDER_UP_HANGING), 0);
        return;
    }

    if ((g_Input.forward || g_Input.crouch) && coll->side_front.floor > -850
        && coll->side_front.floor < -650
        && coll->side_front.floor - coll->side_front.ceiling >= -256
        && coll->side_left2.floor - coll->side_left2.ceiling >= -256
        && coll->side_right2.floor - coll->side_right2.ceiling >= -256
        && !coll->hit_static) {
        item->goal_anim_state = LS(LS_CLIMB_TO_CRAWL);
        item->required_anim_state = LS(LS_CROUCH_IDLE);
    } else if (g_Input.left || g_Input.step_left) {
        item->goal_anim_state = Lara_Col_GetShimmyState(LS_SHIMMY_LEFT);
    } else if (g_Input.right || g_Input.step_right) {
        item->goal_anim_state = Lara_Col_GetShimmyState(LS_SHIMMY_RIGHT);
    }
}

#if defined(__DREAMCAST__)
_Static_assert(offsetof(COLL_INFO, side_left2.floor) == 48 && offsetof(COLL_INFO, side_right2.floor) == 60 && sizeof(((COLL_INFO *)0)->hit_static) == 1, "dc_lara_col_monkey_idle");
// In assembly (creature_sh4.S, dc_lara_col_monkey_idle). TRX_DC_ASMOFF6 bit 4194304 turns
// it off.
extern void dc_lara_col_monkey_idle(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 4194304u) != 0) {
        M_MonkeyIdleC(item, coll);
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
        (uint32_t)M_HandleIdleState,
        (uint32_t)Lara_Col_HangTest,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_MONKEY_IDLE)),
        (uint32_t)&g_Input,
        (uint32_t)&coll->hit_static,
        (uint32_t)(int32_t)(LS(LS_GYMNAST)),
        (uint32_t)(int32_t)(LS(g_Config.gameplay.enable_fast_pull_up ? LS_FAST_PULL_UP : LS_PULL_UP)),
        (uint32_t)M_MIAllowed,
        (uint32_t)M_CanClimb,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_LADDER_UP_HANGING)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_TO_CRAWL)),
        (uint32_t)&item->required_anim_state,
        (uint32_t)(int32_t)(LS(LS_CROUCH_IDLE)),
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
    };
    dc_lara_col_monkey_idle(c);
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
        M_MonkeyIdleC(item, coll);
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
                "[colmonkeyidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colmonkeyidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyIdle M_MonkeyIdleC
#endif

#if defined(__DREAMCAST__)
static int32_t M_MCSwing(const ITEM *const item)
{
    return M_CanMonkeySwing(item->pos, item->room_num) ? 1 : 0;
}

static void M_MCInfo(
    ITEM *const item, COLL_INFO *const coll, const int32_t angle,
    const int32_t bad_neg, const int32_t walls)
{
    M_GetMonkeyCollisionInfo(item, coll, (int16_t)angle, bad_neg, walls != 0);
}

static int32_t M_MCSide(
    ITEM *const item, COLL_INFO *const coll, const int32_t delta,
    const int32_t is_right)
{
    return M_TestMonkeySide(item, coll, (int16_t)delta, is_right != 0) ? 1 : 0;
}
#endif

static void M_MonkeyForwardC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->current_anim_state != LS(LS_MONKEY_ROLL)
        && (!g_Input.action || !M_CanMonkeySwing(item->pos, item->room_num))) {
        M_MonkeySwingFall(item);
        return;
    }

    item->gravity = false;
    item->fall_speed = 0;

    M_GetMonkeyCollisionInfo(item, coll, item->rot.y, NO_BAD_NEG, false);

    if (coll->coll_type == COLL_FRONT
        || ABS(coll->side_mid.ceiling - coll->side_front.ceiling)
            > M_MONKEY_CEILING_SHIFT) {
        Item_SwitchToAnim(item, LA(LA_MONKEY_IDLE), 0);
        item->current_anim_state = LS(LS_MONKEY_IDLE);
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
        Lara_Col_MonkeySwingSnap(item);
        return;
    }

    if (g_Config.gameplay.enable_monkey_bar_edge_deflect) {
        if (ABS(coll->side_mid.ceiling - coll->side_left2.ceiling)
            > M_MONKEY_CEILING_SHIFT) {
            Lara_Col_Shift(coll);
            item->rot.y += LARA_DEFLECT_ANGLE;
        } else if (
            ABS(coll->side_mid.ceiling - coll->side_right2.ceiling)
            > M_MONKEY_CEILING_SHIFT) {
            Lara_Col_Shift(coll);
            item->rot.y -= LARA_DEFLECT_ANGLE;
        }
    }

    g_Camera.target_elevation = M_CAM_MONKEY_ELEVATION;
    Lara_Col_MonkeySwingSnap(item);
}

#if defined(__DREAMCAST__)
_Static_assert(offsetof(COLL_INFO, side_left2.ceiling) == 52 && offsetof(COLL_INFO, side_right2.ceiling) == 64 && offsetof(COLL_INFO, side_front.ceiling) == 16 && COLL_FRONT == 1, "dc_lara_col_monkey");
// In assembly (creature_sh4.S, dc_lara_col_monkey). TRX_DC_ASMOFF6 bit 262144 turns
// it off.
extern void dc_lara_col_monkey(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyForward(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 262144u) != 0) {
        M_MonkeyForwardC(item, coll);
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
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_ROLL),
        (uint32_t)&g_Input,
        (uint32_t)M_MCSwing,
        (uint32_t)M_MonkeySwingFall,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->speed,
        (uint32_t)M_MCInfo,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_NEG,
        (uint32_t)&coll->coll_type,
        (uint32_t)M_MONKEY_CEILING_SHIFT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_MONKEY_IDLE),
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)Lara_Col_MonkeySwingSnap,
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_edge_deflect,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)LARA_DEFLECT_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)(int32_t)LS(LS_MONKEY_RIGHT),
        (uint32_t)M_MCSide,
        (uint32_t)&lara->move_angle,
        (uint32_t)(-STEPUP_HEIGHT),
    };
    dc_lara_col_monkey(c);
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
        M_MonkeyForwardC(item, coll);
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
                "[colmonkeyfwd-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colmonkeyfwd-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyForward M_MonkeyForwardC
#endif

static void M_MonkeySideC(ITEM *const item, COLL_INFO *const coll)
{
    if (!g_Input.action || !M_CanMonkeySwing(item->pos, item->room_num)) {
        M_MonkeySwingFall(item);
        return;
    }

    item->gravity = false;
    item->fall_speed = 0;
    item->speed = 0;

    const bool is_right = item->current_anim_state == LS(LS_MONKEY_RIGHT);
    const int16_t angle_delta = is_right ? DEG_90 : -DEG_90;

    if (M_TestMonkeySide(item, coll, angle_delta, is_right)) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->move_angle = item->rot.y + angle_delta;
        g_Camera.target_elevation = M_CAM_MONKEY_ELEVATION;
        Lara_Col_MonkeySwingSnap(item);
    } else {
        Item_SwitchToAnim(item, LA(LA_MONKEY_IDLE), 0);
        item->current_anim_state = LS(LS_MONKEY_IDLE);
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
        Lara_Col_MonkeySwingSnap(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_monkey). TRX_DC_ASMOFF6 bit 262144 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeySide(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 262144u) != 0) {
        M_MonkeySideC(item, coll);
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
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_ROLL),
        (uint32_t)&g_Input,
        (uint32_t)M_MCSwing,
        (uint32_t)M_MonkeySwingFall,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->speed,
        (uint32_t)M_MCInfo,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_NEG,
        (uint32_t)&coll->coll_type,
        (uint32_t)M_MONKEY_CEILING_SHIFT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_MONKEY_IDLE),
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)Lara_Col_MonkeySwingSnap,
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_edge_deflect,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)LARA_DEFLECT_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)(int32_t)LS(LS_MONKEY_RIGHT),
        (uint32_t)M_MCSide,
        (uint32_t)&lara->move_angle,
        (uint32_t)(-STEPUP_HEIGHT),
    };
    dc_lara_col_monkey(c);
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
        M_MonkeySideC(item, coll);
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
                "[colmonkeyside-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colmonkeyside-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeySide M_MonkeySideC
#endif

static void M_MonkeyTurnC(ITEM *const item, COLL_INFO *const coll)
{
    if (!g_Input.action || !M_CanMonkeySwing(item->pos, item->room_num)) {
        M_MonkeySwingFall(item);
        return;
    }

    item->gravity = false;
    item->fall_speed = 0;
    item->speed = 0;

    M_GetMonkeyCollisionInfo(item, coll, item->rot.y, -STEPUP_HEIGHT, true);

    Lara_Col_MonkeySwingSnap(item);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_monkey). TRX_DC_ASMOFF6 bit 262144 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 262144u) != 0) {
        M_MonkeyTurnC(item, coll);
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
        2,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_ROLL),
        (uint32_t)&g_Input,
        (uint32_t)M_MCSwing,
        (uint32_t)M_MonkeySwingFall,
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->speed,
        (uint32_t)M_MCInfo,
        (uint32_t)&item->rot.y,
        (uint32_t)NO_BAD_NEG,
        (uint32_t)&coll->coll_type,
        (uint32_t)M_MONKEY_CEILING_SHIFT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_MONKEY_IDLE),
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)Lara_Col_MonkeySwingSnap,
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_edge_deflect,
        (uint32_t)Lara_Col_Shift,
        (uint32_t)LARA_DEFLECT_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)(int32_t)LS(LS_MONKEY_RIGHT),
        (uint32_t)M_MCSide,
        (uint32_t)&lara->move_angle,
        (uint32_t)(-STEPUP_HEIGHT),
    };
    dc_lara_col_monkey(c);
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
        M_MonkeyTurnC(item, coll);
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
                "[colmonkeyturn-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colmonkeyturn-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyTurn M_MonkeyTurnC
#endif

static void M_MonkeyRoll(ITEM *const item, COLL_INFO *const coll)
{
    M_MonkeyForward(item, coll);
}

// clang-format off
REGISTER_LARA_COL(LS_MONKEY_IDLE,       M_MonkeyIdle)
REGISTER_LARA_COL(LS_MONKEY_FORWARD,    M_MonkeyForward)
REGISTER_LARA_COL(LS_MONKEY_LEFT,       M_MonkeySide)
REGISTER_LARA_COL(LS_MONKEY_RIGHT,      M_MonkeySide)
REGISTER_LARA_COL(LS_MONKEY_TURN_LEFT,  M_MonkeyTurn)
REGISTER_LARA_COL(LS_MONKEY_TURN_RIGHT, M_MonkeyTurn)
REGISTER_LARA_COL(LS_MONKEY_ROLL,       M_MonkeyRoll)
// clang-format on
