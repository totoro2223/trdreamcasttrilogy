#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/sound.h>
#include <trx/version.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
#endif

// clang-format off
#define M_SCREAM_SPEED          (DAMAGE_START + DAMAGE_LENGTH) // = 154
#define M_JUMP_TURN             ((DEG_1 * 1) + LARA_TURN_UNDO) // = 546
#define M_FAST_FALL_SPEED       (FAST_FALL_SPEED + 3)          // = 131
#define M_SWING_FAST_FALL_SPEED (M_FAST_FALL_SPEED + 2)        // = 133
#define M_CAM_BACK_JUMP_ANGLE   (135 * DEG_1)                  // = 24570
#define M_CAM_REACH_ANGLE       (85 * DEG_1)                   // = 15470
#define M_CAM_ZIPLINE_ANGLE     (70 * DEG_1)                   // = 12740
#define M_LF_NEUTRAL_TWIST_WADE_SPLASH -5
// clang-format on

static void M_CompressC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->water_status != LWS_WADE) {
        if (g_Input.forward
            && Lara_FloorFront(item, item->rot.y, STEP_L) >= -STEPUP_HEIGHT) {
            item->goal_anim_state = LS(LS_JUMP_FORWARD);
            lara->move_angle = item->rot.y;
        } else if (
            g_Input.left
            && Lara_FloorFront(item, item->rot.y - DEG_90, STEP_L)
                >= -STEPUP_HEIGHT) {
            item->goal_anim_state = LS(LS_JUMP_LEFT);
            lara->move_angle = item->rot.y - DEG_90;
        } else if (
            g_Input.right
            && Lara_FloorFront(item, item->rot.y + DEG_90, STEP_L)
                >= -STEPUP_HEIGHT) {
            item->goal_anim_state = LS(LS_JUMP_RIGHT);
            lara->move_angle = item->rot.y + DEG_90;
        } else if (
            g_Input.back
            && Lara_FloorFront(item, item->rot.y + DEG_180, STEP_L)
                >= -STEPUP_HEIGHT) {
            item->goal_anim_state = LS(LS_JUMP_BACK);
            lara->move_angle = item->rot.y + DEG_180;
        } else if (
            g_Input.roll && g_Config.gameplay.enable_alternative_turns
            && Lara_State_IsResponsive(LA_STAND_TO_JUMP)) {
            item->goal_anim_state = LS(LS_RESPONSIVE);
        }
    }

    if (item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_compress). TRX_DC_ASMOFF5 bit 256 turns
// it off.
extern void dc_lara_compress(const uint32_t *c);

static void M_Compress(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 256u) != 0) {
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
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&g_Input,
        (uint32_t)Lara_FloorFront,
        (uint32_t)&item->rot.y,
        (uint32_t)STEP_L,
        (uint32_t)(-STEPUP_HEIGHT),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&lara->move_angle,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)(int32_t)LS(LS_JUMP_RIGHT),
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)&g_Config.gameplay.enable_alternative_turns,
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_STAND_TO_JUMP,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
    };
    dc_lara_compress(c);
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
                "[compress-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[compress-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Compress M_CompressC
#endif

static void M_UpJumpC(ITEM *const item, COLL_INFO *const coll)
{
    const int16_t fast_speed =
        (g_Config.gameplay.enable_swing_cancel && g_TRVersion != 2)
        ? M_SWING_FAST_FALL_SPEED
        : M_FAST_FALL_SPEED;
    if (item->fall_speed > fast_speed) {
        item->goal_anim_state = LS(LS_FAST_FALL);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_check). TRX_DC_ASMOFF5 bit 16384 turns
// it off.
extern void dc_lara_fast_check(const uint32_t *c);

static void M_UpJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 16384u) != 0) {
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
    const uint32_t c[10] = {
        0,
        0,
        0,
        0,
        0,
        (uint32_t)&item->fall_speed,
        (uint32_t)((g_Config.gameplay.enable_swing_cancel && g_TRVersion != 2) ? M_SWING_FAST_FALL_SPEED : M_FAST_FALL_SPEED),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)-32768,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
    };
    dc_lara_fast_check(c);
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
                "[upjump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[upjump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UpJump M_UpJumpC
#endif

static void M_NeutralJumpRollC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    if (g_Input.jump && g_Input.roll) {
        item->goal_anim_state = LS(LS_RESPONSIVE);
    } else if (g_Input.jump) {
        item->goal_anim_state = LS(LS_COMPRESS);
    } else if (g_Input.roll) {
        item->goal_anim_state = LS(LS_ROLL);
    } else {
        if (Item_TestFrameEqual(item, M_LF_NEUTRAL_TWIST_WADE_SPLASH)) {
            Lara_Col_WadeSplash(item);
        }
        item->goal_anim_state = LS(LS_STOP);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_neutral_roll). TRX_DC_ASMOFF5 bit 262144 turns
// it off.
extern void dc_lara_neutral_roll(const uint32_t *c);

