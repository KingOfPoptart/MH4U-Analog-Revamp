// Shared definitions for the MH4U (USA v1.1) analog camera patch.
#pragma once
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;

#define CFG_MAGIC 0x314D4143u  // "CAM1"

typedef struct {
    u32 magic;
    u8 enabled;
    u8 invX, invY;
    u8 speedX, speedY;   // 1..20
    u8 aimSpeed;         // 1..20, scoped / first-person aiming
    u8 deadzone;         // percent of full stick travel
    u8 curve;            // 0 linear, 1 soft, 2 softer
    u8 smoothing;        // 0 off .. 3 original game easing
    u8 rsv[3];
    u32 checksum;
} CamCfg;

// Unused tail of the game's last .bss page (zero at boot, not cleared by crt0).
#define CFG ((volatile CamCfg *)0x0111D130)
#define CAM_STATE_ADDR 0x0111D150

void cfg_ensure(void);   // loads the config, or the defaults, when CFG is not valid yet
