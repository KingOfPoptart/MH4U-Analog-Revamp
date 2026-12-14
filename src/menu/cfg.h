/* Settings shared between the menu and the camera core. */
#ifndef CAMCFG_H
#define CAMCFG_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef signed char s8; typedef short s16; typedef int s32;

#define CFG_MAGIC 0x314D4143u /* 'CAM1' */
typedef struct {
    u32 magic;
    u8 enabled, invX, invY;
    u8 speedX, speedY, aimSpeed; /* 1..20 */
    u8 deadzone;                 /* percent, 0..50 step 5 */
    u8 curve;                    /* 0 linear, 1 soft, 2 softer */
    u8 smoothing;                /* 0..3 */
    u8 rsv[3];
    u32 checksum;                /* over the 16 bytes above; only valid in the file */
} CamCfg;
_Static_assert(sizeof(CamCfg) == 20, "CamCfg layout");
#define CFG ((volatile CamCfg *)0x0111D130)

/* Makes CFG valid: loads the file, else defaults. Cheap when already valid. */
void cfg_ensure(void);
void cfg_save(void);
void cfg_defaults(void);
#endif
