/* "Camera" page of the START menu. See README.md for how it fits between the game and the
 * MH4GMods plugin. */
#include "cfg.h"

#define CODE __attribute__((section(".cave2.text"), noinline))  /* drawing */
#define AUX  __attribute__((section(".cave1.text"), noinline))  /* beside cfg.c */
#define PAGE __attribute__((section(".cave4.text"), noinline))  /* input and hooks */
#define RO   __attribute__((section(".cave3.rodata"), aligned(4)))

/* ---- game ---- */
typedef struct { u8 *group, *node; } Pair;

#define START        ((int (*)(u8 *))0x005ECF38)           /* START menu, once a frame */
#define START_ROOT   ((int (*)(u8 *))0x005F6C64)           /* its page list */
#define SPRINT       ((int (*)(void *, const char *, int))0x00D8C56C)
#define TEXT_SET     ((int (*)(u8 *, u8 *, const u16 *, int, void *))0x00AE4E9C)
#define TEXT_SHOW    ((void (*)(u8 *, int))0x00AE75C4)
#define NODE_FIND    ((void (*)(Pair *, u8 *, const u32 *))0x00AE5CE0)
#define GROUP_SHOW   ((void (*)(u8 *, int))0x00AE538C)
#define NODE_DIRTY   ((void (*)(u8 *, u8 *))0x00AE6408)    /* group, *(node + 0x14) */
#define GROUP_ANIM   ((void (*)(u8 *, int, int))0x00AE6374)
#define ANIM_ALIVE   ((int (*)(u8 *))0x00D038F0)
#define ANIM_STEP    ((void (*)(u8 *, float))0x00AE1D88)
#define SOUND        ((void (*)(u32, int))0x00312928)
#define PAGE_ROWS    ((void (*)(u8 *))0x006160F4)          /* frame height from +0x0C */
#define PAGE_SET     ((void (*)(u8 *, int))0x005E7FE4)
#define ROW_SET      ((void (*)(u8 *, int))0x005F49E8)
#define ROW_ACTION   ((int (*)(u8 *))0x00600630)
#define ROW_HELP     ((void (*)(int))0x0060FC04)

#define W32(a) (*(volatile u32 *)(a))
#define LAYOUT   0x0108F608                                /* u8 *group[20], then named nodes */
#define GROUP(i) (*(u8 **)(LAYOUT + 4 * (i)))
#define SHOWN_GROUPS (*(volatile u32 *)(LAYOUT + 0x50))    /* bit i: the game keeps group i visible */
#define G_CURSOR 5
#define G_ROWS   6
#define G_TITLE2 12                                        /* text only, unused by the root list */
#define G_VALUES 15                                        /* text only, unused by the root list */
#define P_TITLE  ((Pair *)(LAYOUT + 0x54))
#define P_TOTAL  ((Pair *)(LAYOUT + 0xA4))
#define P_PAGE   ((Pair *)(LAYOUT + 0xAC))
#define LOADED   (*(u8 *)(LAYOUT + 0x155))
#define HELP_GROUPS ((u8 **)0x0109CDD8)
#define HELP_PAIRS  ((Pair *)0x0109CE08)

enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, BTN_A = 0x10, BTN_B = 0x20 };
enum { SND_OK = 1, SND_BACK = 2, SND_ERROR = 3, SND_MOVE = 4, SND_PAGE = 7 };
#define WHITE 0xFFF0F0F0u
#define GREY  0xFFC3C3C3u
#define GOLD  0xFF00D7FFu

/* ---- state (zero at boot) ---- */
typedef struct {
    u8 open, total, top, paint, unsaved;
    s8 row;                                                /* -1: title bar, left/right pages */
    u8 owed;                                               /* dress(0) still to be done */
} State;
#define S ((State *)0x0111D200)

/* ---- rows ---- */
#define ROWS 10
#define SHOWN 8
typedef struct { u8 off, lo, hi, step; } Row;              /* off: byte in CamCfg after magic */
static const Row rows[ROWS - 1] RO = {
    { 0, 0, 1, 1 }, { 1, 0, 1, 1 }, { 2, 0, 1, 1 }, { 3, 1, 20, 1 }, { 4, 1, 20, 1 },
    { 5, 1, 20, 1 }, { 6, 0, 50, 5 }, { 7, 0, 2, 1 }, { 8, 0, 3, 1 },
};
static const char labels[] RO =
    "Analog Camera\0Invert X\0Invert Y\0Speed X\0Speed Y\0Aim Speed\0Deadzone\0"
    "Stick Curve\0Smoothing\0Reset to Defaults";
