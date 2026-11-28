#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
#endif

// clang-format off
#define M_FRICTION       6
#define M_LEAN_RATE      (2 * LARA_LEAN_RATE) // = 546
#define M_TURN_RATE      (2 * DEG_1)          // = 364
#define M_MAX_SURF_SPEED 60
#define M_MAX_SWIM_SPEED 200
// clang-format on

static void M_SwimTurn(ITEM *const item)
{
    if (g_Input.forward) {
        item->rot.x -= M_TURN_RATE;
    } else if (g_Input.back) {
        item->rot.x += M_TURN_RATE;
    }

    if (g_Config.gameplay.enable_tr2_swimming) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        if (g_Input.left) {
            lara->turn_rate -= LARA_TURN_RATE;
            CLAMPL(lara->turn_rate, -LARA_MED_TURN);
            item->rot.z -= M_LEAN_RATE;
        } else if (g_Input.right) {
            lara->turn_rate += LARA_TURN_RATE;
            CLAMPG(lara->turn_rate, LARA_MED_TURN);
            item->rot.z += M_LEAN_RATE;
        }
    } else {
        if (g_Input.left) {
            item->rot.y -= LARA_MED_TURN;
            item->rot.z -= M_LEAN_RATE;
        } else if (g_Input.right) {
            item->rot.y += LARA_MED_TURN;
            item->rot.z += M_LEAN_RATE;
        }
    }
}

static void M_TreadC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    if (g_Config.gameplay.enable_uw_roll && g_Input.roll) {
        item->current_anim_state = LS(LS_WATER_ROLL);
        Item_SwitchToAnim(item, LA(LA_UNDERWATER_ROLL_START), 0);
        return;
    }

    if (g_Config.gameplay.look_mode != LOOK_MODE_RESTRICTED && g_Input.look) {
        Lara_Look_UpDown();
    }

    M_SwimTurn(item);
    if (g_Input.jump) {
        item->goal_anim_state = LS(LS_SWIM);
    }
    item->fall_speed -= M_FRICTION;
    CLAMPL(item->fall_speed, 0);

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->gun_status == LGS_HANDS_BUSY) {
        lara->gun_status = LGS_ARMLESS;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_uw). TRX_DC_ASMOFF5 bit 536870912 turns
// it off.
extern void dc_lara_uw(const uint32_t *c);

static void M_Tread(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 536870912u) != 0) {
        M_TreadC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !(g_Input.look && g_Config.gameplay.look_mode != LOOK_MODE_RESTRICTED);
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[33] = {
        (uint32_t)item,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Config.gameplay.enable_uw_roll,
        (uint32_t)&g_Input,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_WATER_ROLL),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_UNDERWATER_ROLL_START),
        0,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Config.gameplay.enable_tr2_swimming,
        (uint32_t)&item->rot.x,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->rot.z,
        (uint32_t)&lara->turn_rate,
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_CHEAT,
        (uint32_t)&g_Config.gameplay.enable_tr2_swim_cancel,
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_UNDERWATER_SWIM_FORWARD,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)(int32_t)LS(LS_GLIDE),
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_uw(c);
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
        M_TreadC(item, coll);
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
                "[tread-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[tread-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Tread M_TreadC
#endif

static void M_SwimC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    if (g_Config.gameplay.enable_uw_roll && g_Input.roll) {
        item->current_anim_state = LS(LS_WATER_ROLL);
        Item_SwitchToAnim(item, LA(LA_UNDERWATER_ROLL_START), 0);
        return;
    }

    M_SwimTurn(item);
    item->fall_speed += 8;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (lara->water_status == LWS_CHEAT) {
        CLAMPG(item->fall_speed, M_MAX_SWIM_SPEED * 2);
    } else {
        CLAMPG(item->fall_speed, M_MAX_SWIM_SPEED);
    }

    if (!g_Input.jump) {
        item->goal_anim_state =
            LS(g_Config.gameplay.enable_tr2_swim_cancel
                       && Lara_State_IsResponsive(LA_UNDERWATER_SWIM_FORWARD)
                   ? LS_RESPONSIVE
                   : LS_GLIDE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_uw). TRX_DC_ASMOFF5 bit 536870912 turns
// it off.

static void M_Swim(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 536870912u) != 0) {
        M_SwimC(item, coll);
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
    const uint32_t c[33] = {
        (uint32_t)item,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Config.gameplay.enable_uw_roll,
        (uint32_t)&g_Input,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_WATER_ROLL),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_UNDERWATER_ROLL_START),
        1,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Config.gameplay.enable_tr2_swimming,
        (uint32_t)&item->rot.x,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->rot.z,
        (uint32_t)&lara->turn_rate,
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_CHEAT,
        (uint32_t)&g_Config.gameplay.enable_tr2_swim_cancel,
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_UNDERWATER_SWIM_FORWARD,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)(int32_t)LS(LS_GLIDE),
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_uw(c);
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
        M_SwimC(item, coll);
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
                "[swim-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[swim-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Swim M_SwimC
