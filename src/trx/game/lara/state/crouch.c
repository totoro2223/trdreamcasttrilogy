#include <trx/config.h>
#include <trx/core/utils.h>
#include <trx/game/camera.h>
#include <trx/game/collision/los.h>
#include <trx/game/gun/flare.h>
#include <trx/game/input.h>
#include <trx/game/items/anim.h>
#include <trx/game/lara.h>
#include <trx/game/lara/misc.h>
#include <trx/game/lara/util.h>
#include <trx/game/objects/general/flare_item.h>
#include <trx/game/rooms.h>
#include <trx/game/rooms/geometry.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

// clang-format off
#define M_CAM_CRAWL_ELEVATION  (-DEG_1 * 23)      // = -4186
#define M_CRAWL_TURN_RATE      ((DEG_1 * 2) + 45) // = 409
#define M_CRAWL_TURN_MAX       (DEG_1 * 3)        // = 546
#define M_CRAWL_TURN_SLOW      (DEG_1 * 3 / 2)    // = 273
#define M_JUMP_DIST            (STEP_L * 3)       // = 768
#define M_JUMP_HEIGHT          (STEP_L * 2)       // = 512
#define M_JUMP_START_SHIFT     (STEP_L * 3 / 8)   // = 96
#define M_JUMP_TARGET_SHIFT    (STEP_L * 5 / 8)   // = 160
// clang-format on

static const LARA_ANIMATION_ID m_CrouchCrawlEntryAnims[] = {
    // clang-format off
    LA_CROUCH_IDLE,
    LA_CROUCH_TURN_LEFT,
    LA_CROUCH_TURN_RIGHT,
    LA_STAND_TO_CROUCH_END,
    NO_CATALOG_ID,
    // clang-format on
};

static const LARA_ANIMATION_ID m_CrawlJumpAnims[] = {
    // clang-format off
    LA_CRAWL_IDLE,
    LA_CROUCH_TO_CRAWL_END,
    LA_CRAWL_FORWARD_TO_IDLE_END_RIGHT,
    LA_CRAWL_FORWARD_TO_IDLE_END_LEFT,
    LA_CROUCH_IDLE,
    NO_CATALOG_ID,
    // clang-format on
};

static bool M_CanEnterCrawlFromCrouch(const ITEM *const item)
{
    return item->current_anim_state == LS(LS_CROUCH_IDLE)
        && Item_GetRelativeFrame(item) > 1;
}

static bool M_CanCrouchRoll(const ITEM *const item, const LARA_INFO *const lara)
{
    if (!g_Config.gameplay.enable_crouch_roll || g_Input.draw
        || !g_Input.sprint) {
        return false;
    }

    if (item->current_anim_state == LS(LS_CROUCH_IDLE)
        && lara->gun_status != LGS_ARMLESS) {
        return false;
    }

    if (Room_Get(item->room_num)->flags.swamp) {
        return false;
    }

    if (!(g_Config.gameplay.enable_toggle_crouch ? lara->crouching
                                                 : g_Input.crouch)
        && (!lara->keep_crouched || lara->water_status == LWS_WADE)) {
        return false;
    }

    const int32_t height_far = Lara_FloorFront(item, item->rot.y, STEP_L * 2);
    const int32_t height_near = Lara_FloorFront(item, item->rot.y, STEP_L);
    if (height_far >= STEPUP_HEIGHT || height_near < -STEPUP_HEIGHT) {
        return false;
    }

    if (Item_TestAnimEqual(item, LA(LA_CRAWL_IDLE))) {
        if (!g_Config.gameplay.enable_responsive_crawl) {
            return false;
        }
    } else if (!Lara_HasAnimation(m_CrouchCrawlEntryAnims)) {
        return false;
    }

    if (Gun_Flare_HasExpired()) {
        return false;
    }

    return true;
}

