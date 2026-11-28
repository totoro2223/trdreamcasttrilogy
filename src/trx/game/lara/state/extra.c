#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/clock.h>
#include <trx/game/collision.h>
#include <trx/game/game.h>
#include <trx/game/interpolation.h>
#include <trx/game/inventory.h>
#include <trx/game/lara.h>
#include <trx/game/lara/util.h>
#include <trx/game/music.h>
#include <trx/game/objects/effects/twinkle.h>
#include <trx/game/random.h>
#include <trx/game/rooms.h>
#include <trx/game/sparks/spawners.h>
#include <trx/game/stats.h>
#include <trx/game/ui/menu.h>
#include <trx/game/viewport.h>

#if defined(__DREAMCAST__)
    #include <trx/core/log.h>

    #include <stddef.h>
    #include <string.h>
extern uint32_t g_DC_AsmOff4;
extern uint32_t g_DC_AsmOff5;
extern uint32_t g_DC_AsmOff6;
#endif

// clang-format off
#define M_LF_PICKUP_SCION              44
#define M_LF_PICKUP_GOLD_BAR           113
#define M_LF_SHARK_DEATH_END           56
#define M_LF_SHARK_DEATH_TIMER_DELAY   25
#define M_LF_TREX_DEATH_TIMER_DELAY    45
#define M_LF_YETI_DEATH_TIMER_DELAY    70
#define M_LF_DRAGON_DAGGER_PULLED      1
#define M_LF_DRAGON_DAGGER_STORED      180
#define M_LF_DRAGON_DAGGER_DISPLAY     210
#define M_LF_DRAGON_DAGGER_ANIM_END    239
#define M_LF_START_HOUSE_BEGIN         1
#define M_LF_START_HOUSE_DAGGER_STORED 401
#define M_LF_SHOWER_START              1
#define M_LF_SHOWER_SHOTGUN_PICKUP     316
#define M_CAM_YETI_KILL_ANGLE         (160 * DEG_1) // = 29120
#define M_CAM_YETI_KILL_DISTANCE      (3 * WALL_L)  // = 3072
#define M_CAM_SHARK_KILL_ANGLE        (160 * DEG_1) // = 29120
#define M_CAM_SHARK_KILL_DISTANCE     (3 * WALL_L)  // = 3072
#define M_CAM_AIRLOCK_ANGLE           (80 * DEG_1)  // = 14560
#define M_CAM_AIRLOCK_ELEVATION       (-25 * DEG_1) // = -4550
#define M_CAM_GONG_BONG_ANGLE         (-25 * DEG_1) // = -4550
#define M_CAM_GONG_BONG_ELEVATION     (-20 * DEG_1) // = -3640
#define M_CAM_GONG_BONG_DISTANCE      (3 * WALL_L)  // = 3072
#define M_CAM_BEAST_KILL_ANGLE        (170 * DEG_1) // = 30940
#define M_CAM_BEAST_KILL_ELEVATION    (-25 * DEG_1) // = -4550
#define M_CAM_TORSO_KILL_DISTANCE     (2 * WALL_L)  // = 2048
// clang-format on

typedef struct {
    int16_t frame_idx;
    LARA_MESH mesh;
} M_MIDAS_STEP;

static const M_MIDAS_STEP m_MidasSteps[] = {
    { .frame_idx = 5, .mesh = LM_FOOT_L },
    { .frame_idx = 5, .mesh = LM_FOOT_R },
    { .frame_idx = 70, .mesh = LM_CALF_L },
    { .frame_idx = 90, .mesh = LM_THIGH_L },
    { .frame_idx = 100, .mesh = LM_CALF_R },
    { .frame_idx = 120, .mesh = LM_HIPS },
    { .frame_idx = 120, .mesh = LM_THIGH_R },
    { .frame_idx = 135, .mesh = LM_TORSO },
    { .frame_idx = 150, .mesh = LM_UARM_L },
    { .frame_idx = 163, .mesh = LM_LARM_L },
    { .frame_idx = 174, .mesh = LM_HAND_L },
    { .frame_idx = 186, .mesh = LM_UARM_R },
    { .frame_idx = 195, .mesh = LM_LARM_R },
    { .frame_idx = 218, .mesh = LM_HAND_R },
    { .frame_idx = 225, .mesh = LM_HEAD },
};

