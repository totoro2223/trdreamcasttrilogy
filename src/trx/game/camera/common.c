#include <trx/game/camera/common.h>

#include <trx/config.h>
#include <trx/game/camera.h>
#include <trx/game/cutseq.h>
#include <trx/game/game.h>
#include <trx/game/input.h>
#include <trx/game/lara.h>
#include <trx/game/lara/poison.h>
#include <trx/game/matrix.h>
#include <trx/game/output.h>
#include <trx/game/random.h>
#include <trx/game/rooms.h>
#include <trx/game/viewport.h>
#include <trx/core/log.h>
#include <trx/core/math.h>
#include <trx/game/camera/const.h>

#include <stddef.h>
#include <string.h>

#define M_CHASE_ELEVATION (WALL_L * 3 / 2) // = 1536

static CAMERA_STRATEGY m_Strategies[CAMERA_MODE_NUMBER_OF] = {};

// Camera speed option ranges from 1-10, so index 0 is unused.
static const double m_ManualCameraMultiplier[11] = {
    1.0, .5, .625, .75, .875, 1.0, 1.2, 1.4, 1.6, 1.8, 2.0,
};

static bool m_IsChunky = false;
static bool m_IsInitialised = false;

// Lara's head turned toward g_Camera.item (the M_Update of each camera): the
// angle and the tilt to it halved; inside the limits the head steps toward
// them by at most CAMERA_HEAD_TURN, the torso takes the head's turn, and true.
static bool M_TurnHeadC(
    const ITEM *const item, const BOUNDS_16 *const bounds,
    const int32_t target_y)
{
    const int32_t dx = g_Camera.item->pos.x - item->pos.x;
    const int32_t dz = g_Camera.item->pos.z - item->pos.z;
    const int32_t shift = Math_Sqrt(SQUARE(dx) + SQUARE(dz));
    int16_t angle = Math_Atan(dz, dx) - item->rot.y;

    int16_t tilt = Math_Atan(
        shift,
        target_y - (bounds->min.y + bounds->max.y) / 2 - g_Camera.item->pos.y);
    angle >>= 1;
    tilt >>= 1;

    if (!(angle > CAMERA_MIN_HEAD_ROTATION && angle < CAMERA_MAX_HEAD_ROTATION
          && tilt > CAMERA_MIN_HEAD_TILT && tilt < CAMERA_MAX_HEAD_TILT)) {
        return false;
    }
    LARA_INFO *const lara_info = Lara_GetLaraInfo();
    int16_t change = angle - lara_info->head_rot.y;
    if (change > CAMERA_HEAD_TURN) {
        lara_info->head_rot.y += CAMERA_HEAD_TURN;
    } else if (change < -CAMERA_HEAD_TURN) {
        lara_info->head_rot.y -= CAMERA_HEAD_TURN;
    } else {
        lara_info->head_rot.y = angle;
    }

    change = tilt - lara_info->head_rot.x;
    if (change > CAMERA_HEAD_TURN) {
        lara_info->head_rot.x += CAMERA_HEAD_TURN;
    } else if (change < -CAMERA_HEAD_TURN) {
        lara_info->head_rot.x -= CAMERA_HEAD_TURN;
    } else {
        lara_info->head_rot.x = tilt;
    }
    lara_info->torso_rot.x = lara_info->head_rot.x;
    lara_info->torso_rot.y = lara_info->head_rot.y;
    return true;
}

#if defined(__DREAMCAST__)
// In assembly (creature_sh4.S, dc_cam_head); TRX_DC_ASMOFF3 bit 268435456
// turns it off.
extern uint32_t g_DC_AsmOff3;
extern int32_t dc_cam_head(const uint32_t *b);
_Static_assert(offsetof(ITEM, pos) % 4 == 0, "ITEM pos");

