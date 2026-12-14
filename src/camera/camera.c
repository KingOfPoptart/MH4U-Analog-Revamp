// Analog right-stick camera.
//
// The game funnels all manual camera input through one function (0x00BFCFD8):
// it reads four direction bits, ramps up over 10 frames and turns one axis at a
// fixed speed. The right stick is only used to produce those same four bits.
// camera_input() replaces it while the stick is tilted, and hands over to the
// original for the D-pad / touch pad.
#include "../common.h"

// sMhCamera fields
typedef struct { float velX, velY; u32 pitch, yaw; u8 flags10, moved; } Goal; // moved: 1 = pitch, 2 = yaw
#define F32(p, o) (*(volatile float *)((u8 *)(p) + (o)))
#define U32(p, o) (*(volatile u32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(volatile u16 *)((u8 *)(p) + (o)))
#define CAM_DT      0xE2C   // frame time in 1/60 s
#define CAM_PLAYER  0xE18
#define CAM_CUR     0xEC0   // eased pitch, yaw (normal camera)
#define CAM_AIMGOAL 0xFC0
#define CAM_AIMCUR  0xFD4   // eased pitch, yaw (aiming)

// sMhPad fields
#define PAD (*(u8 **)0x010572E0)
#define PAD_RSTICK_MIN 0x230  // inner clamp of the right stick, raw units
#define PAD_RX 0xA4           // s32, +-32767, after clamping
#define PAD_RY 0xA8
#define PAD_HELD 0x30C
#define DPAD_MASK 0x3C00

// Player command block
#define CMD_RSTICK 0x3C6     // u16, right stick magnitude 0..127

#define RAW_MAX 145.0f
#define RAW_MIN 8             // the library's own minimum is 40 (28 % of the travel)

#define TAIL (*(volatile s32 *)CAM_STATE_ADDR)  // frames left of fast easing after release

int camera_input_orig(void *cam, Goal *goal, u32 invert);

static inline float fsqrt(float x) { __asm__("vsqrt.f32 %0, %0" : "+t"(x)); return x; }

static void chase(volatile u32 *cur, u32 goal, float k) {
    s32 diff = (s16)(goal - *cur);
    *cur = (u16)(*cur + (s32)((float)diff * k));
}

// Deflection of the right stick after dead zone and curve. Returns the factor to
// multiply *x / *y (-1..1) with; 0 inside the dead zone.
static float stick(float *x, float *y) {
    volatile CamCfg *c = CFG;
    u8 *pad = PAD;
    *x = (float)*(volatile s32 *)(pad + PAD_RX) * (1.0f / 32767.0f);
    *y = (float)*(volatile s32 *)(pad + PAD_RY) * (1.0f / 32767.0f);
    float m = fsqrt(*x * *x + *y * *y);
    if (m < 0.001f) return 0;
    // Undo the library's rescaling, then apply our own radial dead zone.
    float raw = (RAW_MIN + m * (RAW_MAX - RAW_MIN)) * (1.0f / RAW_MAX);
    float dz = (float)c->deadzone * 0.01f;
    float r = (raw - dz) / (0.97f - dz);
    if (r <= 0) return 0;
    if (r > 1.0f) r = 1.0f;
    if (c->curve == 1) r = 0.5f * (r + r * r);
    else if (c->curve == 2) r = r * r;
    return r / m;
}

