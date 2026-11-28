#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/input.h>
#include <trx/game/interpolation.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/version.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

// clang-format off
#define M_CAM_HANG_ANGLE             0
#define M_CAM_HANG_ELEVATION         (-60 * DEG_1)              // = -10920
#define M_CAM_CLIMB_LEFT_ANGLE       (-30 * DEG_1)              // = -5460
#define M_CAM_CLIMB_LEFT_ELEVATION   (-15 * DEG_1)              // = -2730
#define M_CAM_CLIMB_RIGHT_ANGLE      (-M_CAM_CLIMB_LEFT_ANGLE)  // = 5460
#define M_CAM_CLIMB_RIGHT_ELEVATION  M_CAM_CLIMB_LEFT_ELEVATION // = -2730
#define M_CAM_CLIMB_STANCE_ELEVATION (-20 * DEG_1)              // = -3640
#define M_CAM_CLIMBING_ELEVATION     (30 * DEG_1)               // = 5460
#define M_CAM_CLIMB_END_ELEVATION    (-45 * DEG_1)              // = -8190
#define M_CAM_CLIMB_DOWN_ELEVATION   M_CAM_CLIMB_END_ELEVATION  // = -8190
#define M_CAM_CORNER_ELEVATION       (-6144)                    // = -33.75 deg
#define M_LF_HANG                    21
// clang-format on

static void M_HangC(ITEM *const item, COLL_INFO *const coll)
{
    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_STOP);
        return;
    }

    if (g_Config.gameplay.look_mode != LOOK_MODE_RESTRICTED && g_Input.look) {
        Lara_Look_UpDown();
    }

    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.target_angle = M_CAM_HANG_ANGLE;
    g_Camera.target_elevation = M_CAM_HANG_ELEVATION;
    if (Lara_Col_IsCornerShimmyActive()) {
        // The collision routine decides between shimmying and corner
        // traversal (TR4 behavior).
        return;
    }
    if (g_Input.left || g_Input.step_left) {
        item->goal_anim_state = Lara_Col_GetShimmyState(LS_SHIMMY_LEFT);
    } else if (g_Input.right || g_Input.step_right) {
        item->goal_anim_state = Lara_Col_GetShimmyState(LS_SHIMMY_RIGHT);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_hang). TRX_DC_ASMOFF6 bit 524288 turns
// it off.
extern void dc_lara_hang(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Hang(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 524288u) != 0) {
        M_HangC(item, coll);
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
    const uint32_t c[42] = {
        (uint32_t)item,
        0,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Input,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_HANG_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_HANG_ELEVATION),
        (uint32_t)Lara_Col_IsCornerShimmyActive,
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_SHIMMY_LEFT)),
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_STANCE_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_LEFT)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_RIGHT)),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)(LS(LS_JUMP_BACK)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ELEVATION),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LS(LS_CLIMBING)),
        (uint32_t)(int32_t)(M_CAM_CLIMBING_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_DOWN)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_DOWN_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_END)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)(int32_t)(M_CAM_CLIMB_END_ELEVATION),
    };
    dc_lara_hang(c);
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
        M_HangC(item, coll);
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
                "[hang-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[hang-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Hang M_HangC
#endif