static bool M_TurnHeadAsm(
    const ITEM *const item, const BOUNDS_16 *const bounds,
    const int32_t target_y)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    const uint32_t b[9] = {
        (uint32_t)&item->pos,
        (uint32_t)&g_Camera.item->pos,
        (uint32_t)(int32_t)item->rot.y,
        (uint32_t)target_y,
        (uint32_t)bounds,
        (uint32_t)&lara->head_rot,
        (uint32_t)&lara->torso_rot,
        (uint32_t)Math_Sqrt,
        (uint32_t)Math_Atan,
    };
    return dc_cam_head(b) != 0;
}

    #if defined(DC_EMIT_VERIFY)
// Both on the same start; false when they differ.
static bool M_TurnHeadSame(
    const ITEM *const item, const BOUNDS_16 *const bounds,
    const int32_t target_y)
{
    LARA_INFO *const lara = Lara_GetLaraInfo();
    const XYZ_16 head = lara->head_rot;
    const XYZ_16 torso = lara->torso_rot;
    const bool want = M_TurnHeadC(item, bounds, target_y);
    const XYZ_16 want_head = lara->head_rot;
    const XYZ_16 want_torso = lara->torso_rot;
    lara->head_rot = head;
    lara->torso_rot = torso;
    const bool got = M_TurnHeadAsm(item, bounds, target_y);
    return got == want && memcmp(&want_head, &lara->head_rot, 6) == 0
        && memcmp(&want_torso, &lara->torso_rot, 6) == 0;
}

// Random items, bounds and heads against the C, once: the tour hardly ever
// has the camera on an item.
static void M_TurnHeadSelfTest(void)
{
    static bool done;
    if (done || Lara_GetLaraInfo() == nullptr) {
        return;
    }
    done = true;
    LARA_INFO *const lara = Lara_GetLaraInfo();
    const XYZ_16 head = lara->head_rot;
    const XYZ_16 torso = lara->torso_rot;
    ITEM *const keep = g_Camera.item;
    static ITEM a;
    static ITEM c;
    uint32_t seed = 4242;
        #define L_RND(n)                                                       \
            ((int32_t)((seed = seed * 1103515245u + 12345u) >> 8) % (n))
    uint32_t bad = 0;
    uint32_t hit = 0;
    for (int32_t i = 0; i < 100000; i++) {
        a.pos = (XYZ_32) { L_RND(100000), L_RND(20000), L_RND(100000) };
        c.pos = (XYZ_32) {
            a.pos.x + L_RND(8000) - 4000,
            a.pos.y + L_RND(4000) - 2000,
            a.pos.z + L_RND(8000) - 4000,
        };
        a.rot.y = L_RND(65536);
        const BOUNDS_16 bounds = {
            .min = { .y = -L_RND(1000) },
            .max = { .y = L_RND(1000) - 300 },
        };
        lara->head_rot = (XYZ_16) { L_RND(20000) - 10000,
                                    L_RND(20000) - 10000, 0 };
        g_Camera.item = &c;
        const int32_t target_y = a.pos.y - L_RND(1500);
        const XYZ_16 h = lara->head_rot;
        if (!M_TurnHeadSame(&a, &bounds, target_y) && bad++ < 6) {
            LOG_WARNING(
                "[camhead-verify] MISMATCH %d %d", h.x, h.y);
        }
        if (lara->head_rot.x != h.x || lara->head_rot.y != h.y) {
            hit++;
        }
    }
        #undef L_RND
    g_Camera.item = keep;
    lara->head_rot = head;
    lara->torso_rot = torso;
    LOG_WARNING(
        "[camhead-verify] self-test 100000 (%u turned), %u bad", (unsigned)hit,
        (unsigned)bad);
}
    #endif
#endif