static void M_NeutralJumpRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 262144u) != 0) {
        M_NeutralJumpRollC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestFrameEqual(item, M_LF_NEUTRAL_TWIST_WADE_SPLASH);
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[11] = {
        (uint32_t)item,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)(int32_t)LS(LS_COMPRESS),
        (uint32_t)(int32_t)LS(LS_ROLL),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_LF_NEUTRAL_TWIST_WADE_SPLASH,
        (uint32_t)Lara_Col_WadeSplash,
        (uint32_t)(int32_t)LS(LS_STOP),
    };
    dc_lara_neutral_roll(c);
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
                "[neutralroll-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[neutralroll-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_NeutralJumpRoll M_NeutralJumpRollC
#endif

static void M_ForwardJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->goal_anim_state == LS(LS_SWAN_DIVE)
        || item->goal_anim_state == LS(LS_REACH)) {
        item->goal_anim_state = LS(LS_JUMP_FORWARD);
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->goal_anim_state != LS(LS_DEATH)
        && item->goal_anim_state != LS(LS_STOP)
        && item->goal_anim_state != LS(LS_RUN)) {
        if (g_Input.action && lara->gun_status == LGS_ARMLESS) {
            item->goal_anim_state = LS(LS_REACH);
        }
        if (g_Config.gameplay.enable_jump_twists
            && (g_Input.roll || g_Input.back)) {
            item->goal_anim_state = LS(LS_TWIST);
        }
        if (g_Input.slow && lara->gun_status == LGS_ARMLESS) {
            item->goal_anim_state = LS(LS_SWAN_DIVE);
        }
        if (item->fall_speed > M_FAST_FALL_SPEED) {
            item->goal_anim_state = LS(LS_FAST_FALL);
        }
    }

    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -M_JUMP_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, +M_JUMP_TURN);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_forward_jump). TRX_DC_ASMOFF5 bit 512 turns
// it off.
extern void dc_lara_forward_jump(const uint32_t *c);

static void M_ForwardJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 512u) != 0) {
        M_ForwardJumpC(item, coll);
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
    const uint32_t c[18] = {
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_SWAN_DIVE),
        (uint32_t)(int32_t)LS(LS_REACH),
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)&g_Input,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&g_Config.gameplay.enable_jump_twists,
        (uint32_t)(int32_t)LS(LS_TWIST),
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)M_JUMP_TURN,
    };
    dc_lara_forward_jump(c);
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
                "[fwdjump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[fwdjump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ForwardJump M_ForwardJumpC
#endif

static void M_BackJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (!Item_TestAnimEqual(item, LA(LA_HANG_TO_JUMP_BACK))) {
        g_Camera.target_angle = M_CAM_BACK_JUMP_ANGLE;
    }
    if (item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
        return;
    }

    if (item->goal_anim_state == LS(LS_RUN)) {
        item->goal_anim_state = LS(LS_STOP);
    } else if (
        g_Config.gameplay.enable_jump_twists
        && (g_Input.forward || g_Input.roll)
        && item->goal_anim_state != LS(LS_STOP)) {
        item->goal_anim_state = LS(LS_TWIST);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_back_jump). TRX_DC_ASMOFF5 bit 1024 turns
// it off.
extern void dc_lara_back_jump(const uint32_t *c);

static void M_BackJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1024u) != 0) {
        M_BackJumpC(item, coll);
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
    const uint32_t c[14] = {
        (uint32_t)item,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_HANG_TO_JUMP_BACK),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_BACK_JUMP_ANGLE,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&g_Config.gameplay.enable_jump_twists,
        (uint32_t)&g_Input,
        (uint32_t)(int32_t)LS(LS_TWIST),
    };
    dc_lara_back_jump(c);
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
        M_BackJumpC(item, coll);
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
                "[backjump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[backjump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_BackJump M_BackJumpC
#endif

static void M_SideJumpC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
        return;
    }

    // TODO: unused animation transition, perhaps look at restoring
    const bool twist_input = item->current_anim_state == LS(LS_JUMP_LEFT)
        ? g_Input.right
        : g_Input.left;
    if (g_Config.gameplay.enable_jump_twists && twist_input
        && item->goal_anim_state != LS(LS_STOP)) {
        item->goal_anim_state = LS(LS_TWIST);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_side_jump). TRX_DC_ASMOFF5 bit 2048 turns
// it off.
extern void dc_lara_side_jump(const uint32_t *c);

static void M_SideJump(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2048u) != 0) {
        M_SideJumpC(item, coll);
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
    const uint32_t c[10] = {
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_JUMP_LEFT),
        (uint32_t)&g_Input,
        (uint32_t)&g_Config.gameplay.enable_jump_twists,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_TWIST),
    };
    dc_lara_side_jump(c);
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
        M_SideJumpC(item, coll);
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
                "[sidejump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[sidejump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SideJump M_SideJumpC
#endif

static void M_FallBackC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
        return;
    }

    const LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.action && lara->gun_status == LGS_ARMLESS) {
        item->goal_anim_state = LS(LS_REACH);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fall_back). TRX_DC_ASMOFF5 bit 4096 turns
// it off.
extern void dc_lara_fall_back(const uint32_t *c);