static void M_ScionPedestal(ITEM *const item, COLL_INFO *const coll)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    if (!Item_TestFrameEqual(item, M_LF_PICKUP_SCION)
        || lara->interact_target.item_num == NO_ITEM) {
        return;
    }

    ITEM *const scion = Item_Get(lara->interact_target.item_num);
    const ITEM_ACTION_SLOT action =
        ItemAction_IDToSlot(ITEM_ACTION_FINISH_LEVEL);
    if (!Anim_HasFXCommand(Item_GetAnim(item), action)) {
        UI_ShowPickup(scion->object_id);
    }

    Inv_AddItem(scion->object_id);
    Item_SetVisible(scion, false);
    Item_DetachFromRoom(lara->interact_target.item_num);
    Stats_AddPickup();
    lara->interact_target.item_num = NO_ITEM;
}

static void M_UseMidas(ITEM *const item, COLL_INFO *const coll)
{
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;
    Twinkle_SparkleItem(item, (1 << LM_HAND_L) | (1 << LM_HAND_R));

    if (Item_TestFrameEqual(item, M_LF_PICKUP_GOLD_BAR)) {
        UI_ShowPickup(O_PUZZLE_ITEM_1);
        Inv_RemoveItem(O_LEAD_BAR_ITEM);
        Inv_AddItem(O_PUZZLE_ITEM_1);
        LARA_INFO *const lara = Lara_GetLaraInfo();
        lara->interact_target.item_num = NO_ITEM;
    }
}

static void M_MidasKill(ITEM *const item, COLL_INFO *const coll)
{
    item->gravity = false;
    coll->enable_hit = 0;
    coll->enable_baddie_push = 0;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    const int32_t frame_num = Item_GetRelativeFrame(item);

    for (size_t i = 0; i < ARRAY_SIZE(m_MidasSteps); i++) {
        const M_MIDAS_STEP *const step = &m_MidasSteps[i];
        if (step->frame_idx > frame_num) {
            continue;
        }

        lara->mesh_effects |= (1 << step->mesh);
        Lara_Skin_SwapSingleExtra(step->mesh, LS_EXTRA_MIDAS_KILL);
    }

    Twinkle_SparkleItem(item, lara->mesh_effects);
}

#if defined(__DREAMCAST__)
static void M_XMFloor(ITEM *const item)
{
    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    item->pos.y = Room_GetHeight(sector, item->pos);
}

static void M_XMHips(ITEM *const item)
{
    XYZ_32 pos = {};
    Lara_GetMeshPos(LM_HIPS, &pos);
    item->pos.x = pos.x;
    item->pos.z = pos.z;
    Interpolation_RememberItem(item);
}
#endif

static void M_BreathC(ITEM *const item, COLL_INFO *const coll)
{
    Item_SwitchToAnim(item, LA(LA_STAND_IDLE), 0);
    item->goal_anim_state = LS(LS_STOP);
    item->current_anim_state = LS(LS_STOP);
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->extra_anim = false;
    lara->gun_status = LGS_ARMLESS;
    if (g_Camera.type != CAM_HEAVY) {
        g_Camera.type = CAM_CHASE;
    }
    Viewport_AlterFOV(-1, FOV_MODE_GAME);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_misc). TRX_DC_ASMOFF6 bit 2147483648 turns
// it off.
extern void dc_lara_extra_misc(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_Breath(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2147483648u) != 0) {
        M_BreathC(item, coll);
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
    const uint32_t c[29] = {
        (uint32_t)item,
        0,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_STAND_IDLE)),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&lara->extra_anim,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_HEAVY,
        (uint32_t)CAM_CHASE,
        (uint32_t)Viewport_AlterFOV,
        (uint32_t)FOV_MODE_GAME,
        (uint32_t)&g_Camera.num,
        (uint32_t)Camera_GetDynamicFixedObjectIdx,
        (uint32_t)CAM_FIXED,
        (uint32_t)&g_Camera.speed,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Kill,
        (uint32_t)M_XMFloor,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_Animate,
        (uint32_t)&g_Config.gameplay.enable_cinematics,
        (uint32_t)M_XMHips,
    };
    dc_lara_extra_misc(c);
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
        M_BreathC(item, coll);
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
                "[breath-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[breath-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Breath M_BreathC
#endif