static void M_SetCornerAnim(
    ITEM *const item, COLL_INFO *const coll, const int16_t rot,
    const LARA_ANIMATION_ID hang_end_anim,
    const LARA_ANIMATION_ID ladder_end_anim)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    if (item->hit_points <= 0) {
        item->goal_anim_state = LS(LS_JUMP_FORWARD);
        item->current_anim_state = LS(LS_JUMP_FORWARD);
        Item_SwitchToAnim(item, LA(LA_FALL_START), 0);
        item->pos.y += STEP_L;
        item->gravity = true;
        item->speed = 2;
        item->fall_speed = 1;
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->gun_status = LGS_ARMLESS;
        item->rot.y += rot / 2;
        return;
    }

    // Once the turn animation has advanced to its ending, teleport Lara
    // to the position computed by the corner test and snap her back to
    // the idle hold on the other face.
    const bool on_ladder = Item_TestAnimEqual(item, LA(ladder_end_anim));
    if (!on_ladder && !Item_TestAnimEqual(item, LA(hang_end_anim))) {
        return;
    }

    if (on_ladder) {
        Item_SwitchToAnim(item, LA(LA_LADDER_IDLE), 0);
        item->goal_anim_state = LS(LS_CLIMB_STANCE);
        item->current_anim_state = LS(LS_CLIMB_STANCE);
    } else {
        Item_SwitchToAnim(item, LA(LA_REACH_TO_HANG), M_LF_HANG);
        item->goal_anim_state = LS(LS_HANG);
        item->current_anim_state = LS(LS_HANG);
    }

    if (g_Camera.type == CAM_CHASE && on_ladder
        && (ladder_end_anim == LA_LADDER_CORNER_RIGHT_OUTER_END
            || ladder_end_anim == LA_LADDER_CORNER_LEFT_OUTER_END)) {
        // Some camera strategies will be unable to LOS through the corner from
        // Lara's old position to her new, so will become stuck. Force a
        // transitional target update with Lara placed at the corner.
        // TODO: investigate alternatives to this approach
        item->pos = XYZ_32_OffsetYaw(item->pos, item->rot.y - rot, STEP_L);
        g_Camera.speed = 1;
        Camera_Update();
    }

    const LARA_INFO *const lara = Lara_GetLaraInfo();
    coll->old_pos.x = lara->corner_pos.x;
    coll->old_pos.z = lara->corner_pos.z;
    item->pos.x = lara->corner_pos.x;
    item->pos.z = lara->corner_pos.z;
    item->rot.y += rot;
    Interpolation_RememberItem(item);
}

#if defined(__DREAMCAST__)
// M_SetCornerAnim's help for the camera past an outer ladder corner.
static void M_CNCamera(
    ITEM *const item, const int32_t rot, const int32_t on_ladder,
    const int32_t outer)
{
    if (g_Camera.type == CAM_CHASE && on_ladder && outer) {
        item->pos = XYZ_32_OffsetYaw(item->pos, item->rot.y - rot, STEP_L);
        g_Camera.speed = 1;
        Camera_Update();
    }
}
#endif

static void M_ShimmyCornerOuterLeftC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = DEG_90;
    g_Camera.target_elevation = M_CAM_CORNER_ELEVATION;
    M_SetCornerAnim(
        item, coll, DEG_90, LA_HANG_CORNER_LEFT_OUTER_END,
        LA_LADDER_CORNER_LEFT_OUTER_END);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_corner). TRX_DC_ASMOFF6 bit 8388608 turns
// it off.
extern void dc_lara_corner(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_ShimmyCornerOuterLeft(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8388608u) != 0) {
        M_ShimmyCornerOuterLeftC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_LADDER_CORNER_LEFT_OUTER_END));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[37] = {
        (uint32_t)item,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(DEG_90),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_CORNER_ELEVATION),
        (uint32_t)&item->hit_points,
        (uint32_t)(int32_t)(DEG_90),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_JUMP_FORWARD)),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_FALL_START)),
        (uint32_t)&item->pos.y,
        (uint32_t)&item->gravity,
        (uint32_t)&item->speed,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&item->rot.y,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)(LA(LA_LADDER_CORNER_LEFT_OUTER_END)),
        (uint32_t)(int32_t)(LA(LA_HANG_CORNER_LEFT_OUTER_END)),
        (uint32_t)(int32_t)(LA(LA_LADDER_IDLE)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LA(LA_REACH_TO_HANG)),
        (uint32_t)M_LF_HANG,
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)M_CNCamera,
        (uint32_t)&coll->old_pos.x,
        (uint32_t)&coll->old_pos.z,
        (uint32_t)&lara->corner_pos.x,
        (uint32_t)&lara->corner_pos.z,
        (uint32_t)&item->pos.x,
        (uint32_t)&item->pos.z,
        (uint32_t)Interpolation_RememberItem,
        1,
    };
    dc_lara_corner(c);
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
        M_ShimmyCornerOuterLeftC(item, coll);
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
                "[cornerol-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[cornerol-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ShimmyCornerOuterLeft M_ShimmyCornerOuterLeftC