bool Camera_TurnHead(
    const ITEM *const item, const BOUNDS_16 *const bounds,
    const int32_t target_y)
{
#if defined(__DREAMCAST__)
    if ((g_DC_AsmOff3 & 268435456) == 0) {
    #if defined(DC_EMIT_VERIFY)
        M_TurnHeadSelfTest();
        LARA_INFO *const lara = Lara_GetLaraInfo();
        const XYZ_16 head = lara->head_rot;
        const XYZ_16 torso = lara->torso_rot;
        static uint32_t runs;
        static uint32_t bad;
        if (!M_TurnHeadSame(item, bounds, target_y) && bad++ < 6) {
            LOG_WARNING("[camhead-verify] MISMATCH in play");
        }
        if (++runs % 100 == 0) {
            LOG_WARNING(
                "[camhead-verify] %u runs, %u bad", (unsigned)runs,
                (unsigned)bad);
        }
        lara->head_rot = head;
        lara->torso_rot = torso;
    #endif
        return M_TurnHeadAsm(item, bounds, target_y);
    }
#endif
    return M_TurnHeadC(item, bounds, target_y);
}

static void M_OffsetAdditionalAngle(const int16_t delta)
{
    g_Camera.additional_angle += delta;
}

static void M_OffsetAdditionalElevation(const int16_t delta)
{
    // Do not allow elevation to overflow.
    int32_t new_elevation = g_Camera.additional_elevation + delta;
    CLAMP(new_elevation, INT16_MIN, INT16_MAX);
    g_Camera.additional_elevation = new_elevation;
}

static void M_OffsetReset(void)
{
    g_Camera.additional_angle = 0;
    g_Camera.additional_elevation = 0;
}

static const CAMERA_STRATEGY *M_GetStrategy(void)
{
    return &m_Strategies[g_Config.visuals.camera_mode];
}

const CAMERA_LOOK_SETTINGS *Camera_GetLookSettings(const bool on_surface)
{
    return M_GetStrategy()->get_look_settings_func(on_surface);
}

int32_t Camera_GetChaseSpeed(void)
{
    return M_GetStrategy()->get_chase_speed_func();
}

void Camera_RegisterStrategy(
    const CAMERA_MODE mode, const CAMERA_STRATEGY strategy)
{
    m_Strategies[mode] = strategy;
}

bool Camera_IsChunky(void)
{
    return m_IsChunky;
}

void Camera_SetChunky(const bool is_chunky)
{
    m_IsChunky = is_chunky;
}

void Camera_Initialise(void)
{
    if (Lara_GetItem() == nullptr) {
        return;
    }

    m_IsInitialised = false;
    Camera_Binoculars_Reset();
    g_Camera.fov = Viewport_GetEffectiveFOV();
    g_Camera.interp.prev.fov = g_Camera.fov;
    g_Camera.interp.result.fov = g_Camera.fov;
    g_Camera.interp.prev.roll = 0;
    g_Camera.interp.result.roll = 0;
    Matrix_ResetStack();
    g_Camera.last = NO_CAMERA;
    g_Camera.underwater = false;
    Camera_ResetPosition();
    Camera_Update();
    m_IsInitialised = true;
}

void Camera_ResetPosition(void)
{
    const CAMERA_STRATEGY *const strategy = M_GetStrategy();
    strategy->reset_func();

    g_Camera.roll = 0;
    g_Camera.target_distance = CAMERA_DEFAULT_DISTANCE;
    g_Camera.item = nullptr;
    g_Camera.speed = 1;
    g_Camera.flags = CF_NORMAL;
    g_Camera.bounce = 0;
    g_Camera.num = NO_CAMERA;
    g_Camera.fixed_camera = false;
    g_Camera.additional_angle = 0;
    g_Camera.additional_elevation = 0;
    const LARA_INFO *const lara_info = Lara_GetLaraInfo();
    if (!lara_info->extra_anim) {
        g_Camera.type = CAM_CHASE;
    }
}

void Camera_Reset(void)
{
    g_Camera.mic_pos.room_num = NO_ROOM;
    g_Camera.pos.room_num = NO_ROOM;
    Camera_FlybyMode_Reset();
}