#endif

static void M_GlideC(ITEM *item, COLL_INFO *coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    if (g_Config.gameplay.enable_uw_roll && g_Input.roll) {
        item->current_anim_state = LS(LS_WATER_ROLL);
        Item_SwitchToAnim(item, LA(LA_UNDERWATER_ROLL_START), 0);
        return;
    }

    M_SwimTurn(item);
    if (g_Input.jump) {
        item->goal_anim_state = LS(LS_SWIM);
    }
    item->fall_speed -= M_FRICTION;
    CLAMPL(item->fall_speed, 0);
    if (item->fall_speed <= M_MAX_SWIM_SPEED * 2 / 3) {
        item->goal_anim_state = LS(LS_TREAD);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_uw). TRX_DC_ASMOFF5 bit 536870912 turns
// it off.

static void M_Glide(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 536870912u) != 0) {
        M_GlideC(item, coll);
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
    const uint32_t c[33] = {
        (uint32_t)item,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Config.gameplay.enable_uw_roll,
        (uint32_t)&g_Input,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_WATER_ROLL),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_UNDERWATER_ROLL_START),
        2,
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Config.gameplay.enable_tr2_swimming,
        (uint32_t)&item->rot.x,
        (uint32_t)&item->rot.y,
        (uint32_t)&item->rot.z,
        (uint32_t)&lara->turn_rate,
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_CHEAT,
        (uint32_t)&g_Config.gameplay.enable_tr2_swim_cancel,
        (uint32_t)Lara_State_IsResponsive,
        (uint32_t)LA_UNDERWATER_SWIM_FORWARD,
        (uint32_t)(int32_t)LS(LS_RESPONSIVE),
        (uint32_t)(int32_t)LS(LS_GLIDE),
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_uw(c);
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
        M_GlideC(item, coll);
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
                "[glide-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[glide-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Glide M_GlideC
#endif

static void M_TreadSurfaceC(ITEM *const item, COLL_INFO *const coll)
{
    item->fall_speed -= 4;
    CLAMPL(item->fall_speed, 0);

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    if (g_Input.look) {
        Lara_Look_UpDown();
        return;
    }

    if (g_Input.left) {
        item->rot.y -= LARA_SLOW_TURN;
    } else if (g_Input.right) {
        item->rot.y += LARA_SLOW_TURN;
    }

    if (g_Input.forward) {
        item->goal_anim_state = LS(LS_SURF_SWIM);
    } else if (g_Input.back) {
        item->goal_anim_state = LS(LS_SURF_BACK);
    }

    if (g_Input.step_left) {
        item->goal_anim_state = LS(LS_SURF_LEFT);
    } else if (g_Input.step_right) {
        item->goal_anim_state = LS(LS_SURF_RIGHT);
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (g_Input.jump) {
        lara->dive_timer++;
        if (lara->dive_timer == LARA_DIVE_WAIT) {
            Item_SwitchToAnim(item, LA(LA_ONWATER_DIVE), 0);
            item->goal_anim_state = LS(LS_SWIM);
            item->current_anim_state = LS(LS_DIVE);
            item->rot.x = -45 * DEG_1;
            item->fall_speed = 80;
            lara->water_status = LWS_UNDERWATER;
        }
    } else {
        lara->dive_timer = 0;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_surf). TRX_DC_ASMOFF5 bit 1073741824 turns
// it off.
extern void dc_lara_surf(const uint32_t *c);

static void M_TreadSurface(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1073741824u) != 0) {
        M_TreadSurfaceC(item, coll);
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
    const uint32_t c[25] = {
        (uint32_t)item,
        0,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_SURF_SWIM),
        (uint32_t)(int32_t)LS(LS_SURF_BACK),
        (uint32_t)(int32_t)LS(LS_SURF_LEFT),
        (uint32_t)(int32_t)LS(LS_SURF_RIGHT),
        (uint32_t)&lara->dive_timer,
        (uint32_t)LARA_DIVE_WAIT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ONWATER_DIVE),
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)&item->rot.x,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_UNDERWATER,
        (uint32_t)(int32_t)LS(LS_SURF_TREAD),
    };
    dc_lara_surf(c);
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
        M_TreadSurfaceC(item, coll);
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
                "[surftread-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[surftread-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_TreadSurface M_TreadSurfaceC