static bool M_CanJumpDown(const ITEM *const item, const LARA_INFO *const lara)
{
    if (!g_Config.gameplay.enable_crawl_jump || !g_Input.jump) {
        return false;
    }

    if (item->current_anim_state == LS(LS_CROUCH_IDLE)
        && lara->gun_status != LGS_ARMLESS) {
        return false;
    }

    if (!Lara_HasAnimation(m_CrawlJumpAnims)) {
        return false;
    }

    const int32_t floor_front = Lara_FloorFront(item, item->rot.y, M_JUMP_DIST);
    const int32_t ceiling_front =
        Lara_CeilingFront(item, item->rot.y, M_JUMP_DIST, M_JUMP_HEIGHT);
    if (floor_front < M_JUMP_HEIGHT || ceiling_front == NO_HEIGHT
        || ceiling_front > 0) {
        return false;
    }

    const GAME_VECTOR start = {
        .x = item->pos.x,
        .y = item->pos.y - M_JUMP_START_SHIFT,
        .z = item->pos.z,
        .room_num = item->room_num,
    };
    GAME_VECTOR target = { .pos = XYZ_32_OffsetYaw(
                               start.pos, item->rot.y, M_JUMP_DIST) };
    target.y += M_JUMP_TARGET_SHIFT;
    return LOS_Check(&start, &target, false);
}

#if defined(__DREAMCAST__)
static int32_t M_CIEnter(const ITEM *const item)
{
    return M_CanEnterCrawlFromCrouch(item) ? 1 : 0;
}

static int32_t M_CIRoll(const ITEM *const item)
{
    return M_CanCrouchRoll(item, Lara_GetLaraInfo()) ? 1 : 0;
}

static int32_t M_CIJumpDown(const ITEM *const item)
{
    return M_CanJumpDown(item, Lara_GetLaraInfo()) ? 1 : 0;
}
#endif

static void M_CrouchIdleC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 1;
    coll->enable_baddie_push = 1;

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const bool crouch_active = g_Config.gameplay.enable_toggle_crouch
        ? lara->crouching || lara->keep_crouched
        : g_Input.crouch || lara->keep_crouched;
    lara->sprinting = false;
    lara->is_crouched = true;

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    if (lara->gun_status == LGS_ARMLESS || lara->gun_status == LGS_UNDRAW) {
        Lara_SmoothlyRotateMeshTo(&lara->torso_rot, 0, 0, LARA_TORSO_SMOOTHING);
    } else if (lara->gun_status == LGS_READY || lara->gun_status == LGS_DRAW) {
        Lara_SmoothlyRotateMeshTo(
            &lara->torso_rot, lara->head_rot.x, lara->head_rot.y,
            LARA_TORSO_SMOOTHING);
    }

    if ((g_Input.forward || g_Input.back) && crouch_active
        && lara->gun_status == LGS_ARMLESS && M_CanEnterCrawlFromCrouch(item)) {
        lara->torso_rot.x = 0;
        lara->torso_rot.y = 0;
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    if (M_CanCrouchRoll(item, lara)) {
        lara->torso_rot.x = 0;
        lara->torso_rot.y = 0;
        Item_SwitchToAnim(item, LA(LA_CROUCH_ROLL_FORWARD_START), 0);
        item->current_anim_state = LS(LS_CROUCH_ROLL);
        item->goal_anim_state = LS(LS_CROUCH_ROLL);
    } else if (crouch_active && M_CanJumpDown(item, lara)) {
        Lara_AnimateUntil(item, LS(LS_CRAWL_IDLE));
        item->goal_anim_state = LS(LS_CRAWL_JUMP_DOWN);
        lara->crouching = false;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch). TRX_DC_ASMOFF6 bit 16 turns
// it off.
extern void dc_lara_crouch(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_CrouchIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16u) != 0) {
        M_CrouchIdleC(item, coll);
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
    const uint32_t c[47] = {
        (uint32_t)item,
        (uint32_t)coll,
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&g_Input,
        (uint32_t)&lara->sprinting,
        (uint32_t)&lara->is_crouched,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)LGS_UNDRAW,
        (uint32_t)LGS_READY,
        (uint32_t)LGS_DRAW,
        (uint32_t)Lara_SmoothlyRotateMeshTo,
        (uint32_t)&lara->torso_rot,
        (uint32_t)&lara->head_rot.x,
        (uint32_t)&lara->head_rot.y,
        (uint32_t)M_CIEnter,
        (uint32_t)M_CIRoll,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_CROUCH_ROLL_FORWARD_START),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_ROLL),
        (uint32_t)M_CIJumpDown,
        (uint32_t)Lara_AnimateUntil,
        (uint32_t)(int32_t)LS(LS_CRAWL_JUMP_DOWN),
        (uint32_t)&g_Config.gameplay.enable_responsive_crawl,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_LEFT),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_RIGHT),
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CROUCH_TO_CRAWL_START),
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)LARA_TORSO_SMOOTHING,
    };
    dc_lara_crouch(c);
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
        M_CrouchIdleC(item, coll);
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
                "[crouchidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crouchidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrouchIdle M_CrouchIdleC