int camera_input(void *cam, Goal *goal, u32 invert) {
    volatile CamCfg *c = CFG;
    if (c->magic != CFG_MAGIC) cfg_ensure();
    u8 *pad = PAD;
    U16(pad, PAD_RSTICK_MIN) = c->enabled ? RAW_MIN : 40;
    if (!c->enabled) return camera_input_orig(cam, goal, invert);

    // The player command block holds the stick only while the game accepts input.
    u32 cmd = U32(U32(cam, CAM_PLAYER), 0xE30);
    int aiming = (u8 *)goal == (u8 *)cam + CAM_AIMGOAL;
    volatile u32 *cur = (volatile u32 *)((u8 *)cam + (aiming ? CAM_AIMCUR : CAM_CUR));
    int ret = 0xFF;

    if (U16(cmd, CMD_RSTICK) == 0) {
        TAIL = TAIL > 0 ? TAIL - 1 : 0;
        ret = camera_input_orig(cam, goal, invert);
        if (ret != 0xFF) TAIL = 0;     // D-pad: leave the game's own easing alone
        if (TAIL == 0) return ret;
    } else {
        if (U16(pad, PAD_HELD) & DPAD_MASK) return camera_input_orig(cam, goal, invert);
        float x, y, k = stick(&x, &y) * F32(cam, CAM_DT);
        if (k > 0) {
            float sx = (float)(aiming ? c->aimSpeed * 40 : c->speedX * 52) * k * x;
            float sy = (float)(aiming ? c->aimSpeed * 24 : c->speedY * 28) * k * y;
            // Same signs as the original: right lowers the yaw, up raises the pitch,
            // and the game's own camera options flip them.
            if (((invert >> 1) & 1) == (u32)c->invX) sx = -sx;
            if ((invert & 1) != (u32)c->invY) sy = -sy;
            goal->yaw = (u16)(goal->yaw + (s32)sx);
            s32 p = (s16)goal->pitch + (s32)sy;
            if (p > 0x3F00) p = 0x3F00;
            if (p < -0x3F00) p = -0x3F00;
            goal->pitch = (u16)p;
            goal->moved |= 3;
            ret = 1;
            TAIL = 20;
        }
        // Tilted, but inside the dead zone: swallow the game's digital direction.
        goal->velX = goal->velY = 0;
    }
    // Close most of the gap that the game's slow easing (1/8 per frame) would leave.
    if (TAIL > 0 && c->smoothing < 3) {
        float k = c->smoothing == 0 ? 1.0f : c->smoothing == 1 ? 0.4f : 0.15f;
        chase(&cur[0], goal->pitch, k);
        chase(&cur[1], goal->yaw, k);
    }
    return ret;
}

// Bowgun / bow / item aiming. The player code (0x00B203CC) turns four direction
// bits into a fixed reticle speed; this runs at its exit and, while the right stick
// is tilted, replaces that step. `yaw` is the player's new facing, stored by the
// caller. `scale` is the game's reticle speed option. Returns 1 if it took over.
#define MDL_YAW   0xB0   // u32, 0x10000 = 360 degrees
#define MDL_PITCH 0xDC   // float, -100..100 (and a copy at 0xE0)
#define MDL_TURN  0x50C  // u8, keeps the turning animation alive
#define MDL_SCOPE 0x50D  // u8, scope view
#define option_is ((int (*)(u32 mgr, u32 idx, u32 opt, u32 val))0x002B1EDC)
#define free_aim  ((int (*)(void *pl))0x00B33DC8)

int aim_input(float scale, u8 *pl, u32 *yaw, int mode) {
    volatile CamCfg *c = CFG;
    if (mode != 0 || c->magic != CFG_MAGIC || !c->enabled) return 0;
    u32 cmd = U32(pl, 0xE30);
    u8 *mdl = (u8 *)U32(pl, 0xA29C);
    if (U16(cmd, CMD_RSTICK) == 0 || (U16(PAD, PAD_HELD) & DPAD_MASK)) return 0;
    if (!U16(mdl, MDL_TURN) && (U32(cmd, 0x3CC) & 0x800)) return 0;   // as the original
    float x, y, k = stick(&x, &y) * F32(pl, 0x14) * scale * (float)c->aimSpeed;
    *yaw = U32(mdl, MDL_YAW);
    if (k > 0) {
        u32 mgr = *(u32 *)0x00FB6B7C, idx = *(u8 *)(cmd + 0x33);
        u32 opt = mdl[MDL_SCOPE] && !free_aim(pl) ? 9 : 11;
        int both = option_is(mgr, idx, opt, 3);
        int invY = both | option_is(mgr, idx, opt, 1), invX = both | option_is(mgr, idx, opt, 2);
        x *= k * 32.0f;
        y *= k * 0.25f;
        *yaw += (s32)(invX == c->invX ? -x : x);
        float p = F32(mdl, MDL_PITCH) + (invY == c->invY ? y : -y);
        if (p > 100.0f) p = 100.0f;
        if (p < -100.0f) p = -100.0f;
        F32(mdl, MDL_PITCH) = F32(mdl, MDL_PITCH + 4) = p;
        mdl[MDL_TURN] = 10;
    }
    return 1;
}
