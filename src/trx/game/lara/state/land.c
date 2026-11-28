#include <trx/config.h>
#include <trx/core/log.h>
#include <trx/game/camera.h>
#include <trx/game/demo.h>
#include <trx/game/gun.h>
#include <trx/game/input.h>
#include <trx/game/interpolation.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/random.h>
#include <trx/game/rooms.h>
#include <trx/version.h>

#include <stddef.h>
#include <string.h>

// clang-format off
#define M_WALK_DIST                104
#define M_WALK_BACK_DIST           140
#define M_SIDE_STEP_DIST           148
#define M_LF_ROLL                  2
#define M_CANCEL_POSE_TIME         (10 * LOGIC_FPS)               // = 300
#define M_CANCEL_POSE_CHANCE       0x40                           // = 64
#define M_FAST_TURN                ((DEG_1 * 6) + LARA_TURN_UNDO) // = 1456
#define M_FAST_FALL_SPEED          (FAST_FALL_SPEED + 3)          // = 131
#define M_SPRINT_TURN_RATE         ((DEG_1 * 2) + 45)             // = 409
#define M_SPRINT_TURN_MAX          (DEG_1 * 4)                    // = 728
#define M_SPRINT_LEAN_MAX          (DEG_1 * 16)                   // = 2192
#define M_CAM_SLIDE_ELEVATION      (-45 * DEG_1)                  // = -8190
#define M_CAM_PUSH_BLOCK_ANGLE_1_3 (35 * DEG_1)                   // = 6370
#define M_CAM_PUSH_BLOCK_ANGLE_4   (90 * DEG_1)                   // = 16380
#define M_CAM_PUSH_BLOCK_ELEVATION (-25 * DEG_1)                  // = -4550
#define M_CAM_PP_READY_ANGLE       (75 * DEG_1)                   // = 13650
#define M_CAM_PICKUP_ANGLE         (-130 * DEG_1)                 // = -23660
#define M_CAM_PICKUP_ELEVATION     (-15 * DEG_1)                  // = -2730
#define M_CAM_PICKUP_DISTANCE      WALL_L                         // = 1024
#define M_CAM_SWITCH_ON_ANGLE      (80 * DEG_1)                   // = 14560
#define M_CAM_SWITCH_ON_ELEVATION  (-25 * DEG_1)                  // = -4550
#define M_CAM_SWITCH_ON_DISTANCE   WALL_L                         // = 1024
#define M_CAM_SWITCH_ON_SPEED      6
#define M_CAM_USE_KEY_ANGLE        (-M_CAM_SWITCH_ON_ANGLE)       // = -14560
#define M_CAM_USE_KEY_ELEVATION    M_CAM_SWITCH_ON_ELEVATION      // = -4550
#define M_CAM_USE_KEY_DISTANCE     WALL_L                         // = 1024
#define M_CAM_SPECIAL_ANGLE        (170 * DEG_1)                  // = 30940
#define M_CAM_SPECIAL_ELEVATION    (-25 * DEG_1)                  // = -4550
#define M_CAM_SPECIAL_DISTANCE     (2 * WALL_L)                   // = 2048
#define M_CAM_POSE_RIGHT_ANGLE     M_CAM_SPECIAL_ANGLE            // = 30940
#define M_CAM_POSE_LEFT_ANGLE     -M_CAM_SPECIAL_ANGLE            // = -30940
#define M_CAM_QUICK_TURN_STEP      (5 * DEG_1)                    // = 910
// clang-format on

static bool m_JumpPermitted = true;
static const int16_t m_JumpLockFrames[JUMP_LOCK_NUMBER_OF] = {
    // clang-format off
    [JUMP_LOCK_LEGACY]   = 4,
    [JUMP_LOCK_TUNED]    = 2,
    [JUMP_LOCK_DISABLED] = 19,
    // clang-format on
};

static bool M_CanPose(void)
{
    if (g_Config.gameplay.idle_pose_timeout == 0) {
        return false;
    }

    const LARA_INFO *const lara = Lara_GetLaraInfo();
    return !g_Input.draw && !g_Input.look && lara->hit_direction == DIR_UNKNOWN
        && lara->gun_status == LGS_ARMLESS
        && lara->water_status == LWS_ABOVE_WATER && !g_Input.use_flare
        && !lara->flare.control && !Lara_Vehicle_IsMounted();
}

static bool M_ShouldStopPosing(void)
{
    return !M_CanPose() || g_Input.forward || g_Input.back || g_Input.left
        || g_Input.right || g_Input.step_left || g_Input.step_right
        || g_Input.jump || g_Input.action;
}

static void M_DefaultC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
}