#endif

static void M_ForwardSurfaceC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->dive_timer = 0;
    if (g_Input.left) {
        item->rot.y -= LARA_SLOW_TURN;
    } else if (g_Input.right) {
        item->rot.y += LARA_SLOW_TURN;
    }
    if (!g_Input.forward || g_Input.jump) {
        item->goal_anim_state = LS(LS_SURF_TREAD);
    }
    item->fall_speed += 8;
    CLAMPG(item->fall_speed, M_MAX_SURF_SPEED);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_surf). TRX_DC_ASMOFF5 bit 1073741824 turns
// it off.

static void M_ForwardSurface(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1073741824u) != 0) {
        M_ForwardSurfaceC(item, coll);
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
        1,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_SURF_SWIM),
        (uint32_t)(int32_t)LS(LS_SURF_BACK),
        (uint32_t)(int32_t)LS(LS_SURF_LEFT),
        (uint32_t)(int32_t)LS(LS_SURF_RIGHT),
        (uint32_t)&lara->dive_timer,
        (uint32_t)LARA_DIVE_WAIT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ONWATER_DIVE),
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)&item->rot.x,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_UNDERWATER,
        (uint32_t)(int32_t)LS(LS_SURF_TREAD),
    };
    dc_lara_surf(c);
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
        M_ForwardSurfaceC(item, coll);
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
                "[surfswim-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[surfswim-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ForwardSurface M_ForwardSurfaceC
#endif

static void M_SideBackSurfaceC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_UW_DEATH);
        return;
    }

    coll->enable_hit = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->dive_timer = 0;

    if (g_Input.left) {
        item->rot.y -= M_TURN_RATE;
    } else if (g_Input.right) {
        item->rot.y += M_TURN_RATE;
    }

    bool stop = false;
    switch (LS_U(item->current_anim_state)) {
    case LS_SURF_BACK:
        stop = !g_Input.back;
        break;
    case LS_SURF_LEFT:
        stop = !g_Input.step_left;
        break;
    case LS_SURF_RIGHT:
        stop = !g_Input.step_right;
        break;
    default:
        break;
    }

    if (stop) {
        item->goal_anim_state = LS(LS_SURF_TREAD);
    }

    item->fall_speed += 8;
    CLAMPG(item->fall_speed, M_MAX_SURF_SPEED);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_surf). TRX_DC_ASMOFF5 bit 1073741824 turns
// it off.

static void M_SideBackSurface(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 1073741824u) != 0) {
        M_SideBackSurfaceC(item, coll);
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
        2,
        (uint32_t)&item->fall_speed,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_UW_DEATH),
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_SURF_SWIM),
        (uint32_t)(int32_t)LS(LS_SURF_BACK),
        (uint32_t)(int32_t)LS(LS_SURF_LEFT),
        (uint32_t)(int32_t)LS(LS_SURF_RIGHT),
        (uint32_t)&lara->dive_timer,
        (uint32_t)LARA_DIVE_WAIT,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_ONWATER_DIVE),
        (uint32_t)(int32_t)LS(LS_SWIM),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_DIVE),
        (uint32_t)&item->rot.x,
        (uint32_t)&lara->water_status,
        (uint32_t)LWS_UNDERWATER,
        (uint32_t)(int32_t)LS(LS_SURF_TREAD),
    };
    dc_lara_surf(c);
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
        M_SideBackSurfaceC(item, coll);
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
                "[surfside-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[surfside-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SideBackSurface M_SideBackSurfaceC