#endif

static void M_ShimmyCornerOuterRightC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = -DEG_90;
    g_Camera.target_elevation = M_CAM_CORNER_ELEVATION;
    M_SetCornerAnim(
        item, coll, -DEG_90, LA_HANG_CORNER_RIGHT_OUTER_END,
        LA_LADDER_CORNER_RIGHT_OUTER_END);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_corner). TRX_DC_ASMOFF6 bit 8388608 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_ShimmyCornerOuterRight(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8388608u) != 0) {
        M_ShimmyCornerOuterRightC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_LADDER_CORNER_RIGHT_OUTER_END));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[37] = {
        (uint32_t)item,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(-DEG_90),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_CORNER_ELEVATION),
        (uint32_t)&item->hit_points,
        (uint32_t)(int32_t)(-DEG_90),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_JUMP_FORWARD)),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_FALL_START)),
        (uint32_t)&item->pos.y,
        (uint32_t)&item->gravity,
        (uint32_t)&item->speed,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&item->rot.y,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)(LA(LA_LADDER_CORNER_RIGHT_OUTER_END)),
        (uint32_t)(int32_t)(LA(LA_HANG_CORNER_RIGHT_OUTER_END)),
        (uint32_t)(int32_t)(LA(LA_LADDER_IDLE)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LA(LA_REACH_TO_HANG)),
        (uint32_t)M_LF_HANG,
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)M_CNCamera,
        (uint32_t)&coll->old_pos.x,
        (uint32_t)&coll->old_pos.z,
        (uint32_t)&lara->corner_pos.x,
        (uint32_t)&lara->corner_pos.z,
        (uint32_t)&item->pos.x,
        (uint32_t)&item->pos.z,
        (uint32_t)Interpolation_RememberItem,
        1,
    };
    dc_lara_corner(c);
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
        M_ShimmyCornerOuterRightC(item, coll);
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
                "[corneror-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[corneror-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ShimmyCornerOuterRight M_ShimmyCornerOuterRightC
#endif

static void M_ShimmyCornerInnerLeftC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = -DEG_90;
    g_Camera.target_elevation = M_CAM_CORNER_ELEVATION;
    M_SetCornerAnim(
        item, coll, -DEG_90, LA_HANG_CORNER_LEFT_INNER_END,
        LA_LADDER_CORNER_LEFT_INNER_END);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_corner). TRX_DC_ASMOFF6 bit 8388608 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_ShimmyCornerInnerLeft(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8388608u) != 0) {
        M_ShimmyCornerInnerLeftC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_LADDER_CORNER_LEFT_INNER_END));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[37] = {
        (uint32_t)item,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(-DEG_90),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_CORNER_ELEVATION),
        (uint32_t)&item->hit_points,
        (uint32_t)(int32_t)(-DEG_90),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_JUMP_FORWARD)),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_FALL_START)),
        (uint32_t)&item->pos.y,
        (uint32_t)&item->gravity,
        (uint32_t)&item->speed,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&item->rot.y,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)(LA(LA_LADDER_CORNER_LEFT_INNER_END)),
        (uint32_t)(int32_t)(LA(LA_HANG_CORNER_LEFT_INNER_END)),
        (uint32_t)(int32_t)(LA(LA_LADDER_IDLE)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LA(LA_REACH_TO_HANG)),
        (uint32_t)M_LF_HANG,
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)M_CNCamera,
        (uint32_t)&coll->old_pos.x,
        (uint32_t)&coll->old_pos.z,
        (uint32_t)&lara->corner_pos.x,
        (uint32_t)&lara->corner_pos.z,
        (uint32_t)&item->pos.x,
        (uint32_t)&item->pos.z,
        (uint32_t)Interpolation_RememberItem,
        0,
    };
    dc_lara_corner(c);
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
        M_ShimmyCornerInnerLeftC(item, coll);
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
                "[corneril-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[corneril-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ShimmyCornerInnerLeft M_ShimmyCornerInnerLeftC
