#include <trx/config.h>
#include <trx/core/utils.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/interpolation.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>
#include <trx/game/rooms/enum.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

// clang-format off
#define M_CAM_MONKEY_ELEVATION  (10 * DEG_1)  // = 1820
#define M_CAM_HANG_ANGLE        0
#define M_CAM_HANG_ELEVATION    (-60 * DEG_1) // = -10920
#define M_CAM_ROLL_STEP         (DEG_1 * 5 / 2) // = 455
#define M_MONKEY_TURN           ((DEG_1 * 1) + LARA_TURN_UNDO) // = 546
// clang-format on

static bool M_CanMonkeySwing(const ITEM *const item)
{
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(
        (XYZ_32) { item->pos.x, MAX_HEIGHT, item->pos.z }, &room_num);
    return (sector->ladder & LADDER_CEILING) != 0;
}

#if defined(__DREAMCAST__)
static int32_t M_MKSwing(const ITEM *const item)
{
    return M_CanMonkeySwing(item) ? 1 : 0;
}
#endif

static void M_MonkeyIdleC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    if (M_CanMonkeySwing(item)) {
        if (!g_Input.action || item->hit_points <= 0) {
            return;
        }
        g_Camera.target_angle = M_CAM_HANG_ANGLE;
        g_Camera.target_elevation = M_CAM_HANG_ELEVATION;
    }

    if (g_Config.gameplay.look_mode != LOOK_MODE_RESTRICTED && g_Input.look) {
        Lara_Look_UpDown();
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_monkey). TRX_DC_ASMOFF6 bit 8192 turns
// it off.
extern void dc_lara_monkey(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8192u) != 0) {
        M_MonkeyIdleC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !g_Input.look;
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
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)M_MKSwing,
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)M_CAM_HANG_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_HANG_ELEVATION,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_MONKEY_FORWARD),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_MONKEY_TURN,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_LEFT),
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_shimmy_turn,
        (uint32_t)(int32_t)LS(LS_MONKEY_TURN_LEFT),
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)M_CAM_ROLL_STEP,
    };
    dc_lara_monkey(c);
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
                "[monkeyidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[monkeyidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyIdle M_MonkeyIdleC
#endif

static void M_MonkeyForwardC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->move_angle = item->rot.y;

    if (g_Input.forward) {
        item->goal_anim_state = LS(LS_MONKEY_FORWARD);
    } else {
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
    }

    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -M_MONKEY_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, +M_MONKEY_TURN);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_monkey). TRX_DC_ASMOFF6 bit 8192 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyForward(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8192u) != 0) {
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
    const uint32_t c[31] = {
        (uint32_t)item,
        1,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)M_MKSwing,
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)M_CAM_HANG_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_HANG_ELEVATION,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_MONKEY_FORWARD),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_MONKEY_TURN,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_LEFT),
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_shimmy_turn,
        (uint32_t)(int32_t)LS(LS_MONKEY_TURN_LEFT),
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)M_CAM_ROLL_STEP,
    };
    dc_lara_monkey(c);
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
                "[monkeyfwd-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[monkeyfwd-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyForward M_MonkeyForwardC
#endif

static void M_MonkeyShimmyC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
        return;
    }

    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.target_elevation = M_CAM_MONKEY_ELEVATION;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->current_anim_state == LS(LS_MONKEY_LEFT)) {
        lara->move_angle = item->rot.y - DEG_90;
    } else {
        lara->move_angle = item->rot.y + DEG_90;
    }

    const bool stop = item->current_anim_state == LS(LS_MONKEY_LEFT)
        ? !g_Input.step_left
        : !g_Input.step_right;
    if (stop) {
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
    }

    if (g_Config.gameplay.enable_monkey_bar_shimmy_turn) {
        if (g_Input.left) {
            lara->turn_rate -= LARA_TURN_RATE;
            CLAMPL(lara->turn_rate, -M_MONKEY_TURN);
        } else if (g_Input.right) {
            lara->turn_rate += LARA_TURN_RATE;
            CLAMPG(lara->turn_rate, +M_MONKEY_TURN);
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_monkey). TRX_DC_ASMOFF6 bit 8192 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyShimmy(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8192u) != 0) {
        M_MonkeyShimmyC(item, coll);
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
        2,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)M_MKSwing,
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)M_CAM_HANG_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_HANG_ELEVATION,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_MONKEY_FORWARD),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_MONKEY_TURN,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_LEFT),
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_shimmy_turn,
        (uint32_t)(int32_t)LS(LS_MONKEY_TURN_LEFT),
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)M_CAM_ROLL_STEP,
    };
    dc_lara_monkey(c);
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
        M_MonkeyShimmyC(item, coll);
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
                "[monkeyshimmy-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[monkeyshimmy-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyShimmy M_MonkeyShimmyC
