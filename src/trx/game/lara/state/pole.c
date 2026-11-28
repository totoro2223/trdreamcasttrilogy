#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
    #include <trx/game/camera.h>
#endif

#define M_TURN_RATE 256

static void M_DefaultC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_pole). TRX_DC_ASMOFF6 bit 16384 turns
// it off.
extern void dc_lara_pole(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Default(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16384u) != 0) {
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
    const uint32_t c[10] = {
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_POLE_LEFT),
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_POLE_IDLE),
        (uint32_t)&item->rot.y,
        (uint32_t)M_TURN_RATE,
    };
    dc_lara_pole(c);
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
                "[poledefault-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[poledefault-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Default M_DefaultC
#endif

static void M_PoleSpinC(ITEM *const item, COLL_INFO *const coll)
{
    M_Default(item, coll);

    const bool turning = item->current_anim_state == LS(LS_POLE_LEFT)
        ? g_Input.left
        : g_Input.right;
    if (!turning || !g_Input.action || g_Input.forward || g_Input.back
        || item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_POLE_IDLE);
    } else if (item->current_anim_state == LS(LS_POLE_LEFT)) {
        item->rot.y += M_TURN_RATE;
    } else {
        item->rot.y -= M_TURN_RATE;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_pole). TRX_DC_ASMOFF6 bit 16384 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_PoleSpin(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16384u) != 0) {
        M_PoleSpinC(item, coll);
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
        1,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_POLE_LEFT),
        (uint32_t)&g_Input,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_POLE_IDLE),
        (uint32_t)&item->rot.y,
        (uint32_t)M_TURN_RATE,
    };
    dc_lara_pole(c);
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
        M_PoleSpinC(item, coll);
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
                "[polespin-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[polespin-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_PoleSpin M_PoleSpinC
#endif

REGISTER_LARA_STATE(LS_POLE_IDLE, M_Default)
REGISTER_LARA_STATE(LS_POLE_UP, M_Default)
REGISTER_LARA_STATE(LS_POLE_DOWN, M_Default)
REGISTER_LARA_STATE(LS_POLE_LEFT, M_PoleSpin)
REGISTER_LARA_STATE(LS_POLE_RIGHT, M_PoleSpin)
