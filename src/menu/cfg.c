/* Settings storage: sdmc:/mh4u-analog-camera/config.bin, through raw fs:USER IPC on the
 * session the game already holds. Never touches save data or extdata. */
#include "cfg.h"

#define CODE __attribute__((section(".cave1.text"), noinline))
#define RO   __attribute__((section(".cave1.rodata"), aligned(4)))
#define FS_HANDLE (*(volatile u32 *)0x01057D98)

static const char path_dir[]  RO = "/mh4u-analog-camera";
static const char path_file[] RO = "/mh4u-analog-camera/config.bin";
static const u8 cfg_default[12] RO = { 1, 0, 0, 10, 10, 6, 10, 1, 1, 0, 0, 0 };
static const u8 cfg_max[9]      RO = { 1, 1, 1, 20, 20, 20, 50, 2, 3 };

static inline u32 *cmdbuf(void)
{
    u32 tls;
    __asm__("mrc p15, 0, %0, c13, c0, 3" : "=r"(tls));
    return (u32 *)(tls + 0x80);
}
static inline int svc_send(u32 h)
{
    register u32 r0 __asm__("r0") = h;
    __asm__ volatile("svc 0x32" : "+r"(r0) : : "r1", "r2", "r3", "r12", "lr", "memory", "cc");
    return (int)r0;
}
static inline void svc_close(u32 h)
{
    register u32 r0 __asm__("r0") = h;
    __asm__ volatile("svc 0x23" : "+r"(r0) : : "r1", "r2", "r3", "r12", "lr", "memory", "cc");
}

/* Sends n command words; returns <0 on a transport or service error. */
CODE static int ipc(u32 h, const u32 *w, int n)
{
    u32 *c = cmdbuf();
    for (int i = 0; i < n; i++) c[i] = w[i];
    int r = svc_send(h);
    return r < 0 ? r : (int)c[1];
}

/* Opens the config file; flags: 1 read, 2 write, 4 create. Returns a handle or 0. */
CODE static u32 file_open(u32 flags)
{
    u32 empty = 0;
    u32 w[13] = { 0x08030204, 0, 9 /* SDMC */, 1 /* empty path */, 1, 3 /* ascii */,
                  sizeof path_file, flags, 0, (1 << 14) | 0x802, (u32)&empty,
                  (sizeof path_file << 14) | 2, (u32)path_file };
    return ipc(FS_HANDLE, w, 13) < 0 ? 0 : cmdbuf()[3];
}
CODE static void file_close(u32 f)
{
    u32 w[1] = { 0x08080000 };
    ipc(f, w, 1);
    svc_close(f);
}
CODE static void make_dir(void)
{
    u32 empty = 0;
    u32 a[6] = { 0x080C00C2, 9, 1, 1, (1 << 14) | 2, (u32)&empty };
    if (ipc(FS_HANDLE, a, 6) < 0) return;
    u32 lo = cmdbuf()[2], hi = cmdbuf()[3];
    u32 d[9] = { 0x08090182, 0, lo, hi, 3, sizeof path_dir, 0,
                 (sizeof path_dir << 14) | 2, (u32)path_dir };
    ipc(FS_HANDLE, d, 9); /* "already exists" is fine */
    u32 z[3] = { 0x080E0080, lo, hi };
    ipc(FS_HANDLE, z, 3);
}

CODE static u32 checksum(const u32 *w)
{
    u32 h = 0x811C9DC5;
    for (int i = 0; i < 4; i++) h = (h ^ w[i]) * 0x01000193, h ^= h >> 15;
    return h;
}

/* Settings bytes are valid when every one is in range. */
CODE static int in_range(const u8 *v)
{
    for (int i = 0; i < 9; i++)
        if (v[i] > cfg_max[i] || (i >= 3 && i < 6 && !v[i])) return 0;
    u32 d = v[6];
    while (d >= 5) d -= 5;
    return d == 0;
}

CODE void cfg_defaults(void)
{
    for (int i = 0; i < 12; i++) ((volatile u8 *)CFG)[4 + i] = cfg_default[i];
}

CODE void cfg_ensure(void)
{
    if (CFG->magic == CFG_MAGIC) return;
    cfg_defaults();
    if (!FS_HANDLE) return; /* too early: usable defaults now, the file on a later call */
    u32 b[5];
    u32 f = file_open(1);
    if (f) {
        u32 w[6] = { 0x080200C2, 0, 0, sizeof b, (sizeof b << 4) | 0xC, (u32)b };
        if (ipc(f, w, 6) >= 0 && cmdbuf()[2] == sizeof b && b[0] == CFG_MAGIC && b[4] == checksum(b) && in_range((u8 *)b + 4))
            for (int i = 1; i < 4; i++) ((volatile u32 *)CFG)[i] = b[i];
        file_close(f);
    }
    CFG->magic = CFG_MAGIC;
}

CODE void cfg_save(void)
{
    if (!FS_HANDLE) return;
    u32 b[5];
    for (int i = 0; i < 4; i++) b[i] = ((volatile u32 *)CFG)[i];
    b[4] = CFG->checksum = checksum(b);
    u32 f = file_open(2 | 4);
    if (!f) {
        make_dir();
        f = file_open(2 | 4);
        if (!f) return; /* no SD card or no room: the settings still apply until power-off */
    }
    u32 w[7] = { 0x08030102, 0, 0, sizeof b, 1 /* flush */, (sizeof b << 4) | 0xA, (u32)b };
    ipc(f, w, 7);
    file_close(f);
}