#if defined(__DREAMCAST__)
static int32_t M_XCWater(const ITEM *const item)
{
    return Room_GetWaterHeight(item->pos, item->room_num);
}
#endif

static void M_YetiKillC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_YETI_KILL_ANGLE;
    g_Camera.target_distance = M_CAM_YETI_KILL_DISTANCE;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->hit_direction = DIR_UNKNOWN;
    if (Item_TestFrameRange(item, 0, M_LF_YETI_DEATH_TIMER_DELAY)) {
        lara->death_timer = 1;
    }
}

#if defined(__DREAMCAST__)
_Static_assert(sizeof(CAMERA_FLAGS) == 4 && sizeof(CAMERA_TYPE) == 4, "dc_lara_extra_cam");
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern void dc_lara_extra_cam(const uint32_t *c);
extern uint32_t g_DC_AsmOff6;

static void M_YetiKill(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_YetiKillC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        0,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_YETI_KILL_ANGLE),
        (uint32_t)(int32_t)(M_CAM_YETI_KILL_DISTANCE),
        (uint32_t)(int32_t)(0),
        (uint32_t)(int32_t)(M_LF_YETI_DEATH_TIMER_DELAY),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_YetiKillC(item, coll);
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
                "[yetikill-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[yetikill-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_YetiKill M_YetiKillC
#endif

static void M_SharkKillC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_SHARK_KILL_ANGLE;
    g_Camera.target_distance = M_CAM_SHARK_KILL_DISTANCE;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->hit_direction = DIR_UNKNOWN;

    if (Item_TestFrameEqual(item, M_LF_SHARK_DEATH_END)) {
        const int32_t water_height =
            Room_GetWaterHeight(item->pos, item->room_num);
        if (water_height != NO_HEIGHT && water_height < item->pos.y - 100) {
            item->pos.y -= 5;
        }
    }

    if (Item_TestFrameRange(item, 0, M_LF_SHARK_DEATH_TIMER_DELAY)) {
        lara->death_timer = 1;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_SharkKill(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_SharkKillC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        1,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_SHARK_KILL_ANGLE),
        (uint32_t)(int32_t)(M_CAM_SHARK_KILL_DISTANCE),
        (uint32_t)(int32_t)(0),
        (uint32_t)(int32_t)(M_LF_SHARK_DEATH_TIMER_DELAY),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_SharkKillC(item, coll);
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
                "[sharkkill-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[sharkkill-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_SharkKill M_SharkKillC
#endif

static void M_AirlockC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_AIRLOCK_ANGLE;
    g_Camera.target_elevation = M_CAM_AIRLOCK_ELEVATION;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_Airlock(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_AirlockC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        2,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_AIRLOCK_ANGLE),
        (uint32_t)(int32_t)(0),
        (uint32_t)(int32_t)(M_CAM_AIRLOCK_ELEVATION),
        (uint32_t)(int32_t)(0),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_AirlockC(item, coll);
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
                "[airlock-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[airlock-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_Airlock M_AirlockC
#endif

static void M_GongBongC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.target_angle = M_CAM_GONG_BONG_ANGLE;
    g_Camera.target_elevation = M_CAM_GONG_BONG_ELEVATION;
    g_Camera.target_distance = M_CAM_GONG_BONG_DISTANCE;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_GongBong(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_GongBongC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        3,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_GONG_BONG_ANGLE),
        (uint32_t)(int32_t)(M_CAM_GONG_BONG_DISTANCE),
        (uint32_t)(int32_t)(M_CAM_GONG_BONG_ELEVATION),
        (uint32_t)(int32_t)(0),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_GongBongC(item, coll);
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
                "[gongbong-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[gongbong-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_GongBong M_GongBongC
#endif

static void M_BeastKillC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.flags = CF_FOLLOW_CENTRE;
    g_Camera.target_angle = M_CAM_BEAST_KILL_ANGLE;
    g_Camera.target_elevation = M_CAM_BEAST_KILL_ELEVATION;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->hit_direction = DIR_UNKNOWN;

    if (item->current_anim_state == LS_EXTRA_TREX_KILL) {
        if (Item_TestFrameRange(item, 0, M_LF_TREX_DEATH_TIMER_DELAY)) {
            lara->death_timer = 1;
        }
    } else if (item->current_anim_state == LS_EXTRA_TORSO_KILL) {
        g_Camera.target_distance = M_CAM_TORSO_KILL_DISTANCE;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_BeastKill(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_BeastKillC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        4,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_BEAST_KILL_ANGLE),
        (uint32_t)(int32_t)(0),
        (uint32_t)(int32_t)(M_CAM_BEAST_KILL_ELEVATION),
        (uint32_t)(int32_t)(M_LF_TREX_DEATH_TIMER_DELAY),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_BeastKillC(item, coll);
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
                "[beastkill-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[beastkill-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_BeastKill M_BeastKillC
#endif

static void M_WillardKillC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.type = CAM_CHASE;
    g_Camera.flags = CF_FOLLOW_CENTRE;
    g_Camera.target_angle = M_CAM_BEAST_KILL_ANGLE;
    g_Camera.target_elevation = M_CAM_BEAST_KILL_ELEVATION;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_cam). TRX_DC_ASMOFF6 bit 16777216 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_WillardKill(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 16777216u) != 0) {
        M_WillardKillC(item, coll);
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
    const uint32_t c[26] = {
        (uint32_t)item,
        5,
        (uint32_t)&g_Camera.target_angle,
        (uint32_t)&g_Camera.target_distance,
        (uint32_t)&g_Camera.target_elevation,
        (uint32_t)&g_Camera.flags,
        (uint32_t)&g_Camera.type,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_TestFrameRange,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)M_XCWater,
        (uint32_t)NO_HEIGHT,
        (uint32_t)&item->pos.y,
        (uint32_t)&item->current_anim_state,
        (uint32_t)LS_EXTRA_TREX_KILL,
        (uint32_t)LS_EXTRA_TORSO_KILL,
        (uint32_t)CF_FOLLOW_CENTRE,
        (uint32_t)CAM_CHASE,
        (uint32_t)(int32_t)(M_CAM_BEAST_KILL_ANGLE),
        (uint32_t)(int32_t)(0),
        (uint32_t)(int32_t)(M_CAM_BEAST_KILL_ELEVATION),
        (uint32_t)(int32_t)(0),
        (uint32_t)M_LF_SHARK_DEATH_END,
        (uint32_t)M_CAM_TORSO_KILL_DISTANCE,
    };
    dc_lara_extra_cam(c);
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
        M_WillardKillC(item, coll);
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
                "[willardkill-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[willardkill-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_WillardKill M_WillardKillC