static const char words[] RO = "Off\0On\0Linear\0Soft\0Softer";
static const char helps[] RO =
    "Camera stick settings.\nDown or (A): edit them.\0"
    "Full 360-degree camera on the\nC-Stick or Circle Pad Pro.\0"
    "Reverse left and right.\0"
    "Reverse up and down.\0"
    "How fast the camera turns\nleft and right.\0"
    "How fast the camera turns\nup and down.\0"
    "Turning speed while aiming\nin first person or a scope.\0"
    "How far the stick must move\nbefore the camera reacts.\0"
    "Softer gives finer control\nnear the stick's center.\0"
    "Evens out stick movement.\nHigher is smoother but slower.\0"
    "Put every camera setting back\nto its default value.";
/* Hashes of the eight row nodes, top to bottom: the label list, then the value list. */
static const u32 hash_rows[SHOWN] RO = {
    0xAFEE1617, 0xD8E92681, 0x41E0773B, 0x36E747AD, 0xA883D20E, 0xDF84E298, 0x468DB322, 0x318A83B4 };
static const u32 hash_values[SHOWN] RO = {
    0x84C345D4, 0xF3C47542, 0x6ACD24F8, 0x1DCA146E, 0x83AE81CD, 0xF4A9B15B, 0x6DA0E0E1, 0x1AA7D077 };
#define HASH_TITLE2 0x9DD87495u
static const u32 hash_title2_rest[2] RO = { 0xEADF4403, 0x73D615B9 };

AUX static const char *nth(const char *s, int n)
{
    while (n--) while (*s++) ;
    return s;
}
AUX static void sound(int id)
{
    u32 mgr = W32(0x00FCCD6C);
    if (mgr) SOUND(mgr, id);
}

/* ---- drawing ---- */
CODE static void text(const Pair *p, const char *s, u32 color)
{
    u16 b[80];
    u32 attr[0x180 / 4];
    int n = 0;
    if (!p->group || !p->node) return;
    u8 *t = *(u8 **)(p->node + 8);
    if (!t || !*(u32 *)(p->node + 0x14)) return;
    for (; s[n] && n < 79; n++) b[n] = (u8)s[n];
    b[n] = 0;
    for (u32 i = 0; i < sizeof attr / 4; i++) ((volatile u32 *)attr)[i] = 0;
    *(u32 *)(t + 0x38) = color;
    TEXT_SET(p->node, p->group, b, n, attr);
}
CODE static void text_in(int group, u32 hash, const char *s, u32 color)
{
    Pair p = { 0, 0 };
    if (!GROUP(group)) return;
    NODE_FIND(&p, GROUP(group), &hash);
    text(&p, s, color);
}
CODE static char *number(char *b, u32 v)                   /* 0..99, returns the end */
{
    u32 t = v * 205 >> 11;                                 /* v / 10 without libgcc */
    if (t) *b++ = '0' + t;
    *b++ = '0' + v - t * 10;
    *b = 0;
    return b;
}
/* Moves a borrowed text group into place, or puts it back empty and hidden. */
CODE static void borrow(int group, int on, float x, float y)
{
    u8 *g = GROUP(group);
    if (!g) return;
    *(float *)(g + 0x28) = x;
    *(float *)(g + 0x2C) = y;
    g[0x42] = 3;
    if (on) GROUP_ANIM(g, 1, 0x22);
    GROUP_SHOW(g, on);
    if (on) SHOWN_GROUPS |= 1u << group; else SHOWN_GROUPS &= ~(1u << group);
}
CODE static void dress(int on)
{
    S->owed = !LOADED;
    if (!LOADED) return;
    if (P_TITLE->node && *(u8 **)(P_TITLE->node + 8)) {
        TEXT_SHOW(*(u8 **)(P_TITLE->node + 8), !on);
        NODE_DIRTY(P_TITLE->group, *(u8 **)(P_TITLE->node + 0x14));
    }
    if (!on) {
        for (int i = 0; i < SHOWN; i++) text_in(G_VALUES, hash_values[i], "", 0xFFE6E6E6);
        text_in(G_TITLE2, HASH_TITLE2, "", 0xFFE6E6E6);
    }
    for (int i = 0; i < 2; i++) text_in(G_TITLE2, hash_title2_rest[i], "", 0xFFE6E6E6);
    borrow(G_TITLE2, on, on ? -133.0f : 0.0f, on ? 55.0f : 0.0f);
    borrow(G_VALUES, on, on ? -116.0f : 0.0f, 0.0f);
}
CODE static void paint(void)
{
    char b[4];
    for (int i = 0; i < SHOWN; i++) {
        int r = S->top + i;
        const char *v = "";
        if (r < ROWS - 1) {
            u32 x = ((volatile u8 *)CFG)[4 + rows[r].off];
            if (r < 3) v = nth(words, x);
            else if (r == 7) v = nth(words, 2 + x);
            else { char *e = number(b, x); if (r == 6) e[0] = '%', e[1] = 0; v = b; }
        }
        u32 c = r == S->row ? WHITE : GREY;
        text_in(G_ROWS, hash_rows[i], nth(labels, r), c);
        text_in(G_VALUES, hash_values[i], v, r == S->row ? GOLD : GREY);
    }
    text_in(G_TITLE2, HASH_TITLE2, "Camera", GOLD);
    number(b, S->total);
    text(P_TOTAL, b, WHITE);
    text(P_PAGE, b, WHITE);
    for (int i = 0; i < 2; i++) {
        u8 *g = HELP_GROUPS[i];
        if (g && (*(u32 *)(g + 0x44) & 0x400)) {
            if (HELP_PAIRS[i].group == g) text(&HELP_PAIRS[i], nth(helps, S->row + 1), 0xFFF0F0F0);
            break;
        }
    }
}
/* The plugin prints "3" as the total of its own page every frame; its submenu leaves it empty. */
CODE static void recount(const u8 *o)
{
    char b[4];
    if (S->total < 4 || S->open || !o[4] || o[0] || !LOADED || !P_TOTAL->node) return;
    if (!*(u32 *)(*(u8 **)(P_TOTAL->node + 8) + 0x74)) return;
    number(b, S->total);
    text(P_TOTAL, b, WHITE);
}