#endif

static void M_ShimmyCornerInnerRightC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = DEG_90;
    g_Camera.target_elevation = M_CAM_CORNER_ELEVATION;
    M_SetCornerAnim(
        item, coll, DEG_90, LA_HANG_CORNER_RIGHT_INNER_END,
        LA_LADDER_CORNER_RIGHT_INNER_END);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_corner). TRX_DC_ASMOFF6 bit 8388608 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_ShimmyCornerInnerRight(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 8388608u) != 0) {
        M_ShimmyCornerInnerRightC(item, coll);
        return;
    }
    LARA_INFO *const lara = Lara_GetLaraInfo();
    (void)lara;
    #if defined(DC_EMIT_VERIFY)
    const bool check = !Item_TestAnimEqual(item, LA(LA_LADDER_CORNER_RIGHT_INNER_END));
    static ITEM item0;
    static LARA_INFO lara0;
    static COLL_INFO coll0;
    static CAMERA_INFO camera0;
    item0 = *item;
    lara0 = *lara;
    coll0 = *coll;
    camera0 = g_Camera;
    #endif
    const uint32_t c[37] = {
        (uint32_t)item,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(DEG_90),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_CORNER_ELEVATION),
        (uint32_t)&item->hit_points,
        (uint32_t)(int32_t)(DEG_90),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_JUMP_FORWARD)),
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_FALL_START)),
        (uint32_t)&item->pos.y,
        (uint32_t)&item->gravity,
        (uint32_t)&item->speed,
        (uint32_t)&item->fall_speed,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&item->rot.y,
        (uint32_t)Item_TestAnimEqual,
        (uint32_t)(int32_t)(LA(LA_LADDER_CORNER_RIGHT_INNER_END)),
        (uint32_t)(int32_t)(LA(LA_HANG_CORNER_RIGHT_INNER_END)),
        (uint32_t)(int32_t)(LA(LA_LADDER_IDLE)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LA(LA_REACH_TO_HANG)),
        (uint32_t)M_LF_HANG,
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)M_CNCamera,
        (uint32_t)&coll->old_pos.x,
        (uint32_t)&coll->old_pos.z,
        (uint32_t)&lara->corner_pos.x,
        (uint32_t)&lara->corner_pos.z,
        (uint32_t)&item->pos.x,
        (uint32_t)&item->pos.z,
        (uint32_t)Interpolation_RememberItem,
        0,
    };
    dc_lara_corner(c);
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
        M_ShimmyCornerInnerRightC(item, coll);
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
                "[cornerir-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[cornerir-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_ShimmyCornerInnerRight M_ShimmyCornerInnerRightC
#endif

static void M_ShimmyC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.target_angle = M_CAM_HANG_ANGLE;
    g_Camera.target_elevation = M_CAM_HANG_ELEVATION;

    const bool stop = item->current_anim_state == LS(LS_SHIMMY_LEFT)
        ? (!g_Input.left && !g_Input.step_left)
        : (!g_Input.right && !g_Input.step_right);
    if (stop) {
        item->goal_anim_state = LS(LS_HANG);
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_hang). TRX_DC_ASMOFF6 bit 524288 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Shimmy(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 524288u) != 0) {
        M_ShimmyC(item, coll);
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
    const uint32_t c[42] = {
        (uint32_t)item,
        1,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Input,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_HANG_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_HANG_ELEVATION),
        (uint32_t)Lara_Col_IsCornerShimmyActive,
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_SHIMMY_LEFT)),
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_STANCE_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_LEFT)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_RIGHT)),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)(LS(LS_JUMP_BACK)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ELEVATION),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LS(LS_CLIMBING)),
        (uint32_t)(int32_t)(M_CAM_CLIMBING_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_DOWN)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_DOWN_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_END)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)(int32_t)(M_CAM_CLIMB_END_ELEVATION),
    };
    dc_lara_hang(c);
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
        M_ShimmyC(item, coll);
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
                "[shimmy-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[shimmy-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Shimmy M_ShimmyC