#if defined(__DREAMCAST__)
_Static_assert(sizeof(CAMERA_MODE) == 4 && sizeof(CAMERA_TYPE) == 4 && sizeof(CAMERA_FLAGS) == 4, "dc_lara_act");
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern void dc_lara_act(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Default(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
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
    const uint32_t c[40] = {
        (uint32_t)item,
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        0,
        (uint32_t)&g_Camera.target_elevation,
        0,
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
                "[actdefault-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actdefault-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Default M_DefaultC
#endif

static void M_PullUpC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    if (g_Input.forward && Item_TestAnimEqual(item, LA(LA_CLIMB_2CLICK_END))) {
        item->goal_anim_state = LS(LS_RUN);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PullUp(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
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
    const uint32_t c[40] = {
        (uint32_t)item,
        9,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        0,
        (uint32_t)&g_Camera.target_elevation,
        0,
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
                "[actpullup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actpullup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PullUp M_PullUpC
#endif

// The PS1 release lets Lara look up and down while she walks, runs or
// sprints, which takes away the forward input and stops her. Its demos depend
// on it.
static void M_LookWhileMoving(void)
{
    if (Demo_UsesPS1Rules() && g_Input.look) {
        Lara_Look_UpDown();
    }
}

static void M_WalkC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->interact_target.is_moving) {
        return;
    }

    M_LookWhileMoving();
    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -LARA_SLOW_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, +LARA_SLOW_TURN);
    }

    if (g_Input.forward) {
        if (lara->water_status == LWS_WADE) {
            item->goal_anim_state = LS(LS_WADE);
        } else if (g_Input.slow) {
            item->goal_anim_state = LS(LS_WALK);
        } else {
            if (g_Config.gameplay.fix_walk_run_jump) {
                m_JumpPermitted = true;
            }
            item->goal_anim_state = LS(LS_RUN);
        }
    } else {
        item->goal_anim_state = LS(LS_STOP);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_walk). The game roles are the first
// bits of the input's first word. TRX_DC_ASMOFF4 bit 524288 turns it off.
extern uint32_t g_DC_AsmOff4;
extern void dc_lara_walk(const uint32_t *c);

static void M_Walk(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 524288) != 0) {
        M_WalkC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    // Run both from the same start, the C's result kept: what each leaves.
    const bool check = !(Demo_UsesPS1Rules() && g_Input.look);
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    const bool jump0 = m_JumpPermitted;
    #endif
    const uint32_t c[16] = {
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&lara->interact_target.is_moving,
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&lara->water_status,
        (uint32_t)&g_Config.gameplay.fix_walk_run_jump,
        (uint32_t)&m_JumpPermitted,
        (uint32_t)M_LookWhileMoving,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_WADE),
        (uint32_t)(int32_t)LS(LS_WALK),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)LWS_WADE,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_SLOW_TURN,
    };
    dc_lara_walk(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        const int16_t goal1 = item->goal_anim_state;
        const int16_t turn1 = lara->turn_rate;
        const bool jump1 = m_JumpPermitted;
        item->goal_anim_state = goal0;
        lara->turn_rate = turn0;
        m_JumpPermitted = jump0;
        M_WalkC(item, coll);
        INPUT_STATE bits = {};
        bits.forward = bits.left = bits.right = bits.slow = 1;
        if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate
             || jump1 != m_JumpPermitted || bits.any[0] != 0x4d)
            && bad++ < 6) {
            LOG_WARNING(
                "[walk-verify] MISMATCH goal %d/%d turn %d/%d jump %d/%d",
                goal1, item->goal_anim_state, turn1, lara->turn_rate, jump1,
                m_JumpPermitted);
        }
        if (++runs % 300 == 0) {
            LOG_WARNING(
                "[walk-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Walk M_WalkC
#endif

static LARA_STATE_SLOT M_GetRunToCrouchState(void)
{
    return LS(
        g_Config.gameplay.enable_responsive_crawl ? LS_CROUCH_IDLE : LS_STOP);
}

static bool M_RequestSprint(LARA_INFO *const lara)
{
    if (g_Config.gameplay.enable_toggle_sprint) {
        if (g_InputDB.sprint) {
            lara->sprinting = !lara->sprinting;
        }
        return lara->sprinting;
    } else {
        lara->sprinting = false;
        return g_Input.sprint;
    }
}

static bool M_RequestDuck(LARA_INFO *const lara)
{
    if (g_Config.gameplay.enable_toggle_crouch) {
        if (g_InputDB.crouch) {
            lara->crouching = true;
        }
        return lara->crouching;
    } else {
        lara->crouching = false;
        return g_Input.crouch;
    }
}

static bool M_RequestRunToCrouch(LARA_INFO *const lara)
{
    return (lara->gun_status == LGS_ARMLESS || !Gun_IsRifleType(lara->gun_type))
        && M_RequestDuck(lara);
}

static void M_RunC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_DEATH);
        return;
    }

    if (g_Input.roll) {
        Lara_Col_WadeSplash(item);
        item->current_anim_state = LS(LS_ROLL);
        item->goal_anim_state = LS(LS_STOP);
        Item_SwitchToAnim(item, LA(LA_ROLL_START), M_LF_ROLL);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const bool sprint_requested = M_RequestSprint(lara);
    if ((item->hit_points <= 0 || lara->sprint_timer <= 0
         || lara->water_status == LWS_WADE || !g_Config.gameplay.enable_sprint)
        && g_Config.gameplay.enable_toggle_sprint) {
        lara->sprinting = false;
    }

    if (sprint_requested && g_Config.gameplay.enable_sprint
        && item->current_anim_state == LS(LS_RUN) && lara->sprint_timer > 0
        && (!g_Config.gameplay.fix_wade_sprint
            || lara->water_status != LWS_WADE)
        && (g_Config.gameplay.enable_responsive_sprint
            || lara->sprint_timer == LARA_MAX_SPRINT)) {
        item->goal_anim_state = LS(LS_SPRINT);
        return;
    }

    if (M_RequestRunToCrouch(lara)) {
        item->goal_anim_state = M_GetRunToCrouchState();
        return;
    }

    M_LookWhileMoving();
    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -M_FAST_TURN);
        item->rot.z -= LARA_LEAN_RATE;
        CLAMPL(item->rot.z, -LARA_LEAN_MAX);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, +M_FAST_TURN);
        item->rot.z += LARA_LEAN_RATE;
        CLAMPG(item->rot.z, +LARA_LEAN_MAX);
    }

    const bool responsive_jumping =
        g_Config.gameplay.enable_tr2_jumping && Lara_State_IsResponsive(LA_RUN);
    if (responsive_jumping) {
        const int16_t unlock_frame =
            m_JumpLockFrames[g_Config.gameplay.jump_lock_mode];
        if (Item_TestAnimEqual(item, LA(LA_RUN_START))) {
            m_JumpPermitted =
                g_Config.gameplay.jump_lock_mode == JUMP_LOCK_DISABLED;
        } else if (
            !Item_TestAnimEqual(item, LA(LA_RUN))
            || Item_TestFrameEqual(item, unlock_frame)) {
            m_JumpPermitted = true;
        }
    } else {
        m_JumpPermitted = true;
    }

    if (g_Input.jump && m_JumpPermitted && !item->gravity) {
        item->goal_anim_state =
            LS(responsive_jumping ? LS_RESPONSIVE : LS_JUMP_FORWARD);
    } else if (g_Input.forward) {
        if (lara->water_status == LWS_WADE) {
            item->goal_anim_state = LS(LS_WADE);
        } else if (g_Input.slow) {
            item->goal_anim_state = LS(LS_WALK);
        } else {
            item->goal_anim_state = LS(LS_RUN);
        }
    } else {
        item->goal_anim_state = LS(LS_STOP);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_run). TRX_DC_ASMOFF4 bit 1048576
// turns it off.
extern void dc_lara_run(const uint32_t *c);
_Static_assert(
    sizeof(LARA_WATER_STATE) == 4 && sizeof(LARA_GUN_STATE) == 4
        && sizeof(LARA_GUN_TYPE) == 4 && sizeof(JUMP_LOCK_MODE) == 4,
    "dc_lara_run");

static void M_Run(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 1048576) != 0) {
        M_RunC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const bool check =
        !g_Input.roll && !(Demo_UsesPS1Rules() && g_Input.look);
    const ITEM item0 = *item;
    const LARA_INFO lara0 = *lara;
    const bool jump0 = m_JumpPermitted;
    #endif
    const uint32_t c[51] = {
        (uint32_t)item,
        0,
        (uint32_t)&g_Input,
        (uint32_t)&g_InputDB,
        (uint32_t)&g_Config.gameplay.enable_toggle_sprint,
        (uint32_t)&g_Config.gameplay.enable_sprint,
        (uint32_t)&g_Config.gameplay.fix_wade_sprint,
        (uint32_t)&g_Config.gameplay.enable_responsive_sprint,
        (uint32_t)&g_Config.gameplay.enable_tr2_jumping,
        (uint32_t)&g_Config.gameplay.jump_lock_mode,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&g_Config.gameplay.enable_responsive_crawl,
        (uint32_t)Lara_Col_WadeSplash,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ROLL_START),
        (uint32_t)(int32_t)LS(LS_ROLL),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_SPRINT),
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)(int32_t)LS(LS_WADE),
        (uint32_t)(int32_t)LS(LS_WALK),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_LookWhileMoving,
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_RUN,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_RUN_START),
        (uint32_t)(int32_t)LA(LA_RUN),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)m_JumpLockFrames,
        (uint32_t)&m_JumpPermitted,
        (uint32_t)Gun_IsRifleType,
        (uint32_t)LWS_WADE,
        (uint32_t)LARA_MAX_SPRINT,
        (uint32_t)JUMP_LOCK_DISABLED,
        (uint32_t)&lara->sprinting,
        (uint32_t)&lara->sprint_timer,
        (uint32_t)&lara->water_status,
        (uint32_t)&lara->gun_status,
        (uint32_t)&lara->gun_type,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->rot.z,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->gravity,
        (uint32_t)LGS_ARMLESS,
    };
    dc_lara_run(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        item1 = *item;
        lara1 = *lara;
        const bool jump1 = m_JumpPermitted;
        *item = item0;
        *lara = lara0;
        m_JumpPermitted = jump0;
        M_RunC(item, coll);
        if ((memcmp(&item1, item, sizeof(ITEM)) != 0
             || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
             || jump1 != m_JumpPermitted)
            && bad++ < 6) {
            LOG_WARNING(
                "[run-verify] MISMATCH goal %d/%d turn %d/%d lean %d/%d "
                "jump %d/%d sprint %d/%d",
                item1.goal_anim_state, item->goal_anim_state, lara1.turn_rate,
                lara->turn_rate, item1.rot.z, item->rot.z, jump1,
                m_JumpPermitted, lara1.sprinting, lara->sprinting);
        }
        if (++runs % 300 == 0) {
            LOG_WARNING(
                "[run-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Run M_RunC
#endif

static void M_WadeC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->sprinting = false;

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    g_Camera.target_elevation = CAM_WADE_ELEVATION;

    const ROOM *const room = Room_Get(item->room_num);
    if (room->flags.swamp) {
        if (g_Input.left) {
            lara->turn_rate -= LARA_TURN_RATE;
            CLAMPL(lara->turn_rate, -LARA_SLOW_TURN);
            item->rot.z -= LARA_LEAN_RATE;
            CLAMPL(item->rot.z, -LARA_LEAN_MAX / 2);
        } else if (g_Input.right) {
            lara->turn_rate += LARA_TURN_RATE;
            CLAMPG(lara->turn_rate, LARA_SLOW_TURN);
            item->rot.z += LARA_LEAN_RATE;
            CLAMPG(item->rot.z, LARA_LEAN_MAX / 2);
        }

        if (g_Input.forward) {
            item->goal_anim_state = LS(LS_WADE);
        } else {
            item->goal_anim_state = LS(LS_STOP);
        }
    } else {
        if (g_Input.left) {
            lara->turn_rate -= LARA_TURN_RATE;
            CLAMPL(lara->turn_rate, -M_FAST_TURN);
            item->rot.z -= LARA_LEAN_RATE;
            CLAMPL(item->rot.z, -LARA_LEAN_MAX);
        } else if (g_Input.right) {
            lara->turn_rate += LARA_TURN_RATE;
            CLAMPG(lara->turn_rate, M_FAST_TURN);
            item->rot.z += LARA_LEAN_RATE;
            CLAMPG(item->rot.z, LARA_LEAN_MAX);
        }

        if (g_Input.forward) {
            if (lara->water_status != LWS_ABOVE_WATER) {
                item->goal_anim_state = LS(LS_WADE);
            } else {
                item->goal_anim_state = LS(LS_RUN);
            }
        } else {
            item->goal_anim_state = LS(LS_STOP);
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_wade). TRX_DC_ASMOFF5 bit 1 turns
// it off.
extern uint32_t g_DC_AsmOff5;
extern void dc_lara_wade(const uint32_t *c);
static int32_t M_STSwamp(const ITEM *item);

static void M_Wade(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1) != 0) {
        M_WadeC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    const int16_t lean0 = item->rot.z;
    const bool sprint0 = lara->sprinting;
    const int16_t elev0 = g_Camera.target_elevation;
    #endif
    const uint32_t c[21] = {
        (uint32_t)item,
        (uint32_t)&lara->sprinting,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)CAM_WADE_ELEVATION,
        (uint32_t)M_STSwamp,
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->rot.z,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)LARA_SLOW_TURN,
        (uint32_t)(LARA_LEAN_MAX / 2),
        (uint32_t)M_FAST_TURN,
        (uint32_t)LARA_LEAN_MAX,
        (uint32_t)(int32_t)LS(LS_WADE),
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_ABOVE_WATER,
        (uint32_t)(int32_t)LS(LS_RUN),
    };
    dc_lara_wade(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    const int16_t lean1 = item->rot.z;
    const bool sprint1 = lara->sprinting;
    const int16_t elev1 = g_Camera.target_elevation;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    item->rot.z = lean0;
    lara->sprinting = sprint0;
    g_Camera.target_elevation = elev0;
    M_WadeC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate
         || lean1 != item->rot.z || sprint1 != lara->sprinting
         || elev1 != g_Camera.target_elevation)
        && bad++ < 6) {
        LOG_WARNING(
            "[wade-verify] MISMATCH goal %d/%d turn %d/%d lean %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate, lean1,
            item->rot.z);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[wade-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Wade M_WadeC
#endif

static void M_WalkBackC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->interact_target.is_moving) {
        return;
    }

    if (g_Input.back && (g_Input.slow || lara->water_status == LWS_WADE)) {
        item->goal_anim_state = LS(LS_WALK_BACK);
    } else {
        item->goal_anim_state = LS(LS_STOP);
    }

    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -LARA_SLOW_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, LARA_SLOW_TURN);
    }
}