/* ---- page ---- */
PAGE static void save_if_changed(void)
{
    if (S->unsaved) { S->unsaved = 0; cfg_save(); }
}
PAGE static void shut(u8 *o, int page)                     /* give everything back to the game */
{
    S->open = 0;
    dress(0);
    o[0x11] = page;
    save_if_changed();
}
PAGE static void leave(u8 *o, int page)                    /* and redraw one of its pages */
{
    shut(o, page);
    PAGE_SET(o, page);
    ROW_SET(o, *(u16 *)(o + 0x14));
    ROW_HELP(ROW_ACTION(o));
    o[0x45D] = o[0x45C] = 1;
}
PAGE static void enter(u8 *o)
{
    S->open = 1;
    S->row = -1;
    S->top = 0;
    S->paint = 1;
    o[0x11] = 2;        /* both the game and the plugin leave a page they do not know alone */
    W32(o + 0x440) = 0; /* ...and the game has no row texts to draw */
    *(s16 *)(o + 0x0C) = SHOWN;
    PAGE_ROWS(o);
    dress(1);
}
AUX static int usable(const u8 *o)
{
    return o[0x10] == 2 && LOADED && GROUP(G_ROWS) && GROUP(G_VALUES) && GROUP(G_TITLE2) && S->total;
}
/* The conditions under which the game's own list acts without any input. */
AUX static int interrupted(const u8 *o)
{
    u32 q;
    if (!LOADED || o[0x0B] || o[0x5F3] == 1 || o[0x5F4] == 1 || o[0x5F5] == 1 || o[0x5F6] == 1) return 1;
    return *(u8 *)(W32(0x00FB6B7C) + 0x2B) == 2 && (q = W32(0x00FB82D0)) != 0 &&
           (W32(q + 0x164) || W32(q + 0x128));
}
PAGE static void change(int dir, int wrap)
{
    const Row *r = &rows[S->row];
    volatile u8 *p = (volatile u8 *)CFG + 4 + r->off;
    int v = *p + dir * r->step;
    if (r->hi == 1) wrap = 1;
    if (v > r->hi) { if (!wrap) return; v = r->lo; }
    if (v < r->lo) { if (!wrap) return; v = r->hi; }
    *p = v;
    S->unsaved = S->paint = 1;
    sound(SND_MOVE);
}
PAGE static int page(u8 *o, u32 press, u32 k)
{
    if (S->row < 0) {
        if (press & BTN_B) {                               /* close the menu the game's way */
            leave(o, 0);
            return START_ROOT(o);
        }
        if ((k & (LEFT | RIGHT)) == RIGHT) { sound(SND_PAGE); leave(o, 0); return 0; }
        if ((k & (LEFT | RIGHT)) == LEFT) {
            /* "Right" on page 2 opens the plugin's page; without the plugin it wraps to page 1. */
            leave(o, 1);
            W32(o + 0x558) = RIGHT;
            W32(o + 0x56C) = 0;
            int r = START_ROOT(o);
            if (o[0x11] == 0) leave(o, 1);
            return r;
        }
    } else if (press & BTN_B) {
        S->row = -1; S->top = 0; S->paint = 1; sound(SND_BACK);
        k = 0;
    } else if (press & BTN_A) {
        if (S->row == ROWS - 1) { cfg_defaults(); S->unsaved = S->paint = 1; sound(SND_OK); }
        else change(1, 1);
        k = 0;
    } else if ((k & (LEFT | RIGHT)) == LEFT || (k & (LEFT | RIGHT)) == RIGHT) {
        if (S->row < ROWS - 1) change(k & LEFT ? -1 : 1, 0);
        k = 0;
    }
    int r = S->row;
    if (press & BTN_A && r < 0) k = DOWN;
    if ((k & (UP | DOWN)) == DOWN) r = r == ROWS - 1 ? -1 : r + 1;
    if ((k & (UP | DOWN)) == UP) r = r < 0 ? ROWS - 1 : r - 1;
    if (r != S->row) {
        S->row = r;
        S->paint = 1;
        if (r < S->top) S->top = r < 0 ? 0 : r;
        if (r >= S->top + SHOWN) S->top = r - SHOWN + 1;
        sound(SND_MOVE);
    }

    o[0x45C] = o[0x45D] = 0;
    u8 *c = GROUP(G_CURSOR);
    if (c) {
        *(float *)(c + 0x28) = 0.0f;
        *(float *)(c + 0x2C) = S->row < 0 ? 19.0f : -18.0f * (S->row - S->top);
        c[0x42] = 3;
    }
    for (int i = 0; i < 2; i++) {                          /* the arrows beside the page number */
        u8 *a = *(u8 **)(LAYOUT + 0x144 + 4 * i);
        if (a && ANIM_ALIVE(a)) ANIM_STEP(a, *(float *)(W32(0x01057194) + 0x5C));
    }
    if (S->paint) { S->paint = 0; paint(); }
    return 0;
}