void Camera_ApplyBounce(void)
{
    if (g_Camera.bounce > 0) {
        g_Camera.pos.y += g_Camera.bounce;
        g_Camera.target.y += g_Camera.bounce;
        g_Camera.bounce = 0;
    } else if (g_Camera.bounce < 0) {
        if (g_Config.visuals.camera_mode == CAMERA_MODE_TR4) {
            const int32_t rnd = ABS(g_Camera.bounce);
            const int32_t shift = rnd >> 1;
            const XYZ_32 shake = {
                .x = (Random_GetControl() % rnd) - shift,
                .y = (Random_GetControl() % rnd) - shift,
                .z = (Random_GetControl() % rnd) - shift,
            };
            g_Camera.target.x += shake.x;
            g_Camera.target.y += shake.y;
            g_Camera.target.z += shake.z;
        } else {
            const XYZ_32 shake = {
                .x = g_Camera.bounce * (Random_GetControl() - 0x4000) / 0x7FFF,
                .y = g_Camera.bounce * (Random_GetControl() - 0x4000) / 0x7FFF,
                .z = g_Camera.bounce * (Random_GetControl() - 0x4000) / 0x7FFF,
            };
            g_Camera.pos.x += shake.x;
            g_Camera.pos.y += shake.y;
            g_Camera.pos.z += shake.z;
            g_Camera.target.y +=
                shake.x; // OG bug; using target.x alters behavior considerably
            g_Camera.target.y += shake.y;
            g_Camera.target.z += shake.z;
        }
        g_Camera.bounce += 5;
    }
}

void Camera_ClampInterpResult(void)
{
#if defined(__DREAMCAST__) && defined(DC_EMIT_VERIFY)
    // Once a level is up: the tour hardly ever turns the head.
    M_TurnHeadSelfTest();
#endif
    if (g_Camera.type == CAM_PHOTO_MODE || g_Camera.type == CAM_FLYBY_MODE
        || g_Camera.type == CAM_BINOCULARS) {
        Room_GetSector(
            (XYZ_32) {
                g_Camera.interp.result.pos.x,
                g_Camera.interp.result.pos.y + g_Camera.interp.result.shift,
                g_Camera.interp.result.pos.z,
            },
            &g_Camera.interp.room_num);
        return;
    }

    const CAMERA_STRATEGY *const strategy = M_GetStrategy();
    strategy->clamp_result_func();
}