static bool M_CanQuickTurn(const LARA_INFO *const lara, const ITEM *const item)
{
    if (!g_Config.gameplay.enable_alternative_turns || !g_Input.roll
        || !g_Input.slow) {
        return false;
    }

    if (lara->water_status == LWS_WADE || lara->gun_status != LGS_ARMLESS) {
        return false;
    }

    const ANIM *const anim = Item_GetAnim(item);
    return Anim_HasChange(anim, LS(LS_QUICK_TURN));
}

static bool M_CanSideStep(const ITEM *const item, const int16_t angle)
{
    if (g_TRVersion < 3) {
        // Default to collision routines. This preserves sidestepping against an
        // edge making Lara nudge forward, which was present in TR1/2.
        return true;
    }

    const int32_t height =
        Lara_FloorFront(item, item->rot.y + angle, M_SIDE_STEP_DIST);
    const int32_t ceiling = Lara_CeilingFront(
        item, item->rot.y + angle, M_SIDE_STEP_DIST, LARA_HEIGHT);
    if (ceiling > 0) {
        return false;
    }

    if (Room_Get(item->room_num)->flags.swamp) {
        return height >= 0;
    }
    return ABS(height) < STEP_L / 2 && Room_GetHeightType() != HT_BIG_SLOPE;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_step, mode 0). TRX_DC_ASMOFF4
// bit 268435456 turns it off.
extern void dc_lara_step(const uint32_t *c);

