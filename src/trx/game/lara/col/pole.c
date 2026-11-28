#include <trx/core/math.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/rooms.h>
#include <trx/game/sound.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
    #include <trx/game/camera.h>
#endif

// clang-format off
#define M_RADIUS               100
#define M_BAD_NEG              (-384)
#define M_BAD_CEILING          192
#define M_CLIMB_UP_CLEARANCE   WALL_L
#define M_TURN_RATE            256
#define M_LET_GO_SHIFT         64
#define M_FLOOR_SNAP_PROBE     762
#define M_SLIDE_ACCELERATION   256
#define M_SLIDE_DECELERATION   1024
#define M_SLIDE_MAX_VELOCITY   16384
#define M_LF_JUMP_RELEASE      (-2)
// clang-format on

static int32_t m_SlideVelocity = 0;

static int32_t M_GetCeilingClearance(const ITEM *const item)
{
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    return item->pos.y - Room_GetCeiling(sector, item->pos);
}

#if defined(__DREAMCAST__)
static void M_PLLetGo(ITEM *const item)
{
    item->pos = XYZ_32_OffsetYaw(item->pos, item->rot.y, -M_LET_GO_SHIFT);
}

static void M_PLSnap(ITEM *const item)
{
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    item->floor = Room_GetHeight(
        sector,
        (XYZ_32) {
            .x = item->pos.x,
            .y = item->pos.y - M_FLOOR_SNAP_PROBE,
            .z = item->pos.z,
        });
    item->pos.y = item->floor;
}
#endif

static void M_PoleIdleC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_FAST_FALL);
        return;
    }

    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (Item_TestAnimEqual(item, LA(LA_POLE_JUMP))
        && Item_TestFrameEqual(item, M_LF_JUMP_RELEASE)) {
        lara->gun_status = LGS_ARMLESS;
    }

    if (!Item_TestAnimEqual(item, LA(LA_POLE_IDLE))) {
        return;
    }

    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = M_BAD_NEG;
    coll->bad_ceiling = M_BAD_CEILING;
    coll->radius = M_RADIUS;
    coll->slopes_are_walls = 1;
    lara->move_angle = item->rot.y;
    Lara_Col_GetInfo(item, coll);

    if (g_Input.action) {
        item->goal_anim_state = LS(LS_POLE_IDLE);

        if (g_Input.left) {
            item->goal_anim_state = LS(LS_POLE_LEFT);
        } else if (g_Input.right) {
            item->goal_anim_state = LS(LS_POLE_RIGHT);
        }

        if (g_Input.look) {
            Lara_Look_UpDown();
        }

        if (g_Input.forward) {
            if (M_GetCeilingClearance(item) > M_CLIMB_UP_CLEARANCE) {
                item->goal_anim_state = LS(LS_POLE_UP);
            }
        } else if (g_Input.back && coll->side_mid.floor > 0) {
            item->goal_anim_state = LS(LS_POLE_DOWN);
            m_SlideVelocity = 0;
        }

        if (g_Input.jump) {
            item->goal_anim_state = LS(LS_JUMP_BACK);
        }
    } else if (coll->side_mid.floor <= 0) {
        item->goal_anim_state = LS(LS_STOP);
    } else {
        item->goal_anim_state = LS(LS_FAST_FALL);
        item->pos = XYZ_32_OffsetYaw(item->pos, item->rot.y, -M_LET_GO_SHIFT);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_pole). TRX_DC_ASMOFF6 bit 65536 turns
// it off.
extern void dc_lara_col_pole(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_PoleIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 65536u) != 0) {
        M_PoleIdleC(item, coll);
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
    const uint32_t c[44] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_POLE_JUMP),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)LA(LA_POLE_IDLE),
        (uint32_t)NO_BAD_POS,
        (uint32_t)M_BAD_NEG,
        (uint32_t)M_BAD_CEILING,
        (uint32_t)M_RADIUS,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)&g_Input,
        (uint32_t)(int32_t)LS(LS_POLE_IDLE),
        (uint32_t)(int32_t)LS(LS_POLE_LEFT),
        (uint32_t)(int32_t)LS(LS_POLE_RIGHT),
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)M_GetCeilingClearance,
        (uint32_t)M_CLIMB_UP_CLEARANCE,
        (uint32_t)(int32_t)LS(LS_POLE_UP),
        (uint32_t)(int32_t)LS(LS_POLE_DOWN),
        (uint32_t)&m_SlideVelocity,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_PLLetGo,
        (uint32_t)M_PLSnap,
        (uint32_t)M_TURN_RATE,
        (uint32_t)(int32_t)LA(LA_POLE_CLIMB_DOWN_TO_IDLE),
        (uint32_t)M_SLIDE_DECELERATION,
        (uint32_t)M_SLIDE_ACCELERATION,
        (uint32_t)M_SLIDE_MAX_VELOCITY,
        (uint32_t)Sound_Effect,
        (uint32_t)SFX_LARA_POLE_LOOP,
        (uint32_t)&item->pos,
        (uint32_t)SPM_NORMAL,
        (uint32_t)&item->pos.y,
    };
    dc_lara_col_pole(c);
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
        M_PoleIdleC(item, coll);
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
                "[colpoleidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colpoleidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PoleIdle M_PoleIdleC
#endif