#endif

static void M_DiveC(ITEM *const item, COLL_INFO *const coll)
{
    if (g_Input.forward) {
        item->rot.x -= DEG_1;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_swim_misc). TRX_DC_ASMOFF5 bit 2147483648 turns
// it off.
extern void dc_lara_swim_misc(const uint32_t *c);

static void M_Dive(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2147483648u) != 0) {
        M_DiveC(item, coll);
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
        (uint32_t)&g_Input,
        (uint32_t)&item->rot.x,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_swim_misc(c);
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
        M_DiveC(item, coll);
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
                "[dive-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[dive-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Dive M_DiveC
#endif

static void M_UWDeathC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    item->gravity = false;
    item->fall_speed -= 8;
    CLAMPL(item->fall_speed, 0);

    if (item->rot.x >= -M_TURN_RATE && item->rot.x <= M_TURN_RATE) {
        item->rot.x = 0;
    } else if (item->rot.x >= 0) {
        item->rot.x -= M_TURN_RATE;
    } else {
        item->rot.x += M_TURN_RATE;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_swim_misc). TRX_DC_ASMOFF5 bit 2147483648 turns
// it off.

static void M_UWDeath(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2147483648u) != 0) {
        M_UWDeathC(item, coll);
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
        (uint32_t)&g_Input,
        (uint32_t)&item->rot.x,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_swim_misc(c);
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
        M_UWDeathC(item, coll);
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
                "[uwdeath-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[uwdeath-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UWDeath M_UWDeathC
#endif

static void M_WaterOutC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.flags = CF_FOLLOW_CENTRE;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_swim_misc). TRX_DC_ASMOFF5 bit 2147483648 turns
// it off.

static void M_WaterOut(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2147483648u) != 0) {
        M_WaterOutC(item, coll);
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
        2,
        (uint32_t)&g_Input,
        (uint32_t)&item->rot.x,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_swim_misc(c);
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
        M_WaterOutC(item, coll);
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
                "[waterout-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[waterout-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_WaterOut M_WaterOutC
#endif

static void M_UWTwistC(ITEM *const item, COLL_INFO *const coll)
{
    item->fall_speed = 0;
    item->goal_anim_state = LS(LS_TREAD);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_swim_misc). TRX_DC_ASMOFF5 bit 2147483648 turns
// it off.

static void M_UWTwist(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff5 & 2147483648u) != 0) {
        M_UWTwistC(item, coll);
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
        3,
        (uint32_t)&g_Input,
        (uint32_t)&item->rot.x,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->gravity,
        (uint32_t)&item->fall_speed,
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_TREAD),
    };
    dc_lara_swim_misc(c);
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
        M_UWTwistC(item, coll);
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
                "[uwtwist-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[uwtwist-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UWTwist M_UWTwistC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_TREAD,      M_Tread)
REGISTER_LARA_STATE(LS_SWIM,       M_Swim)
REGISTER_LARA_STATE(LS_GLIDE,      M_Glide)
REGISTER_LARA_STATE(LS_SURF_TREAD, M_TreadSurface)
REGISTER_LARA_STATE(LS_SURF_SWIM,  M_ForwardSurface)
REGISTER_LARA_STATE(LS_DIVE,       M_Dive)
REGISTER_LARA_STATE(LS_UW_DEATH,   M_UWDeath)
REGISTER_LARA_STATE(LS_SURF_BACK,  M_SideBackSurface)
REGISTER_LARA_STATE(LS_SURF_LEFT,  M_SideBackSurface)
REGISTER_LARA_STATE(LS_SURF_RIGHT, M_SideBackSurface)
REGISTER_LARA_STATE(LS_WATER_OUT,  M_WaterOut)
REGISTER_LARA_STATE(LS_WATER_ROLL, M_UWTwist)
// clang-format on