static void M_WalkBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 268435456u) != 0) {
        M_WalkBackC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    #endif
    const uint32_t c[14] = {
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&lara->interact_target.is_moving,
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        0,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_WALK_BACK),
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STEP_LEFT),
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_SLOW_TURN,
    };
    dc_lara_step(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    M_WalkBackC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate)
        && bad++ < 6) {
        LOG_WARNING(
            "[step0-verify] MISMATCH goal %d/%d turn %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[step0-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_WalkBack M_WalkBackC
#endif

static void M_HandleWadeStopToForward(ITEM *const item, COLL_INFO *const coll)
{
    const DIRECTION dir = Math_GetDirection(item->rot.y);
    const int32_t fheight =
        Lara_FloorFront(item, Math_DirectionToAngle(dir), M_WALK_DIST);
    if (fheight <= (-STEPUP_HEIGHT + 1)) {
        Lara_GetLaraInfo()->move_angle = item->rot.y;
        coll->bad_pos = NO_BAD_POS;
        coll->bad_neg = -STEPUP_HEIGHT;
        coll->bad_ceiling = 0;
        coll->radius = LARA_RADIUS + 2;
        coll->slopes_are_walls = 1;
        Lara_Col_GetInfo(item, coll);

        if (!Lara_Col_TestVault(item, coll)) {
            coll->radius = LARA_RADIUS;
        }
    } else if (Room_Get(item->room_num)->flags.swamp || g_Input.slow) {
        M_Wade(item, coll);
    } else {
        M_Walk(item, coll);
    }
}

static void M_StopC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->sprinting = false;

    if (item->hit_points <= 0) {
        if (Item_TestAnimEqual(item, LA(LA_FLARE_THROW))) {
            Item_SwitchToAnim(item, LA(LA_STAND_DEATH), 0);
            item->current_anim_state = LS(LS_DEATH);
        }
        item->goal_anim_state = LS(LS_DEATH);
        return;
    }

    if (lara->interact_target.is_moving) {
        return;
    }

    if (M_RequestDuck(lara) && lara->water_status != LWS_WADE
        && item->current_anim_state == LS(LS_STOP)
        && (lara->gun_status == LGS_ARMLESS || !Gun_IsRifleType(lara->gun_type))
        && !Lara_Vehicle_IsMounted()) {
        item->goal_anim_state = LS(LS_CROUCH_IDLE);
        return;
    }

    if (M_CanQuickTurn(lara, item)) {
        Lara_AnimateUntil(item, LS(LS_QUICK_TURN));
        item->goal_anim_state = LS(LS_STOP);
        lara->gun_status = LGS_HANDS_BUSY;
        return;
    }

    if (g_Input.roll && lara->water_status != LWS_WADE) {
        if (g_Input.jump && g_Config.gameplay.enable_alternative_turns
            && Item_TestAnimEqual(item, LA(LA_STAND_IDLE))
            && Lara_State_IsResponsive(LA_STAND_TO_JUMP)) {
            item->current_anim_state = LS(LS_NEUTRAL_ROLL);
            Item_SwitchToAnim(item, LA(LA_JUMP_NEUTRAL_ROLL), 0);
        } else if (
            !g_Input.jump || !g_Config.gameplay.enable_alternative_turns) {
            Lara_Col_WadeSplash(item);
            item->current_anim_state = LS(LS_ROLL);
            Item_SwitchToAnim(item, LA(LA_ROLL_START), M_LF_ROLL);
        }
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    lara->crouching = false;
    item->goal_anim_state = LS(LS_STOP);
    if (g_Input.look) {
        Lara_Look_UpDown();
        if (g_Config.gameplay.look_mode == LOOK_MODE_RESTRICTED) {
            Lara_Look_LeftRight();
            return;
        }
    }

    int32_t fheight = NO_HEIGHT;
    int32_t rheight = NO_HEIGHT;
    if (g_Input.forward) {
        fheight = Lara_FloorFront(item, item->rot.y, M_WALK_DIST);
    } else if (g_Input.back) {
        rheight =
            Lara_FloorFront(item, item->rot.y + DEG_180, M_WALK_BACK_DIST);
    }

    const ROOM *const room = Room_Get(item->room_num);
    const bool is_sidestep_permitted =
        !room->flags.swamp || g_Config.gameplay.enable_swamp_sidestepping;
    if (g_Input.step_left && is_sidestep_permitted) {
        if (M_CanSideStep(item, -DEG_90)) {
            item->goal_anim_state = LS(LS_STEP_LEFT);
        }
    } else if (g_Input.step_right && is_sidestep_permitted) {
        if (M_CanSideStep(item, DEG_90)) {
            item->goal_anim_state = LS(LS_STEP_RIGHT);
        }
    } else if (g_Input.left) {
        item->goal_anim_state = LS(LS_TURN_LEFT);
    } else if (g_Input.right) {
        item->goal_anim_state = LS(LS_TURN_RIGHT);
    }

    if (lara->water_status == LWS_WADE) {
        if (g_Input.jump && !room->flags.swamp) {
            item->goal_anim_state = LS(LS_COMPRESS);
        }

        if (g_Input.forward) {
            M_HandleWadeStopToForward(item, coll);
        } else if (g_Input.back && ABS(rheight) < (STEPUP_HEIGHT - 1)) {
            M_WalkBack(item, coll);
        }
    } else if (g_Input.jump) {
        item->goal_anim_state = LS(LS_COMPRESS);
    } else if (g_Input.forward) {
        bool bad_floor = false;
        bool bad_ceiling = false;
        if (g_Config.gameplay.wall_glitch_mode == WALL_GLITCH_FIXED) {
            const int32_t h = Lara_FloorFront(item, item->rot.y, M_WALK_DIST);
            const int32_t c =
                Lara_CeilingFront(item, item->rot.y, M_WALK_DIST, LARA_HEIGHT);
            const HEIGHT_TYPE height_type = Room_GetHeightType();
            bad_floor = height_type == HT_BIG_SLOPE && h < 0;
            bad_ceiling = c > 0 && !g_Input.action;
        }

        if (bad_floor || bad_ceiling) {
            item->goal_anim_state = LS_STOP;
        } else if (g_Input.slow) {
            M_Walk(item, coll);
        } else {
            M_Run(item, coll);
        }
    } else if (g_Input.back) {
        if (g_Input.slow) {
            if (g_TRVersion < 3
                || (rheight < (STEPUP_HEIGHT - 1)
                    && rheight > -(STEPUP_HEIGHT - 1)
                    && Room_GetHeightType() != HT_BIG_SLOPE)) {
                M_WalkBack(item, coll);
            }
        } else if (g_TRVersion < 3 || rheight > -(STEPUP_HEIGHT - 1)) {
            item->goal_anim_state = LS(LS_FAST_BACK);
        }
    }

    if (item->goal_anim_state == LS(LS_STOP) && M_CanPose()) {
        lara->idle_timer++;
        const int32_t timeout = g_Config.gameplay.idle_pose_timeout * LOGIC_FPS;
        CLAMPG(lara->idle_timer, timeout);
        if (lara->idle_timer == timeout) {
            lara->idle_timer = 0;
            item->goal_anim_state =
                LS(Random_GetControl() < 0x4000 ? LS_POSE_LEFT : LS_POSE_RIGHT);
        }
    } else {
        lara->idle_timer = 0;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_stop); what it asks is answered
// here. TRX_DC_ASMOFF4 bit 2097152 turns it off.
extern void dc_lara_stop(const uint32_t *c);
_Static_assert(
    sizeof(LOOK_MODE) == 4 && sizeof(WALL_GLITCH_MODE) == 4
        && sizeof(HEIGHT_TYPE) == 4,
    "dc_lara_stop");

static int32_t M_STDuck(void)
{
    return M_RequestDuck(Lara_GetLaraInfo()) ? 1 : 0;
}

static int32_t M_STQuick(void)
{
    return M_CanQuickTurn(Lara_GetLaraInfo(), Lara_GetItem()) ? 1 : 0;
}

static int32_t M_STSwamp(const ITEM *const item)
{
    return Room_Get(item->room_num)->flags.swamp ? 1 : 0;
}

static int32_t M_STSide(const ITEM *const item, const int32_t angle)
{
    return M_CanSideStep(item, (int16_t)angle) ? 1 : 0;
}

static int32_t M_STPose(void)
{
    return M_CanPose() ? 1 : 0;
}

static void M_Stop(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 2097152) != 0) {
        M_StopC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    // Not where both would act twice: a look, a roll or quick turn, a pose
    // (the random draw).
    const bool check = !g_Input.look && !g_Input.roll
        && lara->idle_timer + 1 < g_Config.gameplay.idle_pose_timeout * LOGIC_FPS;
    static ITEM item0;
    static LARA_INFO lara0;
    item0 = *item;
    lara0 = *lara;
    const bool jump0 = m_JumpPermitted;
    #endif
    const uint32_t c[73] = {
        (uint32_t)item,
        0,
        (uint32_t)&g_Input,
        (uint32_t)&lara->sprinting,
        (uint32_t)&item->hit_points,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_FLARE_THROW),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_STAND_DEATH),
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&lara->interact_target.is_moving,
        (uint32_t)M_STDuck,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&lara->gun_type,
        (uint32_t)Gun_IsRifleType,
        (uint32_t)Lara_Vehicle_IsMounted,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)M_STQuick,
        (uint32_t)Lara_AnimateUntil,
        (uint32_t)(int32_t)LS(LS_QUICK_TURN),
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)&g_Config.gameplay.enable_alternative_turns,
        (uint32_t)(int32_t)LA(LA_STAND_IDLE),
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_STAND_TO_JUMP,
        (uint32_t)(int32_t)LS(LS_NEUTRAL_ROLL),
        (uint32_t)(int32_t)LA(LA_JUMP_NEUTRAL_ROLL),
        (uint32_t)Lara_Col_WadeSplash,
        (uint32_t)(int32_t)LS(LS_ROLL),
        (uint32_t)(int32_t)LA(LA_ROLL_START),
        (uint32_t)&lara->crouching,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_LeftRight,
        (uint32_t)Lara_FloorFront,
        (uint32_t)&item->rot.y,
        (uint32_t)M_STSwamp,
        (uint32_t)&g_Config.gameplay.enable_swamp_sidestepping,
        (uint32_t)M_STSide,
        (uint32_t)(int32_t)LS(LS_STEP_LEFT),
        (uint32_t)(int32_t)LS(LS_STEP_RIGHT),
        (uint32_t)(int32_t)LS(LS_TURN_LEFT),
        (uint32_t)(int32_t)LS(LS_TURN_RIGHT),
        (uint32_t)(int32_t)LS(LS_COMPRESS),
        (uint32_t)M_HandleWadeStopToForward,
        (uint32_t)coll,
        (uint32_t)M_WalkBack,
        (uint32_t)&g_Config.gameplay.wall_glitch_mode,
        (uint32_t)WALL_GLITCH_FIXED,
        (uint32_t)Lara_CeilingFront,
        (uint32_t)Room_GetHeightType,
        (uint32_t)HT_BIG_SLOPE,
        (uint32_t)M_Walk,
        (uint32_t)M_Run,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)(int32_t)LS(LS_FAST_BACK),
        (uint32_t)M_STPose,
        (uint32_t)&lara->idle_timer,
        (uint32_t)(g_Config.gameplay.idle_pose_timeout * LOGIC_FPS),
        (uint32_t)Random_GetControl,
        (uint32_t)(int32_t)LS(LS_POSE_LEFT),
        (uint32_t)(int32_t)LS(LS_POSE_RIGHT),
        (uint32_t)(STEPUP_HEIGHT - 1),
        (uint32_t)LARA_HEIGHT,
        (uint32_t)LS_STOP,
        (uint32_t)NO_HEIGHT,
    };
    dc_lara_stop(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        item1 = *item;
        lara1 = *lara;
        const bool jump1 = m_JumpPermitted;
        *item = item0;
        *lara = lara0;
        m_JumpPermitted = jump0;
        M_StopC(item, coll);
        if ((memcmp(&item1, item, sizeof(ITEM)) != 0
             || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0
             || jump1 != m_JumpPermitted)
            && bad++ < 6) {
            LOG_WARNING(
                "[stop-verify] MISMATCH goal %d/%d cur %d/%d idle %d/%d",
                item1.goal_anim_state, item->goal_anim_state,
                item1.current_anim_state, item->current_anim_state,
                lara1.idle_timer, lara->idle_timer);
        }
        if (++runs % 300 == 0) {
            LOG_WARNING(
                "[stop-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Stop M_StopC
#endif

static void M_PoseC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_DEATH);
        return;
    }

    if (g_Input.look) {
        Lara_Look_UpDown();
        if (g_Config.gameplay.look_mode == LOOK_MODE_RESTRICTED) {
            Lara_Look_LeftRight();
            return;
        }
    }

    bool cancel_camera = false;
    if (g_Input.roll && !g_Input.jump) {
        item->goal_anim_state = LS(LS_ROLL);
        cancel_camera = true;
    } else if (item->current_anim_state == LS(LS_POSE)) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->idle_timer++;
        if (M_ShouldStopPosing()
            || (lara->idle_timer >= M_CANCEL_POSE_TIME
                && Random_GetControl() < M_CANCEL_POSE_CHANCE)) {
            item->goal_anim_state = LS(LS_STOP);
            cancel_camera = true;
        }
    }

    if (g_Config.gameplay.enable_idle_pose_camera) {
        if (item->current_anim_state == LS(LS_POSE_START)
            && Item_TestFrameEqual(item, -1) && g_Camera.type == CAM_CHASE) {
            g_Camera.additional_angle =
                Item_TestAnimEqual(item, LA(LA_POSE_RIGHT_START))
                ? M_CAM_POSE_RIGHT_ANGLE
                : M_CAM_POSE_LEFT_ANGLE;
        } else if (cancel_camera) {
            g_Camera.additional_angle = 0;
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_pose). TRX_DC_ASMOFF5 bit 128 turns
// it off.
extern void dc_lara_pose(const uint32_t *c);
_Static_assert(sizeof(CAMERA_TYPE) == 4, "dc_lara_pose");

static int32_t M_POStop(void)
{
    return M_ShouldStopPosing() ? 1 : 0;
}

static void M_Pose(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 128) != 0) {
        M_PoseC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    // Not where both would act twice: a look, the random draw.
    const bool check =
        !g_Input.look && lara->idle_timer + 1 < M_CANCEL_POSE_TIME;
    const int16_t goal0 = item->goal_anim_state;
    const int32_t idle0 = lara->idle_timer;
    const int16_t angle0 = g_Camera.additional_angle;
    #endif
    const uint32_t c[28] = {
        (uint32_t)item,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_LeftRight,
        (uint32_t)(int32_t)LS(LS_ROLL),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_POSE),
        (uint32_t)&lara->idle_timer,
        (uint32_t)M_POStop,
        (uint32_t)M_CANCEL_POSE_TIME,
        (uint32_t)Random_GetControl,
        (uint32_t)M_CANCEL_POSE_CHANCE,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&g_Config.gameplay.enable_idle_pose_camera,
        (uint32_t)(int32_t)LS(LS_POSE_START),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_CHASE,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_POSE_RIGHT_START),
        (uint32_t)(int32_t)M_CAM_POSE_RIGHT_ANGLE,
        (uint32_t)(int32_t)M_CAM_POSE_LEFT_ANGLE,
        (uint32_t)&g_Camera.additional_angle,
    };
    dc_lara_pose(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        const int16_t goal1 = item->goal_anim_state;
        const int32_t idle1 = lara->idle_timer;
        const int16_t angle1 = g_Camera.additional_angle;
        item->goal_anim_state = goal0;
        lara->idle_timer = idle0;
        g_Camera.additional_angle = angle0;
        M_PoseC(item, coll);
        if ((goal1 != item->goal_anim_state || idle1 != lara->idle_timer
             || angle1 != g_Camera.additional_angle)
            && bad++ < 6) {
            LOG_WARNING(
                "[pose-verify] MISMATCH goal %d/%d idle %d/%d", goal1,
                item->goal_anim_state, (int)idle1, (int)lara->idle_timer);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[pose-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Pose M_PoseC
#endif

static void M_FastBackC(ITEM *const item, COLL_INFO *const coll)
{
    item->goal_anim_state = LS(LS_STOP);
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -LARA_MED_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, LARA_MED_TURN);
    }
}

// TR3 lets a turn run out while Lara looks around. The turn keeps adding to
// her turn rate until it stops, which changes the heading she ends up with.
static bool M_IsLookStoppingTurn(void)
{
    return g_TRVersion != 3
        && g_Config.gameplay.look_mode != LOOK_MODE_RESTRICTED && g_Input.look;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_back). TRX_DC_ASMOFF4 bit
// 2147483648 turns it off, with the collision's side step and hop back.
extern void dc_lara_fast_back(const uint32_t *c);

static void M_FastBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 2147483648u) != 0) {
        M_FastBackC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    #endif
    const uint32_t c[6] = {
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_MED_TURN,
    };
    dc_lara_fast_back(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    M_FastBackC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate)
        && bad++ < 6) {
        LOG_WARNING(
            "[fastback-verify] MISMATCH goal %d/%d turn %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate);
    }
    if (++runs % 50 == 0) {
        LOG_WARNING(
            "[fastback-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_FastBack M_FastBackC
#endif

static void M_TurnC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    if (M_IsLookStoppingTurn()) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    const bool left_turn = item->current_anim_state == LS(LS_TURN_LEFT);
    const bool turn_input = left_turn ? g_Input.left : g_Input.right;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (left_turn) {
        lara->turn_rate -= LARA_TURN_RATE;
    } else {
        lara->turn_rate += LARA_TURN_RATE;
    }

    const bool can_turn_fast = !Room_Get(item->room_num)->flags.swamp
        && (g_TRVersion < 3 || lara->water_status != LWS_WADE);

    if (lara->gun_status == LGS_READY && can_turn_fast) {
        item->goal_anim_state = LS(LS_FAST_TURN);
    } else if (left_turn && lara->turn_rate < -LARA_SLOW_TURN) {
        if (g_Input.slow || !can_turn_fast) {
            lara->turn_rate = -LARA_SLOW_TURN;
        } else {
            item->goal_anim_state = LS(LS_FAST_TURN);
        }
    } else if (!left_turn && lara->turn_rate > LARA_SLOW_TURN) {
        if (g_Input.slow || !can_turn_fast) {
            lara->turn_rate = LARA_SLOW_TURN;
        } else {
            item->goal_anim_state = LS(LS_FAST_TURN);
        }
    }

    if (g_Input.forward) {
        if (lara->water_status == LWS_WADE) {
            item->goal_anim_state = LS(LS_WADE);
        } else if (g_Input.slow) {
            item->goal_anim_state = LS(LS_WALK);
        } else {
            item->goal_anim_state = LS(LS_RUN);
        }
    } else if (!turn_input) {
        item->goal_anim_state = LS(LS_STOP);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_turn). TRX_DC_ASMOFF4 bit 33554432
// turns it off.
extern void dc_lara_turn(const uint32_t *c);

static int32_t M_TNLook(void)
{
    return M_IsLookStoppingTurn() ? 1 : 0;
}

static void M_Turn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 33554432) != 0) {
        M_TurnC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    #endif
    const uint32_t c[21] = {
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)M_TNLook,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_TURN_LEFT),
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        (uint32_t)M_STSwamp,
        (uint32_t)item,
        (uint32_t)(int32_t)g_TRVersion,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_READY,
        (uint32_t)(int32_t)LS(LS_FAST_TURN),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_WADE),
        (uint32_t)(int32_t)LS(LS_WALK),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_SLOW_TURN,
    };
    dc_lara_turn(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    M_TurnC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate)
        && bad++ < 6) {
        LOG_WARNING(
            "[turn-verify] MISMATCH goal %d/%d turn %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[turn-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Turn M_TurnC
#endif

static void M_FastTurnC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    if (M_IsLookStoppingTurn()) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->turn_rate >= 0) {
        lara->turn_rate = M_FAST_TURN;
        if (!g_Input.right) {
            item->goal_anim_state = LS(LS_STOP);
        }
    } else {
        lara->turn_rate = -M_FAST_TURN;
        if (!g_Input.left) {
            item->goal_anim_state = LS(LS_STOP);
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_fast_turn). TRX_DC_ASMOFF4 bit
// 67108864 turns it off.
extern void dc_lara_fast_turn(const uint32_t *c);

static void M_FastTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 67108864) != 0) {
        M_FastTurnC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    #endif
    const uint32_t c[7] = {
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)M_TNLook,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&g_Input,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_FAST_TURN,
    };
    dc_lara_fast_turn(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    M_FastTurnC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate)
        && bad++ < 6) {
        LOG_WARNING(
            "[fastturn-verify] MISMATCH goal %d/%d turn %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[fastturn-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_FastTurn M_FastTurnC
#endif

static void M_SideStepC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    if (lara->interact_target.is_moving) {
        return;
    }

    const bool step_input = item->current_anim_state == LS(LS_STEP_LEFT)
        ? g_Input.step_left
        : g_Input.step_right;
    if (!step_input) {
        item->goal_anim_state = LS(LS_STOP);
    }

    if (g_Input.left) {
        lara->turn_rate -= LARA_TURN_RATE;
        CLAMPL(lara->turn_rate, -LARA_SLOW_TURN);
    } else if (g_Input.right) {
        lara->turn_rate += LARA_TURN_RATE;
        CLAMPG(lara->turn_rate, LARA_SLOW_TURN);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_step, mode 1). TRX_DC_ASMOFF4
// bit 536870912 turns it off.

static void M_SideStep(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff4 & 536870912u) != 0) {
        M_SideStepC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const int16_t turn0 = lara->turn_rate;
    #endif
    const uint32_t c[14] = {
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&lara->interact_target.is_moving,
        (uint32_t)&g_Input,
        (uint32_t)&lara->turn_rate,
        1,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_WALK_BACK),
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_STEP_LEFT),
        (uint32_t)LARA_TURN_RATE,
        (uint32_t)LARA_SLOW_TURN,
    };
    dc_lara_step(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const int16_t turn1 = lara->turn_rate;
    item->goal_anim_state = goal0;
    lara->turn_rate = turn0;
    M_SideStepC(item, coll);
    if ((goal1 != item->goal_anim_state || turn1 != lara->turn_rate)
        && bad++ < 6) {
        LOG_WARNING(
            "[step1-verify] MISMATCH goal %d/%d turn %d/%d", goal1,
            item->goal_anim_state, turn1, lara->turn_rate);
    }
    if (++runs % 100 == 0) {
        LOG_WARNING(
            "[step1-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_SideStep M_SideStepC
#endif

static void M_SlideC(ITEM *const item, COLL_INFO *const coll)
{
    const bool sliding_forward = item->current_anim_state == LS(LS_SLIDE);
    bool opposite_input;
    if (sliding_forward) {
        g_Camera.flags = CF_NO_CHUNKY;
        g_Camera.target_elevation = M_CAM_SLIDE_ELEVATION;
        opposite_input = g_Input.back;
    } else {
        opposite_input = g_Input.forward;
    }

    if (Item_TestAnimEqual(item, LA(LA_SLIDE_FORWARD_TO_RUN))) {
        item->goal_anim_state =
            LS(g_Input.sprint && g_Config.gameplay.enable_sprint ? LS_SPRINT
                                                                 : LS_RUN);
    } else if (
        sliding_forward && g_Config.gameplay.enable_slide_to_run
        && item->goal_anim_state == LS(LS_STOP) && g_Input.forward
        && Lara_State_IsResponsive(LA_SLIDE_FORWARD)) {
        item->goal_anim_state = LS(LS_RESPONSIVE);
    } else if (
        g_Input.jump
        && (!g_Config.gameplay.enable_jump_twists || !opposite_input)) {
        item->goal_anim_state =
            LS(sliding_forward ? LS_JUMP_FORWARD : LS_JUMP_BACK);
    }
}

// The PS1 demos depend on enemies hitting Lara while she rolls, as they do in
// the original games.
#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_slide). TRX_DC_ASMOFF5 bit 16 turns
// it off.
extern void dc_lara_slide(const uint32_t *c);
_Static_assert(sizeof(CAMERA_FLAGS) == 4, "dc_lara_slide");

static void M_Slide(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 16) != 0) {
        M_SlideC(item, coll);
        return;
    }
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const CAMERA_FLAGS flags0 = g_Camera.flags;
    const int16_t elev0 = g_Camera.target_elevation;
    #endif
    const uint32_t c[22] = {
        (uint32_t)item,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_SLIDE),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_NO_CHUNKY,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_SLIDE_ELEVATION,
        (uint32_t)&g_Input,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_SLIDE_FORWARD_TO_RUN),
        (uint32_t)&g_Config.gameplay.enable_sprint,
        (uint32_t)(int32_t)LS(LS_SPRINT),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&g_Config.gameplay.enable_slide_to_run,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_SLIDE_FORWARD,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)&g_Config.gameplay.enable_jump_twists,
        (uint32_t)(int32_t)LS(LS_JUMP_FORWARD),
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
    };
    dc_lara_slide(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const CAMERA_FLAGS flags1 = g_Camera.flags;
    const int16_t elev1 = g_Camera.target_elevation;
    item->goal_anim_state = goal0;
    g_Camera.flags = flags0;
    g_Camera.target_elevation = elev0;
    M_SlideC(item, coll);
    if ((goal1 != item->goal_anim_state || flags1 != g_Camera.flags
         || elev1 != g_Camera.target_elevation)
        && bad++ < 6) {
        LOG_WARNING(
            "[slide-verify] MISMATCH goal %d/%d", goal1,
            item->goal_anim_state);
    }
    if (++runs % 50 == 0) {
        LOG_WARNING(
            "[slide-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Slide M_SlideC
#endif

static void M_RollC(ITEM *const item, COLL_INFO *const coll)
{
    if (!Demo_UsesPS1Rules()) {
        coll->enable_hit = 0;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_roll). TRX_DC_ASMOFF5 bit 64 turns
// it off.
extern void dc_lara_roll(uint16_t *flags, int32_t ps1);

static void M_Roll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 64) != 0) {
        M_RollC(item, coll);
        return;
    }
    #if defined(DC_EMIT_VERIFY)
    COLL_INFO want = *coll;
    M_RollC(item, &want);
    #endif
    dc_lara_roll(
        (uint16_t *)((uint8_t *)coll
                     + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        Demo_UsesPS1Rules() ? 1 : 0);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    if (memcmp(&want, coll, sizeof(want)) != 0 && bad++ < 6) {
        LOG_WARNING("[roll-verify] MISMATCH");
    }
    if (++runs % 50 == 0) {
        LOG_WARNING(
            "[roll-verify] %u runs, %u bad", (unsigned)runs, (unsigned)bad);
    }
    #endif
}
#else
    #define M_Roll M_RollC
#endif

static void M_PushBlockC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    g_Camera.flags = CF_FOLLOW_CENTRE;
    g_Camera.target_angle = item->current_anim_state == LS(LS_PUSH_BLOCK)
            && g_Config.visuals.camera_mode == CAMERA_MODE_TR4
        ? M_CAM_PUSH_BLOCK_ANGLE_4
        : M_CAM_PUSH_BLOCK_ANGLE_1_3;
    g_Camera.target_elevation = M_CAM_PUSH_BLOCK_ELEVATION;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PushBlock(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_PushBlockC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        1,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_PUSH_BLOCK_ANGLE_1_3),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_PUSH_BLOCK_ELEVATION),
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_PushBlockC(item, coll);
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
                "[actpush-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actpush-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PushBlock M_PushBlockC
#endif

static void M_PPReadyC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    g_Camera.target_angle = M_CAM_PP_READY_ANGLE;
    if (!g_Input.action) {
        item->goal_anim_state = LS(LS_STOP);
        Lara_GetLaraInfo()->interact_target.item_num = NO_ITEM;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PPReady(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_PPReadyC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        2,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_PP_READY_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        0,
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_PPReadyC(item, coll);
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
                "[actready-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actready-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PPReady M_PPReadyC
#endif

static void M_PickupC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    g_Camera.target_angle = M_CAM_PICKUP_ANGLE;
    g_Camera.target_elevation = M_CAM_PICKUP_ELEVATION;
    g_Camera.target_distance = M_CAM_PICKUP_DISTANCE;

    if (Item_TestFrameEqual(item, -1)) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->interact_target.item_num = NO_ITEM;
        if (item->current_anim_state == LS(LS_FLARE_PICKUP)) {
            lara->gun_status = LGS_ARMLESS;
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Pickup(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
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
    const uint32_t c[40] = {
        (uint32_t)item,
        3,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_PICKUP_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_PICKUP_ELEVATION),
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)(int32_t)(M_CAM_PICKUP_DISTANCE),
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
                "[actpickup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actpickup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Pickup M_PickupC
#endif

static void M_SwitchOnC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    g_Camera.target_angle = M_CAM_SWITCH_ON_ANGLE;
    g_Camera.target_elevation = M_CAM_SWITCH_ON_ELEVATION;
    g_Camera.target_distance = M_CAM_SWITCH_ON_DISTANCE;
    g_Camera.speed = M_CAM_SWITCH_ON_SPEED;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_SwitchOn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_SwitchOnC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        4,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_SWITCH_ON_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_SWITCH_ON_ELEVATION),
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)(int32_t)(M_CAM_SWITCH_ON_DISTANCE),
        (uint32_t)&g_Camera.speed,
        (uint32_t)(int32_t)(M_CAM_SWITCH_ON_SPEED),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_SwitchOnC(item, coll);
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
                "[actswitch-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actswitch-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SwitchOn M_SwitchOnC
#endif

static void M_UseKeyC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    g_Camera.target_angle = M_CAM_USE_KEY_ANGLE;
    g_Camera.target_elevation = M_CAM_USE_KEY_ELEVATION;
    g_Camera.target_distance = M_CAM_USE_KEY_DISTANCE;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_UseKey(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_UseKeyC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        5,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_USE_KEY_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_USE_KEY_ELEVATION),
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)(int32_t)(M_CAM_USE_KEY_DISTANCE),
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_UseKeyC(item, coll);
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
                "[actkey-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actkey-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UseKey M_UseKeyC
#endif

static void M_UsePulleyC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);
    if (Item_TestAnimEqual(item, LA(LA_PULLEY_UNGRAB))) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->interact_target.item_num = NO_ITEM;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_UsePulley(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_UsePulleyC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        6,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        0,
        (uint32_t)&g_Camera.target_elevation,
        0,
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_UsePulleyC(item, coll);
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
                "[actpulley-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actpulley-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UsePulley M_UsePulleyC
#endif

static void M_SpecialC(ITEM *const item, COLL_INFO *const coll)
{
    ITEM *const target_item = Lara_GetDeathCameraTarget();
    if (target_item != nullptr) {
        g_Camera.item = target_item;
        g_Camera.flags = CF_CHASE_OBJECT;
        g_Camera.type = CAM_FIXED;
        g_Camera.target_angle = item->rot.y;
        g_Camera.target_distance = M_CAM_SPECIAL_DISTANCE;
    } else {
        g_Camera.flags = CF_FOLLOW_CENTRE;
        g_Camera.target_angle = M_CAM_SPECIAL_ANGLE;
    }
    g_Camera.target_elevation = M_CAM_SPECIAL_ELEVATION;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Special(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_SpecialC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        7,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_SPECIAL_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_SPECIAL_ELEVATION),
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_SpecialC(item, coll);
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
                "[actspecial-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actspecial-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Special M_SpecialC
#endif

static void M_SprintC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();

    if (item->hit_points <= 0 || lara->sprint_timer <= 0
        || lara->water_status == LWS_WADE) {
        lara->sprinting = false;
        item->goal_anim_state = LS(LS_RUN);
        return;
    }

    if (g_Config.gameplay.enable_toggle_sprint
            ? (!lara->sprinting || g_InputDB.sprint)
            : !g_Input.sprint) {
        lara->sprinting = false;
        item->goal_anim_state = LS(LS_RUN);
        return;
    }

    if (!g_Config.debug.enable_endless_sprint) {
        lara->sprint_timer--;
    }

    if (g_Input.roll) {
        Lara_Col_WadeSplash(item);
        lara->sprinting = false;
        item->current_anim_state = LS(LS_ROLL);
        item->goal_anim_state = LS(LS_STOP);
        Item_SwitchToAnim(item, LA(LA_ROLL_START), M_LF_ROLL);
        return;
    }

    if (M_RequestRunToCrouch(lara)) {
        item->goal_anim_state = M_GetRunToCrouchState();
        return;
    }

    M_LookWhileMoving();
    if (g_Input.left) {
        lara->turn_rate -= M_SPRINT_TURN_RATE;
        CLAMPL(lara->turn_rate, -M_SPRINT_TURN_MAX);
        item->rot.z -= LARA_LEAN_RATE;
        CLAMPL(item->rot.z, -M_SPRINT_LEAN_MAX);
    } else if (g_Input.right) {
        lara->turn_rate += M_SPRINT_TURN_RATE;
        CLAMPG(lara->turn_rate, M_SPRINT_TURN_MAX);
        item->rot.z += LARA_LEAN_RATE;
        CLAMPG(item->rot.z, M_SPRINT_LEAN_MAX);
    }

    if (g_Input.jump && !item->gravity) {
        item->goal_anim_state = LS(LS_SPRINT_ROLL);
    } else if (g_Input.forward) {
        item->goal_anim_state = LS(g_Input.slow ? LS_WALK : LS_SPRINT);
    } else if (!g_Input.left && !g_Input.right) {
        item->goal_anim_state = LS(LS_STOP);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_sprint). TRX_DC_ASMOFF5 bit 4 turns
// it off.
extern void dc_lara_sprint(const uint32_t *c);

static int32_t M_SPCrouch(void)
{
    return M_RequestRunToCrouch(Lara_GetLaraInfo()) ? 1 : 0;
}

static void M_Sprint(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 4) != 0) {
        M_SprintC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const bool check =
        !g_Input.roll && !(Demo_UsesPS1Rules() && g_Input.look);
    static ITEM item0;
    static LARA_INFO lara0;
    item0 = *item;
    lara0 = *lara;
    #endif
    const uint32_t c[31] = {
        (uint32_t)item,
        (uint32_t)&item->hit_points,
        (uint32_t)&lara->sprint_timer,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_WADE,
        (uint32_t)&lara->sprinting,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)&g_Config.gameplay.enable_toggle_sprint,
        (uint32_t)&g_InputDB,
        (uint32_t)&g_Input,
        (uint32_t)&g_Config.debug.enable_endless_sprint,
        (uint32_t)Lara_Col_WadeSplash,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_ROLL),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ROLL_START),
        (uint32_t)M_SPCrouch,
        (uint32_t)(int32_t)M_GetRunToCrouchState(),
        (uint32_t)M_LookWhileMoving,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->rot.z,
        (uint32_t)M_SPRINT_TURN_RATE,
        (uint32_t)M_SPRINT_TURN_MAX,
        (uint32_t)LARA_LEAN_RATE,
        (uint32_t)M_SPRINT_LEAN_MAX,
        (uint32_t)&item->gravity,
        (uint32_t)(int32_t)LS(LS_SPRINT_ROLL),
        (uint32_t)(int32_t)LS(LS_WALK),
        (uint32_t)(int32_t)LS(LS_SPRINT),
    };
    dc_lara_sprint(c);
    #if defined(DC_EMIT_VERIFY)
    if (check) {
        static uint32_t runs;
        static uint32_t bad;
        static ITEM item1;
        static LARA_INFO lara1;
        item1 = *item;
        lara1 = *lara;
        *item = item0;
        *lara = lara0;
        M_SprintC(item, coll);
        if ((memcmp(&item1, item, sizeof(ITEM)) != 0
             || memcmp(&lara1, lara, sizeof(LARA_INFO)) != 0)
            && bad++ < 6) {
            LOG_WARNING(
                "[sprint-verify] MISMATCH goal %d/%d timer %d/%d",
                item1.goal_anim_state, item->goal_anim_state,
                lara1.sprint_timer, lara->sprint_timer);
        }
        if (++runs % 100 == 0) {
            LOG_WARNING(
                "[sprint-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Sprint M_SprintC
#endif

static void M_SprintRollC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->sprinting = false;

    if (item->goal_anim_state != LS(LS_DEATH)
        && item->goal_anim_state != LS(LS_STOP)
        && item->goal_anim_state != LS(LS_RUN)
        && item->fall_speed > M_FAST_FALL_SPEED) {
        item->goal_anim_state = LS(LS_FAST_FALL);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_sprint_roll). TRX_DC_ASMOFF5 bit 32
// turns it off.
extern void dc_lara_sprint_roll(const uint32_t *c);

static void M_SprintRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 32) != 0) {
        M_SprintRollC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    #if defined(DC_EMIT_VERIFY)
    const int16_t goal0 = item->goal_anim_state;
    const bool sprint0 = lara->sprinting;
    #endif
    const uint32_t c[8] = {
        (uint32_t)&lara->sprinting,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)&item->fall_speed,
        (uint32_t)M_FAST_FALL_SPEED,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
    };
    dc_lara_sprint_roll(c);
    #if defined(DC_EMIT_VERIFY)
    static uint32_t runs;
    static uint32_t bad;
    const int16_t goal1 = item->goal_anim_state;
    const bool sprint1 = lara->sprinting;
    item->goal_anim_state = goal0;
    lara->sprinting = sprint0;
    M_SprintRollC(item, coll);
    if ((goal1 != item->goal_anim_state || sprint1 != lara->sprinting)
        && bad++ < 6) {
        LOG_WARNING(
            "[sprintroll-verify] MISMATCH goal %d/%d", goal1,
            item->goal_anim_state);
    }
    if (++runs % 20 == 0) {
        LOG_WARNING(
            "[sprintroll-verify] %u runs, %u bad", (unsigned)runs,
            (unsigned)bad);
    }
    #endif
}
#else
    #define M_SprintRoll M_SprintRollC