#endif

static void M_RapidsDrown(ITEM *const item, COLL_INFO *const coll)
{
    Collide_GetCollisionInfo(coll, item->pos, item->room_num, LARA_HEIGHT);

    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    item->pos.y = Room_GetHeight(sector, item->pos) + 384;

    item->rot.y += 1024;

    Sparks_TriggerWaterfallMist(
        item->pos.x, item->pos.y, item->pos.z,
        (Random_GetControl() & 0x0FFF) << 4);
}

static void M_PullDagger(ITEM *const item, COLL_INFO *const coll)
{
    if (Item_TestFrameEqual(item, M_LF_DRAGON_DAGGER_PULLED)) {
        Lara_Skin_SetExtraEquipment(LM_HAND_R, EXTRA_MESH_DAGGER_HAND);
        Music_Play(MX_DAGGER_PULL, MPM_ONCE);
    } else if (Item_TestFrameEqual(item, M_LF_DRAGON_DAGGER_STORED)) {
        Lara_Skin_ClearEquipment(LM_HAND_R);
        Inv_AddItem(O_PUZZLE_ITEM_2);
        Stats_AddPickup();
    } else if (Item_TestFrameEqual(item, M_LF_DRAGON_DAGGER_DISPLAY)) {
        UI_ShowPickup(O_PUZZLE_ITEM_2);
    } else if (Item_TestFrameEqual(item, M_LF_DRAGON_DAGGER_ANIM_END)) {
        item->rot.y += DEG_90;
    }
}