static void M_FallBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 4096u) != 0) {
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
    const uint32_t c[8] = {
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)&g_Input,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)LS(LS_REACH),
    };
    dc_lara_fall_back(c);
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
                "[fallback-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[fallback-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FallBack M_FallBackC
#endif

static void M_ReachC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_REACH_ANGLE;
    if (item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_check). TRX_DC_ASMOFF5 bit 8192 turns
// it off.

static void M_Reach(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 8192u) != 0) {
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
    const uint32_t c[10] = {
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_REACH_ANGLE,
        0,
        0,
        0,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)-32768,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
    };
    dc_lara_fast_check(c);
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
                "[reach-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[reach-verify] %u runs, %u bad", (unsigned)runs,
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
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    if (item->fall_speed > M_FAST_FALL_SPEED
        && item->goal_anim_state != LS(LS_DIVE)) {
        item->goal_anim_state = LS(LS_FAST_DIVE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_check). TRX_DC_ASMOFF5 bit 32768 turns
// it off.

static void M_SwanDive(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 32768u) != 0) {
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
    const uint32_t c[10] = {
        0,
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        0x10,
        0x08,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)(int32_t)LS(LS_FAST_DIVE),
    };
    dc_lara_fast_check(c);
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
                "[swandive-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[swandive-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SwanDive M_SwanDiveC
#endif

static void M_FastDiveC(ITEM *item, COLL_INFO *coll)
{
    if (g_Config.gameplay.enable_jump_twists && g_Input.roll
        && item->goal_anim_state == LS(LS_FAST_DIVE)) {
        item->goal_anim_state = LS(LS_TWIST);
    }
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    item->speed = item->speed * 95 / 100;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_dive). TRX_DC_ASMOFF5 bit 65536 turns
// it off.
extern void dc_lara_fast_dive(const uint32_t *c);

static void M_FastDive(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 65536u) != 0) {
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
    const uint32_t c[7] = {
        (uint32_t)&g_Config.gameplay.enable_jump_twists,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_DIVE),
        (uint32_t)(int32_t)LS(LS_TWIST),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->speed,
    };
    dc_lara_fast_dive(c);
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
                "[fastdive-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[fastdive-verify] %u runs, %u bad", (unsigned)runs,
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
    item->speed = item->speed * 95 / 100;
    const bool scream = g_TRVersion == 1 ? (item->fall_speed >= M_SCREAM_SPEED)
                                         : (item->fall_speed == M_SCREAM_SPEED);
    if (scream && !g_Config.debug.enable_invulnerability) {
        Sound_Effect(SFX_LARA_FALL, &item->pos, SPM_NORMAL);
    }

    if (Item_TestAnimEqual(item, LA(LA_POLE_FALL))
        && Item_TestFrameEqual(item, -2)) {
        Lara_GetLaraInfo()->gun_status = LGS_ARMLESS;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_fall). TRX_DC_ASMOFF5 bit 131072 turns
// it off.
extern void dc_lara_fast_fall(const uint32_t *c);

static void M_FastFall(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 131072u) != 0) {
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
    const uint32_t c[15] = {
        (uint32_t)item,
        (uint32_t)&item->speed,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)&item->fall_speed,
        (uint32_t)M_SCREAM_SPEED,
        (uint32_t)&g_Config.debug.enable_invulnerability,
        (uint32_t)Sound_Effect,
        (uint32_t)SFX_LARA_FALL,
        (uint32_t)&item->pos,
        (uint32_t)SPM_NORMAL,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_POLE_FALL),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
    };
    dc_lara_fast_fall(c);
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
                "[fastfall-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[fastfall-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_FastFall M_FastFallC
#endif

static void M_ZiplineC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_ZIPLINE_ANGLE;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_check). TRX_DC_ASMOFF5 bit 524288 turns
// it off.

static void M_Zipline(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 524288u) != 0) {
        M_ZiplineC(item, coll);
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
    const uint32_t c[10] = {
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_ZIPLINE_ANGLE,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
    };
    dc_lara_fast_check(c);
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
        M_ZiplineC(item, coll);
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
                "[zipline-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[zipline-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Zipline M_ZiplineC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_COMPRESS,     M_Compress)
REGISTER_LARA_STATE(LS_JUMP_UP,      M_UpJump)
REGISTER_LARA_STATE(LS_NEUTRAL_ROLL, M_NeutralJumpRoll)
REGISTER_LARA_STATE(LS_JUMP_FORWARD, M_ForwardJump)
REGISTER_LARA_STATE(LS_JUMP_BACK,    M_BackJump)
REGISTER_LARA_STATE(LS_JUMP_RIGHT,   M_SideJump)
REGISTER_LARA_STATE(LS_JUMP_LEFT,    M_SideJump)
REGISTER_LARA_STATE(LS_FALL_BACK,    M_FallBack)
REGISTER_LARA_STATE(LS_REACH,        M_Reach)
REGISTER_LARA_STATE(LS_SWAN_DIVE,    M_SwanDive)
REGISTER_LARA_STATE(LS_FAST_DIVE,    M_FastDive)
REGISTER_LARA_STATE(LS_FAST_FALL,    M_FastFall)
REGISTER_LARA_STATE(LS_ZIPLINE,      M_Zipline)
// clang-format on