#endif

static void M_StanceLadderC(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    g_Camera.target_elevation = M_CAM_CLIMB_STANCE_ELEVATION;

    if (g_Input.look) {
        Lara_Look_UpDown();
    }

    if (g_Input.left || g_Input.step_left) {
        item->goal_anim_state = LS(LS_CLIMB_LEFT);
        lara->move_angle = item->rot.y - DEG_90;
    } else if (g_Input.right || g_Input.step_right) {
        item->goal_anim_state = LS(LS_CLIMB_RIGHT);
        lara->move_angle = item->rot.y + DEG_90;
    } else if (g_Input.jump) {
        item->goal_anim_state = LS(LS_JUMP_BACK);
        lara->gun_status = LGS_ARMLESS;
        lara->move_angle = item->rot.y + DEG_180;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_hang). TRX_DC_ASMOFF6 bit 524288 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_StanceLadder(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 524288u) != 0) {
        M_StanceLadderC(item, coll);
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
    const uint32_t c[42] = {
        (uint32_t)item,
        2,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Input,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_HANG_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_HANG_ELEVATION),
        (uint32_t)Lara_Col_IsCornerShimmyActive,
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_SHIMMY_LEFT)),
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_STANCE_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_LEFT)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_RIGHT)),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)(LS(LS_JUMP_BACK)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ELEVATION),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LS(LS_CLIMBING)),
        (uint32_t)(int32_t)(M_CAM_CLIMBING_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_DOWN)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_DOWN_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_END)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)(int32_t)(M_CAM_CLIMB_END_ELEVATION),
    };
    dc_lara_hang(c);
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
        M_StanceLadderC(item, coll);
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
                "[ladder-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ladder-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_StanceLadder M_StanceLadderC
#endif

static void M_SideLadderC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    if (item->current_anim_state == LS(LS_CLIMB_LEFT)) {
        g_Camera.target_angle = M_CAM_CLIMB_LEFT_ANGLE;
        g_Camera.target_elevation = M_CAM_CLIMB_LEFT_ELEVATION;
        if (!g_Input.left && !g_Input.step_left) {
            item->goal_anim_state = LS(LS_CLIMB_STANCE);
        }
    } else {
        g_Camera.target_angle = M_CAM_CLIMB_RIGHT_ANGLE;
        g_Camera.target_elevation = M_CAM_CLIMB_RIGHT_ELEVATION;
        if (!g_Input.right && !g_Input.step_right) {
            item->goal_anim_state = LS(LS_CLIMB_STANCE);
        }
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_hang). TRX_DC_ASMOFF6 bit 524288 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_SideLadder(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 524288u) != 0) {
        M_SideLadderC(item, coll);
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
    const uint32_t c[42] = {
        (uint32_t)item,
        3,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Input,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_HANG_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_HANG_ELEVATION),
        (uint32_t)Lara_Col_IsCornerShimmyActive,
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_SHIMMY_LEFT)),
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_STANCE_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_LEFT)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_RIGHT)),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)(LS(LS_JUMP_BACK)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ELEVATION),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LS(LS_CLIMBING)),
        (uint32_t)(int32_t)(M_CAM_CLIMBING_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_DOWN)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_DOWN_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_END)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)(int32_t)(M_CAM_CLIMB_END_ELEVATION),
    };
    dc_lara_hang(c);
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
        M_SideLadderC(item, coll);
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
                "[ladderside-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ladderside-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SideLadder M_SideLadderC
#endif