static void M_StartHouse(ITEM *const item, COLL_INFO *const coll)
{
    if (Item_TestFrameEqual(item, M_LF_START_HOUSE_BEGIN)) {
        Music_Play(MX_REVEAL_2, MPM_ONCE);
        Lara_Skin_SetExtraEquipment(LM_HAND_R, EXTRA_MESH_DAGGER_HAND);
    } else if (Item_TestFrameEqual(item, M_LF_START_HOUSE_DAGGER_STORED)) {
        Lara_Skin_ClearEquipment(LM_HAND_R);
        Lara_Skin_SetExtraEquipment(LM_HIPS, EXTRA_MESH_DAGGER_HIPS);
        Inv_AddItem(O_PUZZLE_ITEM_1);
    }
}

static void M_EndHouse(ITEM *const item, COLL_INFO *const coll)
{
    item->hit_points = LARA_MAX_HITPOINTS;
    Lara_SetControllable(false);

    if (Item_TestFrameEqual(item, M_LF_SHOWER_START)) {
        LARA_INFO *const lara = Lara_GetLaraInfo();
        Lara_Skin_ClearEquipment(LM_TORSO);
        Lara_Skin_SetCombatFace(false);
        Lara_Skin_ClearEquipment(LM_HAND_R);
        Lara_Skin_ClearEquipment(LM_HIPS);
        Music_Play(MX_CUTSCENE_BATH, MPM_ONCE);
    } else if (Item_TestFrameEqual(item, M_LF_SHOWER_SHOTGUN_PICKUP)) {
        Lara_Skin_SetGunEquipment(LM_HAND_R, LGT_SHOTGUN);
    } else if (Item_TestFrameEqual(item, -1)) {
        Game_SetIsLevelComplete(true);
    }

    if (Music_GetCurrentPlayingTrack() == Music_IDToSlot(MX_CUTSCENE_BATH)) {
        const int32_t frame_num = Item_GetRelativeFrame(item);
        const double ts = (frame_num - M_LF_SHOWER_START) / (double)LOGIC_FPS;
        IGNORE(Music_SetSpeed(Clock_GetSpeedMultiplier()));
        IGNORE(Music_SyncTimestamp(ts));
    }
}

static void M_TrainKillC(ITEM *const item, COLL_INFO *const coll)
{
    g_Camera.num = Camera_GetDynamicFixedObjectIdx();
    g_Camera.type = CAM_FIXED;
    g_Camera.speed = 1;

    LARA_INFO *const lara = Lara_GetLaraInfo();
    lara->hit_direction = DIR_UNKNOWN;
    item->gravity = false;
    Lara_Kill();

    int16_t room_num = item->room_num;
    const SECTOR *const sector = Room_GetSector(item->pos, &room_num);
    item->pos.y = Room_GetHeight(sector, item->pos);

    if (Item_TestFrameEqual(item, -30)) {
        lara->death_timer = 1;
    }
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_misc). TRX_DC_ASMOFF6 bit 2147483648 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_TrainKill(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2147483648u) != 0) {
        M_TrainKillC(item, coll);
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
    const uint32_t c[29] = {
        (uint32_t)item,
        1,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_STAND_IDLE)),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&lara->extra_anim,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_HEAVY,
        (uint32_t)CAM_CHASE,
        (uint32_t)Viewport_AlterFOV,
        (uint32_t)FOV_MODE_GAME,
        (uint32_t)&g_Camera.num,
        (uint32_t)Camera_GetDynamicFixedObjectIdx,
        (uint32_t)CAM_FIXED,
        (uint32_t)&g_Camera.speed,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Kill,
        (uint32_t)M_XMFloor,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_Animate,
        (uint32_t)&g_Config.gameplay.enable_cinematics,
        (uint32_t)M_XMHips,
    };
    dc_lara_extra_misc(c);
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
        M_TrainKillC(item, coll);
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
                "[trainkill-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[trainkill-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_TrainKill M_TrainKillC
#endif

static void M_JailWakeUpC(ITEM *const item, COLL_INFO *const coll)
{
    if (!Item_TestFrameEqual(item, -2)) {
        return;
    }

    Item_Animate(item);
    if (!g_Config.gameplay.enable_cinematics) {
        return;
    }

    XYZ_32 pos = {};
    Lara_GetMeshPos(LM_HIPS, &pos);
    item->pos.x = pos.x;
    item->pos.z = pos.z;
    Interpolation_RememberItem(item);
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_lara_extra_misc). TRX_DC_ASMOFF6 bit 2147483648 turns
// it off.
extern uint32_t g_DC_AsmOff6;