#endif

static void M_CrouchRollC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_elevation = -3640;
    item->goal_anim_state = LS(LS_CROUCH_IDLE);
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->torso_rot.x = 0;
    lara->torso_rot.y = 0;
    lara->is_crouched = true;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch_misc). TRX_DC_ASMOFF6 bit 8 turns
// it off.
extern void dc_lara_crouch_misc(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_CrouchRoll(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8u) != 0) {
        M_CrouchRollC(item, coll);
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
    const uint32_t c[11] = {
        0,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)-3640,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)&lara->is_crouched,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
    };
    dc_lara_crouch_misc(c);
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
        M_CrouchRollC(item, coll);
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
                "[crouchroll-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crouchroll-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrouchRoll M_CrouchRollC
#endif

static void M_CrouchTurnC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0 || !g_Config.gameplay.enable_responsive_crawl) {
        item->goal_anim_state = LS(LS_CROUCH_IDLE);
        return;
    }

    coll->enable_hit = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const bool crouch_active = g_Config.gameplay.enable_toggle_crouch
        ? lara->crouching || lara->keep_crouched
        : g_Input.crouch || lara->keep_crouched;
    if (!crouch_active) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    if (lara->gun_status == LGS_ARMLESS || lara->gun_status == LGS_UNDRAW) {
        Lara_SmoothlyRotateMeshTo(&lara->torso_rot, 0, 0, LARA_TORSO_SMOOTHING);
    } else if (lara->gun_status == LGS_READY || lara->gun_status == LGS_DRAW) {
        Lara_SmoothlyRotateMeshTo(
            &lara->torso_rot, lara->head_rot.x, lara->head_rot.y,
            LARA_TORSO_SMOOTHING);
    }

    if (M_CanCrouchRoll(item, lara)) {
        item->goal_anim_state = LS(LS_CROUCH_ROLL);
        return;
    }

    if ((g_Input.forward || g_Input.back) && crouch_active
        && lara->gun_status == LGS_ARMLESS) {
        lara->torso_rot.x = 0;
        lara->torso_rot.y = 0;
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    const bool left_turn = item->current_anim_state == LS(LS_CROUCH_TURN_LEFT);
    const bool continue_turn = left_turn ? g_Input.left : g_Input.right;
    if (continue_turn) {
        item->rot.y += left_turn ? -M_CRAWL_TURN_SLOW : M_CRAWL_TURN_SLOW;
        item->goal_anim_state =
            LS(left_turn ? LS_CROUCH_TURN_LEFT : LS_CROUCH_TURN_RIGHT);
    } else {
        item->goal_anim_state = LS(LS_CROUCH_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch). TRX_DC_ASMOFF6 bit 16 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrouchTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16u) != 0) {
        M_CrouchTurnC(item, coll);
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
    const uint32_t c[47] = {
        (uint32_t)item,
        (uint32_t)coll,
        1,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&g_Input,
        (uint32_t)&lara->sprinting,
        (uint32_t)&lara->is_crouched,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)LGS_UNDRAW,
        (uint32_t)LGS_READY,
        (uint32_t)LGS_DRAW,
        (uint32_t)Lara_SmoothlyRotateMeshTo,
        (uint32_t)&lara->torso_rot,
        (uint32_t)&lara->head_rot.x,
        (uint32_t)&lara->head_rot.y,
        (uint32_t)M_CIEnter,
        (uint32_t)M_CIRoll,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_CROUCH_ROLL_FORWARD_START),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_ROLL),
        (uint32_t)M_CIJumpDown,
        (uint32_t)Lara_AnimateUntil,
        (uint32_t)(int32_t)LS(LS_CRAWL_JUMP_DOWN),
        (uint32_t)&g_Config.gameplay.enable_responsive_crawl,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_LEFT),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_RIGHT),
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CROUCH_TO_CRAWL_START),
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)LARA_TORSO_SMOOTHING,
    };
    dc_lara_crouch(c);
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
        M_CrouchTurnC(item, coll);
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
                "[crouchturn-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crouchturn-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrouchTurn M_CrouchTurnC
#endif

