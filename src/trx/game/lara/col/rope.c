#include <trx/core/utils.h>
#include <trx/game/anims.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/rope.h>
#include <trx/game/lara/util.h>
#include <trx/game/objects.h>
#include <trx/game/rope.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
    #include <trx/game/camera.h>
#endif

#define M_CAM_SWING_DISTANCE 2048
#define M_MAX_SWING_ARC 9000
#define M_HANG_SWING_ARC 6750
#define M_TOP_SEGMENT 4
#define M_BOTTOM_SEGMENT 21
#define M_LF_SWING_NEUTRAL 32
#define M_LF_KICK_PUSH 15

static const ANIM *M_GetLaraAnim(const LARA_ANIMATION_ID anim)
{
    return Anim_GetAnim(Object_Get(O_LARA)->anim_idx + LA(anim));
}

#if defined(__DREAMCAST__)
static int32_t M_RISwingFrame(void)
{
    return (Lara_Rope_GetSwingAnim()->frame_base + M_LF_SWING_NEUTRAL) << 8;
}
#endif

static void M_RopeIdleC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!g_Input.action) {
        Lara_Rope_FallOff(item);
        return;
    }

    Lara_Rope_UpdateSwing(item);

    if (g_Input.sprint) {
        lara->rope.d_frame =
            (Lara_Rope_GetSwingAnim()->frame_base + M_LF_SWING_NEUTRAL) << 8;
        lara->rope.frame = lara->rope.d_frame;
        item->goal_anim_state = LS(LS_ROPE_FORWARD);
    } else if (g_Input.forward && lara->rope.segment > M_TOP_SEGMENT) {
        item->goal_anim_state = LS(LS_ROPE_CLIMB);
    } else if (g_Input.back && lara->rope.segment < M_BOTTOM_SEGMENT) {
        item->goal_anim_state = LS(LS_ROPE_SLIDE);
        lara->rope.flag = 0;
        lara->rope.count = 0;
    } else if (g_Input.left) {
        item->goal_anim_state = LS(LS_ROPE_LEFT);
    } else if (g_Input.right) {
        item->goal_anim_state = LS(LS_ROPE_RIGHT);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_rope_idle). TRX_DC_ASMOFF6 bit 131072 turns
// it off.
extern void dc_lara_col_rope_idle(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_RopeIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 131072u) != 0) {
        M_RopeIdleC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = g_Input.action;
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
        (uint32_t)item,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Rope_UpdateSwing,
        (uint32_t)M_RISwingFrame,
        (uint32_t)&lara->rope.d_frame,
        (uint32_t)&lara->rope.frame,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_FORWARD),
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)(int32_t)LS(LS_ROPE_CLIMB),
        (uint32_t)M_BOTTOM_SEGMENT,
        (uint32_t)(int32_t)LS(LS_ROPE_SLIDE),
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.count,
        (uint32_t)(int32_t)LS(LS_ROPE_LEFT),
        (uint32_t)(int32_t)LS(LS_ROPE_RIGHT),
    };
    dc_lara_col_rope_idle(c);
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
        M_RopeIdleC(item, coll);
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
                "[colropeidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colropeidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeIdle M_RopeIdleC
#endif

#if defined(__DREAMCAST__)
static int32_t M_RSBase(void)
{
    return Lara_Rope_GetSwingAnim()->frame_base;
}
#endif

static void M_RopeSwingC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    g_Camera.target_distance = M_CAM_SWING_DISTANCE;
    Lara_Rope_UpdateSwing(item);

    if (Item_TestAnimEqual(item, LA(LA_ROPE_SWING))) {
        const int32_t frame_base = Lara_Rope_GetSwingAnim()->frame_base;

        if (g_Input.sprint) {
            const int32_t vel = ABS(lara->rope.last_x_rot) < M_MAX_SWING_ARC
                ? 192 * (M_MAX_SWING_ARC - ABS(lara->rope.last_x_rot))
                    / M_MAX_SWING_ARC
                : 0;
            Lara_Rope_ApplyVelocity(
                item->rot.y + (lara->rope.direction == 0 ? 32760 : 0),
                (uint16_t)(vel >> 5));
        }

        if (lara->rope.frame < lara->rope.d_frame) {
            lara->rope.frame += lara->rope.frame_rate;
            CLAMPG(lara->rope.frame, lara->rope.d_frame);
        } else if (lara->rope.frame > lara->rope.d_frame) {
            lara->rope.frame -= lara->rope.frame_rate;
            CLAMPL(lara->rope.frame, lara->rope.d_frame);
        }

        item->frame_num = (int16_t)(lara->rope.frame >> 8);

        if (!g_Input.sprint
            && (lara->rope.frame >> 8) == frame_base + M_LF_SWING_NEUTRAL
            && lara->rope.max_x_backward < M_HANG_SWING_ARC
            && lara->rope.max_x_forward < M_HANG_SWING_ARC) {
            Item_SwitchToAnim(item, LA(LA_JUMP_UP_TO_ROPE_END), 0);
            item->current_anim_state = LS(LS_ROPE_IDLE);
            item->goal_anim_state = LS(LS_ROPE_IDLE);
        }

        if (g_Input.jump) {
            Lara_Rope_JumpOff(item);
        }
    } else if (
        item->frame_num
        == M_GetLaraAnim(LA_ROPE_IDLE_TO_SWING)->frame_base + M_LF_KICK_PUSH) {
        Lara_Rope_ApplyVelocity(item->rot.y, 128);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_rope_swing). TRX_DC_ASMOFF6 bit 33554432 turns
// it off.
extern void dc_lara_col_rope_swing(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_RopeSwing(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 33554432u) != 0) {
        M_RopeSwingC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = false;
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[28] = {
        (uint32_t)item,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)M_CAM_SWING_DISTANCE,
        (uint32_t)Lara_Rope_UpdateSwing,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)(LA(LA_ROPE_SWING)),
        (uint32_t)M_RSBase,
        (uint32_t)&g_Input,
        (uint32_t)&lara->rope.last_x_rot,
        (uint32_t)M_MAX_SWING_ARC,
        (uint32_t)Lara_Rope_ApplyVelocity,
        (uint32_t)&item->rot.y,
        (uint32_t)&lara->rope.direction,
        (uint32_t)&lara->rope.frame,
        (uint32_t)&lara->rope.d_frame,
        (uint32_t)&lara->rope.frame_rate,
        (uint32_t)&item->frame_num,
        (uint32_t)M_LF_SWING_NEUTRAL,
        (uint32_t)&lara->rope.max_x_backward,
        (uint32_t)&lara->rope.max_x_forward,
        (uint32_t)M_HANG_SWING_ARC,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_JUMP_UP_TO_ROPE_END)),
        (uint32_t)&item->current_anim_state,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_ROPE_IDLE)),
        (uint32_t)Lara_Rope_JumpOff,
        (uint32_t)(int32_t)(M_GetLaraAnim(LA_ROPE_IDLE_TO_SWING)->frame_base + M_LF_KICK_PUSH),
    };
    dc_lara_col_rope_swing(c);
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
        M_RopeSwingC(item, coll);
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
                "[colropeswing-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colropeswing-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeSwing M_RopeSwingC
#endif

REGISTER_LARA_COL(LS_ROPE_IDLE, M_RopeIdle)
REGISTER_LARA_COL(LS_ROPE_FORWARD, M_RopeSwing)
REGISTER_LARA_COL(LS_ROPE_BACK, M_RopeSwing)