static void M_UpDownLadderC(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    switch (LS_U(item->current_anim_state)) {
    case LS_CLIMBING:
        g_Camera.target_elevation = M_CAM_CLIMBING_ELEVATION;
        break;
    case LS_CLIMB_DOWN:
        g_Camera.target_elevation = M_CAM_CLIMB_DOWN_ELEVATION;
        break;
    case LS_CLIMB_END:
        g_Camera.flags = CF_FOLLOW_CENTRE;
        g_Camera.target_angle = M_CAM_CLIMB_END_ELEVATION;
        break;
    default:
        break;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_hang). TRX_DC_ASMOFF6 bit 524288 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_UpDownLadder(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 524288u) != 0) {
        M_UpDownLadderC(item, coll);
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
    const uint32_t c[42] = {
        (uint32_t)item,
        4,
        (uint32_t)((uint8_t *)coll + ((offsetof(COLL_INFO, hit_static) + 2) & ~(size_t)1)),
        (uint32_t)&item->hit_points,
        (uint32_t)&item->goal_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&g_Config.gameplay.look_mode,
        (uint32_t)LOOK_MODE_RESTRICTED,
        (uint32_t)Lara_Look_UpDown,
        (uint32_t)&g_Input,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)(int32_t)(M_CAM_HANG_ANGLE),
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)(int32_t)(M_CAM_HANG_ELEVATION),
        (uint32_t)Lara_Col_IsCornerShimmyActive,
        (uint32_t)Lara_Col_GetShimmyState,
        (uint32_t)LS_SHIMMY_LEFT,
        (uint32_t)LS_SHIMMY_RIGHT,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_SHIMMY_LEFT)),
        (uint32_t)(int32_t)(LS(LS_HANG)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_STANCE_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_LEFT)),
        (uint32_t)(int32_t)(LS(LS_CLIMB_RIGHT)),
        (uint32_t)&lara->move_angle,
        (uint32_t)&item->rot.y,
        (uint32_t)(int32_t)(LS(LS_JUMP_BACK)),
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_LEFT_ELEVATION),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ANGLE),
        (uint32_t)(int32_t)(M_CAM_CLIMB_RIGHT_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_STANCE)),
        (uint32_t)(int32_t)(LS(LS_CLIMBING)),
        (uint32_t)(int32_t)(M_CAM_CLIMBING_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_DOWN)),
        (uint32_t)(int32_t)(M_CAM_CLIMB_DOWN_ELEVATION),
        (uint32_t)(int32_t)(LS(LS_CLIMB_END)),
        (uint32_t)&g_Camera.flags,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)(int32_t)(M_CAM_CLIMB_END_ELEVATION),
    };
    dc_lara_hang(c);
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
        M_UpDownLadderC(item, coll);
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
                "[ladderupdown-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[ladderupdown-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_UpDownLadder M_UpDownLadderC
#endif

// clang-format off
REGISTER_LARA_STATE(LS_HANG,               M_Hang)
REGISTER_LARA_STATE(LS_SHIMMY_LEFT,        M_Shimmy)
REGISTER_LARA_STATE(LS_SHIMMY_RIGHT,       M_Shimmy)
REGISTER_LARA_STATE(LS_SHIMMY_OUTER_LEFT,  M_ShimmyCornerOuterLeft)
REGISTER_LARA_STATE(LS_SHIMMY_OUTER_RIGHT, M_ShimmyCornerOuterRight)
REGISTER_LARA_STATE(LS_SHIMMY_INNER_LEFT,  M_ShimmyCornerInnerLeft)
REGISTER_LARA_STATE(LS_SHIMMY_INNER_RIGHT, M_ShimmyCornerInnerRight)
REGISTER_LARA_STATE(LS_CLIMB_STANCE,       M_StanceLadder)
REGISTER_LARA_STATE(LS_CLIMB_LEFT,         M_SideLadder)
REGISTER_LARA_STATE(LS_CLIMB_RIGHT,        M_SideLadder)
REGISTER_LARA_STATE(LS_CLIMBING,           M_UpDownLadder)
REGISTER_LARA_STATE(LS_CLIMB_DOWN,         M_UpDownLadder)
REGISTER_LARA_STATE(LS_CLIMB_END,          M_UpDownLadder)
// clang-format on