static void M_JailWakeUp(ITEM *const item, COLL_INFO *const coll)
{
    if ((g_DC_AsmOff6 & 2147483648u) != 0) {
        M_JailWakeUpC(item, coll);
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
    const uint32_t c[29] = {
        (uint32_t)item,
        2,
        (uint32_t)Item_SwitchToAnim,
        (uint32_t)(int32_t)(LA(LA_STAND_IDLE)),
        (uint32_t)&item->goal_anim_state,
        (uint32_t)&item->current_anim_state,
        (uint32_t)(int32_t)(LS(LS_STOP)),
        (uint32_t)&lara->extra_anim,
        (uint32_t)&lara->gun_status,
        (uint32_t)LGS_ARMLESS,
        (uint32_t)&g_Camera.type,
        (uint32_t)CAM_HEAVY,
        (uint32_t)CAM_CHASE,
        (uint32_t)Viewport_AlterFOV,
        (uint32_t)FOV_MODE_GAME,
        (uint32_t)&g_Camera.num,
        (uint32_t)Camera_GetDynamicFixedObjectIdx,
        (uint32_t)CAM_FIXED,
        (uint32_t)&g_Camera.speed,
        (uint32_t)&lara->hit_direction,
        (uint32_t)(int32_t)(DIR_UNKNOWN),
        (uint32_t)&item->gravity,
        (uint32_t)Lara_Kill,
        (uint32_t)M_XMFloor,
        (uint32_t)Item_TestFrameEqual,
        (uint32_t)&lara->death_timer,
        (uint32_t)Item_Animate,
        (uint32_t)&g_Config.gameplay.enable_cinematics,
        (uint32_t)M_XMHips,
    };
    dc_lara_extra_misc(c);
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
        M_JailWakeUpC(item, coll);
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
                "[jailwakeup-verify] MISMATCH %d goal %d/%d item byte %d room %d/%d",
                (int)diff, item1.goal_anim_state, item->goal_anim_state,
                (int)at, item1.room_num, item->room_num);
        }
        if (++runs % 50 == 0) {
            LOG_WARNING(
                "[jailwakeup-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
    }
    #endif
}
#else
    #define M_JailWakeUp M_JailWakeUpC
#endif

// clang-format off
REGISTER_LARA_EXTRA(LS_EXTRA_BREATH,         M_Breath)
REGISTER_LARA_EXTRA(LS_EXTRA_SCION_PICKUP_1, M_ScionPedestal)
REGISTER_LARA_EXTRA(LS_EXTRA_USE_MIDAS,      M_UseMidas)
REGISTER_LARA_EXTRA(LS_EXTRA_MIDAS_KILL,     M_MidasKill)
REGISTER_LARA_EXTRA(LS_EXTRA_YETI_KILL,      M_YetiKill)
REGISTER_LARA_EXTRA(LS_EXTRA_GUARD_KILL,     M_YetiKill)
REGISTER_LARA_EXTRA(LS_EXTRA_SHARK_KILL,     M_SharkKill)
REGISTER_LARA_EXTRA(LS_EXTRA_AIRLOCK,        M_Airlock)
REGISTER_LARA_EXTRA(LS_EXTRA_GONG_BONG,      M_GongBong)
REGISTER_LARA_EXTRA(LS_EXTRA_TREX_KILL,      M_BeastKill)
REGISTER_LARA_EXTRA(LS_EXTRA_TORSO_KILL,     M_BeastKill)
REGISTER_LARA_EXTRA(LS_EXTRA_PULL_DAGGER,    M_PullDagger)
REGISTER_LARA_EXTRA(LS_EXTRA_START_HOUSE,    M_StartHouse)
REGISTER_LARA_EXTRA(LS_EXTRA_END_HOUSE,      M_EndHouse)
REGISTER_LARA_EXTRA(LS_EXTRA_SHIVA_KILL,     M_BeastKill)
REGISTER_LARA_EXTRA(LS_EXTRA_WILLARD_KILL,   M_WillardKill)
REGISTER_LARA_EXTRA(LS_EXTRA_RAPIDS_DROWN,   M_RapidsDrown)
REGISTER_LARA_EXTRA(LS_EXTRA_TRAIN_KILL,     M_TrainKill)
REGISTER_LARA_EXTRA(LS_EXTRA_JAIL_WAKE_UP,   M_JailWakeUp)
// clang-format on