#endif

static void M_QuickTurnC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    if (Item_TestFrameEqual(item, -1)) {
        item->rot.y += DEG_180;
        Interpolation_RememberItem(item);
    } else {
        g_Camera.target_angle =
            Item_GetRelativeFrame(item) * M_CAM_QUICK_TURN_STEP;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_act). TRX_DC_ASMOFF6 bit 128 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_QuickTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 128u) != 0) {
        M_QuickTurnC(item, coll);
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
    const uint32_t c[40] = {
        (uint32_t)item,
        8,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&g_Camera.target_angle,
        0,
        (uint32_t)&g_Camera.target_elevation,
        0,
        (uint32_t)&g_Camera.target_distance,
        0,
        (uint32_t)&g_Camera.speed,
        0,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_PUSH_BLOCK),
        (uint32_t)&g_Config.visuals.camera_mode,
        (uint32_t)CAMERA_MODE_TR4,
        (uint32_t)M_CAM_PUSH_BLOCK_ANGLE_4,
        (uint32_t)&g_Input,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)&lara->interact_target.item_num,
        (uint32_t)NO_ITEM,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)(int32_t)LS(LS_FLARE_PICKUP),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_PULLEY_UNGRAB),
        (uint32_t)Lara_GetDeathCameraTarget,
        (uint32_t)&g_Camera.item,
        (uint32_t)CF_CHASE_OBJECT,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_FIXED,
        (uint32_t)&item->rot.y,
        (uint32_t)Interpolation_RememberItem,
        (uint32_t)Item_GetRelativeFrame,
        (uint32_t)(int32_t)LA(LA_CLIMB_2CLICK_END),
        (uint32_t)(int32_t)LS(LS_RUN),
        (uint32_t)M_CAM_SPECIAL_DISTANCE,
    };
    dc_lara_act(c);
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
        M_QuickTurnC(item, coll);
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
                "[actquick-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[actquick-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_QuickTurn M_QuickTurnC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_GYMNAST,       M_Default)