/* ---- hooks ---- */

/* Replaces the call that formats the page total; the plugin has already made 2 into 3. */
PAGE int menu_count(void *out, const char *fmt, int n)
{
    if (n >= 2) n++;
    S->total = n;
    return SPRINT(out, fmt, n);
}

/* Replaces the START menu's call to its page list. The plugin hooks the inside of that list. */
PAGE int menu_input(u8 *o)
{
    u32 press = W32(o + 0x558), k = press | (W32(o + 0x56C) & 0xF);
    if (S->open && (o[9] >= 9 || o[0x11] != 2 || interrupted(o))) leave(o, 0);
    if (S->open) return page(o, press, k);
    if (o[0x11] >= 2) o[0x11] = 0;

    int side = k & (LEFT | RIGHT);
    if (!usable(o) || press & (BTN_A | BTN_B) || (side != LEFT && side != RIGHT)) return START_ROOT(o);
    if (side == LEFT) {
        if (o[0x11] == 0 && !interrupted(o)) { sound(SND_PAGE); enter(o); return page(o, 0, 0); }
        return START_ROOT(o);
    }
    /* Going right from the last page (the game's or the plugin's) wraps to page 1: stop here. */
    u8 redraw = o[0x45D];
    o[0x45D] = 0;
    int r = START_ROOT(o);
    if (!r && !o[0] && o[0x11] == 0 && o[0x45D] == 1) { enter(o); return page(o, 0, 0); }
    o[0x45D] |= redraw;
    return r;
}

/* Replaces the call that runs the START menu every frame. */
PAGE int menu_update(u8 *o)
{
    cfg_ensure();
    int r = START(o);
    if (S->open && (!o[4] || o[0])) shut(o, 0);            /* closed with START or by the game */
    /* Closing unloads the layout but keeps its objects, so the borrowed ones are put back on reopening. */
    if (S->owed && !S->open && LOADED) dress(0);
    recount(o);
    return r;
}