#endif

static void M_MonkeyTurnC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.target_elevation = M_CAM_MONKEY_ELEVATION;

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_MONKEY_IDLE);
        return;
    }

    if (item->current_anim_state == LS(LS_MONKEY_TURN_LEFT)) {
        item->rot.y -= LARA_LEAN_RATE;
        if (!g_Input.left) {
            item->goal_anim_state = LS(LS_MONKEY_IDLE);
        }
    } else {
        item->rot.y += LARA_LEAN_RATE;
        if (!g_Input.right) {
            item->goal_anim_state = LS(LS_MONKEY_IDLE);
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_monkey). TRX_DC_ASMOFF6 bit 8192 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8192u) != 0) {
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
    const uint32_t c[31] = {
        (uint32_t)item,
        3,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)M_MKSwing,
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)M_CAM_HANG_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_HANG_ELEVATION,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_MONKEY_FORWARD),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_MONKEY_TURN,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_LEFT),
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_shimmy_turn,
        (uint32_t)(int32_t)LS(LS_MONKEY_TURN_LEFT),
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)M_CAM_ROLL_STEP,
    };
    dc_lara_monkey(c);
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
                "[monkeyturn-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[monkeyturn-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyTurn M_MonkeyTurnC
#endif

static void M_MonkeyRollC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    item->goal_anim_state = LS(LS_MONKEY_IDLE);
    g_Camera.target_elevation = M_CAM_MONKEY_ELEVATION;
    if (Item_TestFrameEqual(item, -1)) {
        item->rot.y += DEG_180;
        Interpolation_RememberItem(item);
    } else {
        g_Camera.target_angle = Item_GetRelativeFrame(item) * M_CAM_ROLL_STEP;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_monkey). TRX_DC_ASMOFF6 bit 8192 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_MonkeyRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8192u) != 0) {
        M_MonkeyRollC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestFrameEqual(item, -1);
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
        4,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)M_MKSwing,
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)M_CAM_HANG_ANGLE,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_HANG_ELEVATION,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_IDLE),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_MONKEY_FORWARD),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_MONKEY_TURN,
        (uint32_t)(int32_t)M_CAM_MONKEY_ELEVATION,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_MONKEY_LEFT),
        (uint32_t)&g_Config.gameplay.enable_monkey_bar_shimmy_turn,
        (uint32_t)(int32_t)LS(LS_MONKEY_TURN_LEFT),
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)M_CAM_ROLL_STEP,
    };
    dc_lara_monkey(c);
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
        M_MonkeyRollC(item, coll);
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
                "[monkeyroll-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[monkeyroll-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_MonkeyRoll M_MonkeyRollC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_MONKEY_IDLE,       M_MonkeyIdle)
REGISTER_LARA_STATE(LS_MONKEY_FORWARD,    M_MonkeyForward)
REGISTER_LARA_STATE(LS_MONKEY_LEFT,       M_MonkeyShimmy)
REGISTER_LARA_STATE(LS_MONKEY_RIGHT,      M_MonkeyShimmy)
REGISTER_LARA_STATE(LS_MONKEY_TURN_LEFT,  M_MonkeyTurn)
REGISTER_LARA_STATE(LS_MONKEY_TURN_RIGHT, M_MonkeyTurn)
REGISTER_LARA_STATE(LS_MONKEY_ROLL,       M_MonkeyRoll)
// clang-format on