REGISTER_LARA_STATE(LS_PULL_UP,       M_PullUp)
REGISTER_LARA_STATE(LS_WALK,          M_Walk)
REGISTER_LARA_STATE(LS_RUN,           M_Run)
REGISTER_LARA_STATE(LS_STOP,          M_Stop)
REGISTER_LARA_STATE(LS_POSE,          M_Pose)
REGISTER_LARA_STATE(LS_POSE_START,    M_Pose)
REGISTER_LARA_STATE(LS_POSE_END,      M_Pose)
REGISTER_LARA_STATE(LS_FAST_BACK,     M_FastBack)
REGISTER_LARA_STATE(LS_TURN_RIGHT,    M_Turn)
REGISTER_LARA_STATE(LS_TURN_LEFT,     M_Turn)
REGISTER_LARA_STATE(LS_FAST_TURN,     M_FastTurn)
REGISTER_LARA_STATE(LS_DEATH,         M_Default)
REGISTER_LARA_STATE(LS_WALK_BACK,     M_WalkBack)
REGISTER_LARA_STATE(LS_STEP_RIGHT,    M_SideStep)
REGISTER_LARA_STATE(LS_STEP_LEFT,     M_SideStep)
REGISTER_LARA_STATE(LS_SLIDE,         M_Slide)
REGISTER_LARA_STATE(LS_SLIDE_BACK,    M_Slide)
REGISTER_LARA_STATE(LS_ROLL,          M_Roll)
REGISTER_LARA_STATE(LS_ROLL_CONT,     M_Roll)
REGISTER_LARA_STATE(LS_PUSH_BLOCK,    M_PushBlock)
REGISTER_LARA_STATE(LS_PULL_BLOCK,    M_PushBlock)
REGISTER_LARA_STATE(LS_PP_READY,      M_PPReady)
REGISTER_LARA_STATE(LS_PICKUP,        M_Pickup)
REGISTER_LARA_STATE(LS_SWITCH_ON,     M_SwitchOn)
REGISTER_LARA_STATE(LS_SWITCH_OFF,    M_SwitchOn)
REGISTER_LARA_STATE(LS_USE_KEY,       M_UseKey)
REGISTER_LARA_STATE(LS_USE_PUZZLE,    M_UseKey)
REGISTER_LARA_STATE(LS_PULLEY,        M_UsePulley)
REGISTER_LARA_STATE(LS_SPECIAL,       M_Special)
REGISTER_LARA_STATE(LS_LIFT_DEATH,    M_Special)
REGISTER_LARA_STATE(LS_WADE,          M_Wade)
REGISTER_LARA_STATE(LS_SPRINT,        M_Sprint)
REGISTER_LARA_STATE(LS_SPRINT_ROLL,   M_SprintRoll)
REGISTER_LARA_STATE(LS_CONTROLLED,    M_Default)
REGISTER_LARA_STATE(LS_COG_SWITCH,    M_Default)
REGISTER_LARA_STATE(LS_PUSH_DOORS,    M_Default)
REGISTER_LARA_STATE(LS_LIFT_TRAPDOOR, M_Default)
REGISTER_LARA_STATE(LS_PULL_TRAPDOOR, M_Default)
REGISTER_LARA_STATE(LS_FLARE_PICKUP,  M_Pickup)
REGISTER_LARA_STATE(LS_HIDDEN_PICKUP, M_Pickup)
REGISTER_LARA_STATE(LS_QUICK_TURN,    M_QuickTurn)
// clang-format on
