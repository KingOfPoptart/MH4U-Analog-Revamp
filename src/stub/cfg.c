#include "../common.h"
void cfg_ensure(void) {
    volatile CamCfg *c = CFG;
    c->enabled = 1; c->invX = 0; c->invY = 0; c->speedX = 10; c->speedY = 10; c->aimSpeed = 6;
    c->deadzone = 10; c->curve = 1; c->smoothing = 1; c->magic = CFG_MAGIC;
}