static void M_CrawlIdleC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_DEATH);
        return;
    }

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->torso_rot.x = 0;
    lara->torso_rot.y = 0;
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    g_Camera.target_elevation = M_CAM_CRAWL_ELEVATION;

    if (Item_TestAnimEqual(item, LA(LA_CROUCH_TO_CRAWL_START))) {
        lara->gun_status = LGS_HANDS_BUSY;
    }

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (M_CanCrouchRoll(item, lara)) {
        Lara_AnimateUntil(item, LS(LS_CROUCH_IDLE));
        item->goal_anim_state = LS(LS_CROUCH_ROLL);
    } else if (M_CanJumpDown(item, lara)) {
        item->goal_anim_state = LS(LS_CRAWL_JUMP_DOWN);
        lara->crouching = false;
    }

    g_Camera.target_elevation = M_CAM_CRAWL_ELEVATION;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch). TRX_DC_ASMOFF6 bit 16 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrawlIdle(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16u) != 0) {
        M_CrawlIdleC(item, coll);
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
    const uint32_t c[47] = {
        (uint32_t)item,
        (uint32_t)coll,
        2,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&g_Input,
        (uint32_t)&lara->sprinting,
        (uint32_t)&lara->is_crouched,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)LGS_UNDRAW,
        (uint32_t)LGS_READY,
        (uint32_t)LGS_DRAW,
        (uint32_t)Lara_SmoothlyRotateMeshTo,
        (uint32_t)&lara->torso_rot,
        (uint32_t)&lara->head_rot.x,
        (uint32_t)&lara->head_rot.y,
        (uint32_t)M_CIEnter,
        (uint32_t)M_CIRoll,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)LA(LA_CROUCH_ROLL_FORWARD_START),
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_ROLL),
        (uint32_t)M_CIJumpDown,
        (uint32_t)Lara_AnimateUntil,
        (uint32_t)(int32_t)LS(LS_CRAWL_JUMP_DOWN),
        (uint32_t)&g_Config.gameplay.enable_responsive_crawl,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)(int32_t)LS(LS_STOP),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_LEFT),
        (uint32_t)(int32_t)LS(LS_CROUCH_TURN_RIGHT),
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)LS(LS_DEATH),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)LA(LA_CROUCH_TO_CRAWL_START),
        (uint32_t)LGS_HANDS_BUSY,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)LARA_TORSO_SMOOTHING,
    };
    dc_lara_crouch(c);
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
        M_CrawlIdleC(item, coll);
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
                "[crawlidle-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawlidle-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlIdle M_CrawlIdleC
#endif

static void M_CrawlForwardC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const bool crouch_active = g_Config.gameplay.enable_toggle_crouch
        ? lara->crouching
        : g_Input.crouch || lara->keep_crouched;
    lara->torso_rot.x = 0;
    lara->torso_rot.y = 0;
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    g_Camera.target_elevation = M_CAM_CRAWL_ELEVATION;

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (!g_Input.forward || (!crouch_active && !lara->keep_crouched)) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    if (g_Input.left) {
        lara->turn_rate -= M_CRAWL_TURN_RATE;
        CLAMPL(lara->turn_rate, -M_CRAWL_TURN_MAX);
    } else if (g_Input.right) {
        lara->turn_rate += M_CRAWL_TURN_RATE;
        CLAMPG(lara->turn_rate, M_CRAWL_TURN_MAX);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crawl). TRX_DC_ASMOFF6 bit 4 turns
// it off.
extern void dc_lara_crawl(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_CrawlForward(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 4u) != 0) {
        M_CrawlForwardC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        0,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)coll,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_TURN_LEFT),
        (uint32_t)&item->rot.y,
    };
    dc_lara_crawl(c);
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
        M_CrawlForwardC(item, coll);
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
                "[crawlfwd-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawlfwd-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlForward M_CrawlForwardC
#endif

static void M_CrawlTurnC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->torso_rot.x = 0;
    lara->torso_rot.y = 0;
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    g_Camera.target_elevation = M_CAM_CRAWL_ELEVATION;

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    const bool left_turn = item->current_anim_state == LS(LS_CRAWL_TURN_LEFT);
    item->rot.y += left_turn ? -M_CRAWL_TURN_SLOW : M_CRAWL_TURN_SLOW;

    if (!(left_turn ? g_Input.left : g_Input.right)) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crawl). TRX_DC_ASMOFF6 bit 4 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrawlTurn(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 4u) != 0) {
        M_CrawlTurnC(item, coll);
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
        1,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)coll,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_TURN_LEFT),
        (uint32_t)&item->rot.y,
    };
    dc_lara_crawl(c);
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
        M_CrawlTurnC(item, coll);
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
                "[crawlturn-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawlturn-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlTurn M_CrawlTurnC