void Camera_Update(void)
{
    if (g_Camera.flags == CF_BLOCK_UPDATE) {
        return;
    }

    if (g_Camera.type == CAM_PHOTO_MODE) {
        Camera_PhotoMode_Update();
        Camera_EnsureEnvironment();
        return;
    }

    if (g_Camera.type == CAM_CINEMATIC) {
        if (CutSeq_IsPlaying()) {
            CutSeq_UpdateCamera();
        } else {
            Camera_LoadCutsceneFrame();
        }
        Camera_EnsureEnvironment();
        return;
    }

    if (g_Camera.type == CAM_FLYBY_MODE) {
        Camera_FlybyMode_Update();
        Camera_EnsureEnvironment();
        return;
    }

    if (g_Camera.type == CAM_BINOCULARS) {
        Camera_Binoculars_Update();
        Camera_EnsureEnvironment();
        return;
    }

    if (g_Camera.flags != CF_NO_CHUNKY) {
        Camera_SetChunky(true);
    }

    const bool fixed_camera = g_Camera.item != nullptr
        && (g_Camera.type == CAM_FIXED || g_Camera.type == CAM_HEAVY);
    const ITEM *const item = fixed_camera ? g_Camera.item : Lara_GetItem();
    // A title level running behind the menu need not hold Lara, and there is
    // nothing for the camera to follow without her. It stays where it is.
    if (item == nullptr) {
        Camera_EnsureEnvironment();
        return;
    }

    const BOUNDS_16 *const bounds = Item_GetBoundsAccurate(item);
    int32_t y = item->pos.y;
    if (fixed_camera) {
        y += (bounds->min.y + bounds->max.y) / 2;
    } else {
        y += bounds->max.y
            + (((int32_t)(bounds->min.y - bounds->max.y)) * 3 >> 2);
    }

    const CAMERA_STRATEGY *const strategy = M_GetStrategy();
    strategy->update_func(item, fixed_camera, y);

    g_Camera.last = g_Camera.num;
    g_Camera.fixed_camera = fixed_camera;

    switch (g_Camera.type) {
    case CAM_LOOK:
    case CAM_CINEMATIC:
    case CAM_COMBAT:
    case CAM_FIXED:
        g_Camera.additional_angle = 0;
        g_Camera.additional_elevation = 0;
        break;

    default:
        break;
    }

    if (g_Camera.type != CAM_HEAVY || g_Camera.timer == -1) {
        g_Camera.type = CAM_CHASE;
        g_Camera.num = NO_CAMERA;
        g_Camera.last_item = g_Camera.item;
        g_Camera.item = nullptr;
        g_Camera.target_angle = g_Camera.additional_angle;
        g_Camera.target_elevation = g_Camera.additional_elevation;
        g_Camera.target_distance = M_CHASE_ELEVATION;
        g_Camera.flags = CF_NORMAL;
        if (g_Config.visuals.camera_mode != CAMERA_MODE_TR1) {
            g_Camera.speed = strategy->get_chase_speed_func();
        }
    }
    Camera_SetChunky(false);
    if (m_IsInitialised) {
        Camera_EnsureEnvironment();
    }
}

void Camera_MoveManual(void)
{
    if (g_Input.camera_reset) {
        M_OffsetReset();
    }

    if (!g_Config.gameplay.enable_manual_camera) {
        return;
    }

    const int16_t camera_delta = (const int32_t)(DEG_90 / LOGIC_FPS)
        * (double)m_ManualCameraMultiplier[g_Config.gameplay.camera_speed];

    if (g_Input.camera_left) {
        M_OffsetAdditionalAngle(camera_delta);
    } else if (g_Input.camera_right) {
        M_OffsetAdditionalAngle(-camera_delta);
    }
    if (g_Input.camera_forward) {
        M_OffsetAdditionalElevation(-camera_delta);
    } else if (g_Input.camera_back) {
        M_OffsetAdditionalElevation(camera_delta);
    }
}

int16_t Camera_GetInterpolatedFOV(void)
{
    if (Game_IsPlaying() && g_Camera.interp.result.fov != 0) {
        return g_Camera.interp.result.fov;
    }
    return Viewport_GetEffectiveFOV();
}

void Camera_Apply(void)
{
    // Re-derive the perspective constants from the freshly interpolated FOV,
    // so that the room portal culling that follows and the projection matrix
    // uploaded later in the frame agree on the same value.
    Output_ApplyFOV();
    const XYZ_32 view_pos = {
        .x = g_Camera.interp.result.pos.x,
        .y = g_Camera.interp.result.pos.y + g_Camera.interp.result.shift,
        .z = g_Camera.interp.result.pos.z,
    };
    if (g_Camera.type == CAM_PHOTO_MODE) {
        Matrix_GenerateW2V(&view_pos, &g_Camera.interp.result.rot);
    } else {
        Matrix_LookAt(
            view_pos.x, view_pos.y, view_pos.z, g_Camera.interp.result.target.x,
            g_Camera.interp.result.target.y, g_Camera.interp.result.target.z,
            g_Camera.interp.result.roll);
    }

    XYZ_32 poison_scale;
    if (Lara_Poison_GetViewScale(&poison_scale)) {
        Matrix_ScaleW2V(poison_scale);
    }
}
