#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/rope.h>
#include <trx/game/lara/util.h>
#include <trx/game/rope.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

#define M_TURN_RATE 256
#define M_CAM_CLIMB_ANGLE 5460
#define M_TOP_SEGMENT 4
#define M_BOTTOM_SEGMENT 21

static void M_RopeIdleC(ITEM *const item, COLL_INFO *const coll)
{
    if (!g_Input.action) {
        Lara_Rope_FallOff(item);
    }

    if (g_Input.look) {
        Lara_Look_UpDown();
    }
}

#if defined(__DREAMCAST__)
_Static_assert(sizeof(XYZ_32) == 12 && sizeof(((ROPE *)0)->mesh_segments[0]) == 12, "dc_lara_rope");
// In assembly (creature_sh4.S, dc_lara_rope). TRX_DC_ASMOFF6 bit 32768 turns
// it off.
extern void dc_lara_rope(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_RopeIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 32768u) != 0) {
        M_RopeIdleC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !g_Input.look && g_Input.action;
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
        0,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->rope.y_rot,
        (uint32_t)M_TURN_RATE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_IDLE),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_CLIMB_ANGLE,
        (uint32_t)Item_GetAnim,
        (uint32_t)&item->frame_num,
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)&lara->rope.count,
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.offset,
        (uint32_t)&lara->rope.down_vel,
        (uint32_t)Rope_Get,
        (uint32_t)&lara->rope.index,
        (uint32_t)offsetof(ROPE, mesh_segments),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_ROPE_DOWN),
        (uint32_t)M_BOTTOM_SEGMENT,
    };
    dc_lara_rope(c);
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
                "[ropeidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ropeidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeIdle M_RopeIdleC
#endif

static void M_RopeTurnLeftC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.action) {
        if (g_Input.left) {
            lara->rope.y_rot += M_TURN_RATE;
        } else {
            item->goal_anim_state = LS(LS_ROPE_IDLE);
        }
    } else {
        Lara_Rope_FallOff(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_rope). TRX_DC_ASMOFF6 bit 32768 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_RopeTurnLeft(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 32768u) != 0) {
        M_RopeTurnLeftC(item, coll);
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
    const uint32_t c[25] = {
        (uint32_t)item,
        1,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->rope.y_rot,
        (uint32_t)M_TURN_RATE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_IDLE),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_CLIMB_ANGLE,
        (uint32_t)Item_GetAnim,
        (uint32_t)&item->frame_num,
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)&lara->rope.count,
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.offset,
        (uint32_t)&lara->rope.down_vel,
        (uint32_t)Rope_Get,
        (uint32_t)&lara->rope.index,
        (uint32_t)offsetof(ROPE, mesh_segments),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_ROPE_DOWN),
        (uint32_t)M_BOTTOM_SEGMENT,
    };
    dc_lara_rope(c);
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
        M_RopeTurnLeftC(item, coll);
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
                "[ropeleft-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ropeleft-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeTurnLeft M_RopeTurnLeftC
#endif

static void M_RopeTurnRightC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.action) {
        if (g_Input.right) {
            lara->rope.y_rot -= M_TURN_RATE;
        } else {
            item->goal_anim_state = LS(LS_ROPE_IDLE);
        }
    } else {
        Lara_Rope_FallOff(item);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_rope). TRX_DC_ASMOFF6 bit 32768 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_RopeTurnRight(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 32768u) != 0) {
        M_RopeTurnRightC(item, coll);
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
    const uint32_t c[25] = {
        (uint32_t)item,
        2,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->rope.y_rot,
        (uint32_t)M_TURN_RATE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_IDLE),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_CLIMB_ANGLE,
        (uint32_t)Item_GetAnim,
        (uint32_t)&item->frame_num,
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)&lara->rope.count,
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.offset,
        (uint32_t)&lara->rope.down_vel,
        (uint32_t)Rope_Get,
        (uint32_t)&lara->rope.index,
        (uint32_t)offsetof(ROPE, mesh_segments),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_ROPE_DOWN),
        (uint32_t)M_BOTTOM_SEGMENT,
    };
    dc_lara_rope(c);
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
        M_RopeTurnRightC(item, coll);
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
                "[roperight-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[roperight-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeTurnRight M_RopeTurnRightC
#endif