#endif

static void M_CrawlBackC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
        return;
    }

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->torso_rot.x = 0;
    lara->torso_rot.y = 0;
    coll->enable_hit = 0;
    coll->enable_baddie_push = 1;
    g_Camera.target_elevation = M_CAM_CRAWL_ELEVATION;

    if (Lara_Col_TestSlide(item, coll)) {
        return;
    }

    if (g_Input.back) {
        if (g_Input.right) {
            lara->turn_rate -= M_CRAWL_TURN_RATE;
            CLAMPL(lara->turn_rate, -M_CRAWL_TURN_MAX);
        } else if (g_Input.left) {
            lara->turn_rate += M_CRAWL_TURN_RATE;
            CLAMPG(lara->turn_rate, M_CRAWL_TURN_MAX);
        }
    } else {
        item->goal_anim_state = LS(LS_CRAWL_IDLE);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crawl). TRX_DC_ASMOFF6 bit 4 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrawlBack(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 4u) != 0) {
        M_CrawlBackC(item, coll);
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
    const uint32_t c[21] = {
        (uint32_t)item,
        2,
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_IDLE),
        (uint32_t)&g_Input,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)M_CAM_CRAWL_ELEVATION,
        (uint32_t)Lara_Col_TestSlide,
        (uint32_t)coll,
        (uint32_t)&g_Config.gameplay.enable_toggle_crouch,
        (uint32_t)&lara->crouching,
        (uint32_t)&lara->keep_crouched,
        (uint32_t)&lara->turn_rate,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)LS(LS_CRAWL_TURN_LEFT),
        (uint32_t)&item->rot.y,
    };
    dc_lara_crawl(c);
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
        M_CrawlBackC(item, coll);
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
                "[crawlback-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawlback-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlBack M_CrawlBackC
#endif

static void M_CrawlJumpDownC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_baddie_push = 0;
    coll->enable_hit = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->gun_status = LGS_ARMLESS;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch_misc). TRX_DC_ASMOFF6 bit 8 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrawlJumpDown(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8u) != 0) {
        M_CrawlJumpDownC(item, coll);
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
    const uint32_t c[11] = {
        1,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)-3640,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)&lara->is_crouched,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
    };
    dc_lara_crouch_misc(c);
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
        M_CrawlJumpDownC(item, coll);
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
                "[crawljump-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawljump-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlJumpDown M_CrawlJumpDownC
#endif

static void M_CrawlClimbC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_baddie_push = 0;
    coll->enable_hit = 0;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_crouch_misc). TRX_DC_ASMOFF6 bit 8 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_CrawlClimb(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8u) != 0) {
        M_CrawlClimbC(item, coll);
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
    const uint32_t c[11] = {
        2,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)-3640,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)LS(LS_CROUCH_IDLE),
        (uint32_t)&lara->torso_rot.x,
        (uint32_t)&lara->torso_rot.y,
        (uint32_t)&lara->is_crouched,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
    };
    dc_lara_crouch_misc(c);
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
        M_CrawlClimbC(item, coll);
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
                "[crawlclimb-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[crawlclimb-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_CrawlClimb M_CrawlClimbC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_CROUCH_IDLE,       M_CrouchIdle)
REGISTER_LARA_STATE(LS_CROUCH_ROLL,       M_CrouchRoll)
REGISTER_LARA_STATE(LS_CROUCH_TURN_LEFT,  M_CrouchTurn)
REGISTER_LARA_STATE(LS_CROUCH_TURN_RIGHT, M_CrouchTurn)
REGISTER_LARA_STATE(LS_CRAWL_IDLE,        M_CrawlIdle)
REGISTER_LARA_STATE(LS_CRAWL_FORWARD,     M_CrawlForward)
REGISTER_LARA_STATE(LS_CRAWL_TURN_LEFT,   M_CrawlTurn)
REGISTER_LARA_STATE(LS_CRAWL_TURN_RIGHT,  M_CrawlTurn)
REGISTER_LARA_STATE(LS_CRAWL_BACK,        M_CrawlBack)
REGISTER_LARA_STATE(LS_CRAWL_JUMP_DOWN,   M_CrawlJumpDown)
REGISTER_LARA_STATE(LS_CRAWL_TO_CLIMB,    M_CrawlClimb)
REGISTER_LARA_STATE(LS_CLIMB_TO_CRAWL,    M_CrawlClimb)
// clang-format on