static void M_PoleUpC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    if (!g_Input.forward || !g_Input.action || item->hit_points <= 0
        || M_GetCeilingClearance(item) < M_CLIMB_UP_CLEARANCE) {
        item->goal_anim_state = LS(LS_POLE_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_pole). TRX_DC_ASMOFF6 bit 65536 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PoleUp(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 65536u) != 0) {
        M_PoleUpC(item, coll);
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
    const uint32_t c[44] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_POLE_JUMP),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)LA(LA_POLE_IDLE),
        (uint32_t)NO_BAD_POS,
        (uint32_t)M_BAD_NEG,
        (uint32_t)M_BAD_CEILING,
        (uint32_t)M_RADIUS,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)&g_Input,
        (uint32_t)(int32_t)LS(LS_POLE_IDLE),
        (uint32_t)(int32_t)LS(LS_POLE_LEFT),
        (uint32_t)(int32_t)LS(LS_POLE_RIGHT),
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)M_GetCeilingClearance,
        (uint32_t)M_CLIMB_UP_CLEARANCE,
        (uint32_t)(int32_t)LS(LS_POLE_UP),
        (uint32_t)(int32_t)LS(LS_POLE_DOWN),
        (uint32_t)&m_SlideVelocity,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_PLLetGo,
        (uint32_t)M_PLSnap,
        (uint32_t)M_TURN_RATE,
        (uint32_t)(int32_t)LA(LA_POLE_CLIMB_DOWN_TO_IDLE),
        (uint32_t)M_SLIDE_DECELERATION,
        (uint32_t)M_SLIDE_ACCELERATION,
        (uint32_t)M_SLIDE_MAX_VELOCITY,
        (uint32_t)Sound_Effect,
        (uint32_t)SFX_LARA_POLE_LOOP,
        (uint32_t)&item->pos,
        (uint32_t)SPM_NORMAL,
        (uint32_t)&item->pos.y,
    };
    dc_lara_col_pole(c);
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
        M_PoleUpC(item, coll);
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
                "[colpoleup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colpoleup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PoleUp M_PoleUpC
#endif

static void M_PoleDownC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    if (!g_Input.back || !g_Input.action || item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_POLE_IDLE);
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    coll->bad_pos = NO_BAD_POS;
    coll->bad_neg = M_BAD_NEG;
    coll->bad_ceiling = 0;
    coll->radius = M_RADIUS;
    coll->slopes_are_walls = 1;
    lara->move_angle = item->rot.y;
    Lara_Col_GetInfo(item, coll);

    if (coll->side_mid.floor < 0) {
        int16_t room_num = item->room_num;
        const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
        item->floor = Room_GetHeight(
            sector,
            (XYZ_32) {
                .x = item->pos.x,
                .y = item->pos.y - M_FLOOR_SNAP_PROBE,
                .z = item->pos.z,
            });
        item->pos.y = item->floor;
        item->goal_anim_state = LS(LS_POLE_IDLE);
        m_SlideVelocity = 0;
    }

    if (g_Input.left) {
        item->rot.y += M_TURN_RATE;
    } else if (g_Input.right) {
        item->rot.y -= M_TURN_RATE;
    }

    if (Item_TestAnimEqual(item, LA(LA_POLE_CLIMB_DOWN_TO_IDLE))) {
        m_SlideVelocity -= M_SLIDE_DECELERATION;
    } else {
        m_SlideVelocity += M_SLIDE_ACCELERATION;
    }
    CLAMP(m_SlideVelocity, 0, M_SLIDE_MAX_VELOCITY);

    Sound_Effect(SFX_LARA_POLE_LOOP, &item->pos, SPM_NORMAL);
    item->pos.y += m_SlideVelocity >> 8;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_col_pole). TRX_DC_ASMOFF6 bit 65536 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PoleDown(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 65536u) != 0) {
        M_PoleDownC(item, coll);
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
    const uint32_t c[44] = {
        (uint32_t)item,
        (uint32_t)coll,
        2,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_FAST_FALL),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_POLE_JUMP),
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)LA(LA_POLE_IDLE),
        (uint32_t)NO_BAD_POS,
        (uint32_t)M_BAD_NEG,
        (uint32_t)M_BAD_CEILING,
        (uint32_t)M_RADIUS,
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)Lara_Col_GetInfo,
        (uint32_t)&g_Input,
        (uint32_t)(int32_t)LS(LS_POLE_IDLE),
        (uint32_t)(int32_t)LS(LS_POLE_LEFT),
        (uint32_t)(int32_t)LS(LS_POLE_RIGHT),
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)M_GetCeilingClearance,
        (uint32_t)M_CLIMB_UP_CLEARANCE,
        (uint32_t)(int32_t)LS(LS_POLE_UP),
        (uint32_t)(int32_t)LS(LS_POLE_DOWN),
        (uint32_t)&m_SlideVelocity,
        (uint32_t)(int32_t)LS(LS_JUMP_BACK),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)M_PLLetGo,
        (uint32_t)M_PLSnap,
        (uint32_t)M_TURN_RATE,
        (uint32_t)(int32_t)LA(LA_POLE_CLIMB_DOWN_TO_IDLE),
        (uint32_t)M_SLIDE_DECELERATION,
        (uint32_t)M_SLIDE_ACCELERATION,
        (uint32_t)M_SLIDE_MAX_VELOCITY,
        (uint32_t)Sound_Effect,
        (uint32_t)SFX_LARA_POLE_LOOP,
        (uint32_t)&item->pos,
        (uint32_t)SPM_NORMAL,
        (uint32_t)&item->pos.y,
    };
    dc_lara_col_pole(c);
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
        M_PoleDownC(item, coll);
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
                "[colpoledown-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[colpoledown-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PoleDown M_PoleDownC
#endif

REGISTER_LARA_COL(LS_POLE_IDLE, M_PoleIdle)
REGISTER_LARA_COL(LS_POLE_UP, M_PoleUp)
REGISTER_LARA_COL(LS_POLE_DOWN, M_PoleDown)