static void M_RopeClimbC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.roll) {
        Lara_Rope_FallOff(item);
        return;
    }

    g_Camera.target_angle = M_CAM_CLIMB_ANGLE;

    const ANIM *const anim = Item_GetAnim(item);
    if (item->frame_num == anim->frame_end) {
        item->frame_num = anim->frame_base;
        lara->rope.segment -= 2;
    }

    if (!g_Input.forward || lara->rope.segment <= M_TOP_SEGMENT) {
        item->goal_anim_state = LS(LS_ROPE_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_rope). TRX_DC_ASMOFF6 bit 32768 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_RopeClimb(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 32768u) != 0) {
        M_RopeClimbC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !g_Input.roll;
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
        3,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->rope.y_rot,
        (uint32_t)M_TURN_RATE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_IDLE),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_CLIMB_ANGLE,
        (uint32_t)Item_GetAnim,
        (uint32_t)&item->frame_num,
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)&lara->rope.count,
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.offset,
        (uint32_t)&lara->rope.down_vel,
        (uint32_t)Rope_Get,
        (uint32_t)&lara->rope.index,
        (uint32_t)offsetof(ROPE, mesh_segments),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_ROPE_DOWN),
        (uint32_t)M_BOTTOM_SEGMENT,
    };
    dc_lara_rope(c);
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
        M_RopeClimbC(item, coll);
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
                "[ropeclimb-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ropeclimb-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeClimb M_RopeClimbC
#endif

static void M_RopeSlideC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!g_Input.action) {
        Lara_Rope_FallOff(item);
        return;
    }

    g_Camera.target_angle = M_CAM_CLIMB_ANGLE;

    if (lara->rope.count != 0) {
        if (lara->rope.flag == 0) {
            lara->rope.count++;
            lara->rope.offset += lara->rope.down_vel;
            if (lara->rope.count == 0) {
                lara->rope.flag = 1;
            }
            return;
        }
    } else if (lara->rope.flag == 0) {
        const ROPE *const rope = Rope_Get(lara->rope.index);
        lara->rope.offset = 0;
        lara->rope.down_vel =
            (uint32_t)(rope->mesh_segments[lara->rope.segment + 1].y
                       - rope->mesh_segments[lara->rope.segment].y)
            >> 17;
        lara->rope.count = 0;
        lara->rope.offset += lara->rope.down_vel;
        lara->rope.flag = 1;
        return;
    }

    const ANIM *const anim = Item_GetAnim(item);
    if (Item_TestAnimEqual(item, LA(LA_ROPE_DOWN))
        && item->frame_num == anim->frame_end) {
        item->frame_num = anim->frame_base;
        lara->rope.flag = 0;
        lara->rope.segment++;
        lara->rope.offset = 0;
    }

    if (!g_Input.back || lara->rope.segment >= M_BOTTOM_SEGMENT) {
        item->goal_anim_state = LS(LS_ROPE_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_rope). TRX_DC_ASMOFF6 bit 32768 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_RopeSlide(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 32768u) != 0) {
        M_RopeSlideC(item, coll);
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
    const uint32_t c[25] = {
        (uint32_t)item,
        4,
        (uint32_t)&g_Input,
        (uint32_t)Lara_Rope_FallOff,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->rope.y_rot,
        (uint32_t)M_TURN_RATE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_ROPE_IDLE),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)M_CAM_CLIMB_ANGLE,
        (uint32_t)Item_GetAnim,
        (uint32_t)&item->frame_num,
        (uint32_t)&lara->rope.segment,
        (uint32_t)M_TOP_SEGMENT,
        (uint32_t)&lara->rope.count,
        (uint32_t)&lara->rope.flag,
        (uint32_t)&lara->rope.offset,
        (uint32_t)&lara->rope.down_vel,
        (uint32_t)Rope_Get,
        (uint32_t)&lara->rope.index,
        (uint32_t)offsetof(ROPE, mesh_segments),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_ROPE_DOWN),
        (uint32_t)M_BOTTOM_SEGMENT,
    };
    dc_lara_rope(c);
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
        M_RopeSlideC(item, coll);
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
                "[ropeslide-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ropeslide-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_RopeSlide M_RopeSlideC
#endif

REGISTER_LARA_STATE(LS_ROPE_IDLE, M_RopeIdle)
REGISTER_LARA_STATE(LS_ROPE_FORWARD, M_RopeIdle)
REGISTER_LARA_STATE(LS_ROPE_BACK, M_RopeIdle)
REGISTER_LARA_STATE(LS_ROPE_LEFT, M_RopeTurnLeft)
REGISTER_LARA_STATE(LS_ROPE_RIGHT, M_RopeTurnRight)
REGISTER_LARA_STATE(LS_ROPE_CLIMB, M_RopeClimb)
REGISTER_LARA_STATE(LS_ROPE_SLIDE, M_RopeSlide)
